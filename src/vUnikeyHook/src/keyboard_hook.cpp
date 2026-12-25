#include "vunikey/hook/keyboard_hook.hpp"
#include "vunikey/hook/input_sender.hpp"
#include "vunikey/hook/window_info.hpp"
#include "vunikey/tsf/shared_state.hpp"
#include "vunikey/utf.hpp"

#include <fstream>
#include <sstream>

namespace vunikey::hook {

namespace {

vunikey::tsf::SharedState g_sharedState{};

LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    return KeyboardHook::Instance().OnKeyboardEvent(nCode, wParam, lParam);
}

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    return KeyboardHook::Instance().OnMouseEvent(nCode, wParam, lParam);
}

void CALLBACK WinEventProc(
    HWINEVENTHOOK /*hook*/,
    DWORD event,
    HWND hwnd,
    LONG /*idObject*/,
    LONG /*idChild*/,
    DWORD /*eventThread*/,
    DWORD /*eventTime*/) {
    KeyboardHook::Instance().OnWinEvent(event, hwnd);
}

bool IsCtrlVk(DWORD vk) noexcept {
    return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL;
}
bool IsShiftVk(DWORD vk) noexcept {
    return vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT;
}
bool IsAltVk(DWORD vk) noexcept {
    return vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU;
}
bool IsWinVk(DWORD vk) noexcept {
    return vk == VK_LWIN || vk == VK_RWIN;
}

char32_t TranslateVkToCodePoint(DWORD vkCode, DWORD scanCode, bool shiftDown, bool capsLock) {
    BYTE keyState[256]{};
    if (shiftDown) {
        keyState[VK_SHIFT] = 0x80;
    }
    if (capsLock) {
        keyState[VK_CAPITAL] = 0x01;
    }
    wchar_t buf[8]{};
    // Flag 4 (0x4): không làm thay đổi trạng thái dead-key nội bộ của Windows (Win10 1607+)
    const int n = ToUnicode(static_cast<UINT>(vkCode), static_cast<UINT>(scanCode), keyState, buf, 8, 4);
    if (n == 1) {
        return static_cast<char32_t>(buf[0]);
    }
    return 0;
}

std::wstring Utf8ToWidePath(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int len = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (len <= 0) {
        return {};
    }
    std::wstring w(static_cast<std::size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), len);
    return w;
}

} // namespace

KeyboardHook& KeyboardHook::Instance() noexcept {
    static KeyboardHook instance;
    return instance;
}

KeyboardHook::~KeyboardHook() {
    Stop();
}

bool KeyboardHook::Start(HWND notifyHwnd, const AppSettings& initialSettings) {
    Stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        notifyHwnd_ = notifyHwnd;
        settings_ = initialSettings;
        engine_.SetConfig(settings_.engine);
        engine_.Reset();
        activeExeLower_ = GetActiveProcessNameLower();
        isFullscreenGame_ = IsFullscreenAppActive(activeExeLower_);
        if (HWND fg = GetForegroundWindow()) {
            GetWindowThreadProcessId(fg, &activePid_);
            lastRootHwnd_ = GetAncestor(fg, GA_ROOT);
        } else {
            activePid_ = 0;
            lastRootHwnd_ = nullptr;
        }
        likelyInBrowserOmnibox_ = false;
        warnedTcvn3Upper_ = false;
    }

    // Tạo vùng Shared Memory đồng bộ thời gian thực với vUnikeyTSF (nếu được cài đặt)
    g_sharedState.OpenOrCreate(true);
    g_sharedState.WriteSettings(initialSettings.vietnameseEnabled, initialSettings.engine);

    if (!initialSettings.macroFilePath.empty()) {
        LoadMacrosFromFile(initialSettings.macroFilePath);
    }

    kbHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, GetModuleHandleW(nullptr), 0);
    if (!kbHook_) {
        g_sharedState.Close();
        return false;
    }

    mouseHook_ = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, GetModuleHandleW(nullptr), 0);
    winEventHook_ = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND,
        EVENT_OBJECT_FOCUS,
        nullptr,
        WinEventProc,
        0,
        0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    // Khởi động luồng nền UI Automation nhận diện ô mật khẩu trình duyệt/UWP (P5-03)
    StartPasswordMonitor();

    // Khởi động cầu nối bất đồng bộ NAHA AI Brains nếu người dùng bật Opt-in (P7-01)
    aiProvider_.Start(initialSettings.aiBridge);

    return true;
}

void KeyboardHook::Stop() noexcept {
    aiProvider_.Stop();
    aiPopupVisible_.store(false, std::memory_order_release);
    StopPasswordMonitor();
    if (winEventHook_) {
        UnhookWinEvent(winEventHook_);
        winEventHook_ = nullptr;
    }
    if (mouseHook_) {
        UnhookWindowsHookEx(mouseHook_);
        mouseHook_ = nullptr;
    }
    if (kbHook_) {
        UnhookWindowsHookEx(kbHook_);
        kbHook_ = nullptr;
    }
    g_sharedState.Close();
    std::lock_guard<std::mutex> lock(mutex_);
    notifyHwnd_ = nullptr;
    pendingAiItems_.clear();
    lastAiWord_.clear();
    engine_.Reset();
}

void KeyboardHook::UpdateSettings(const AppSettings& settings) {
    vunikey::ai::AiBridgeConfig aiCfg{};
    {
        std::lock_guard<std::mutex> lock(mutex_);
        settings_ = settings;
        engine_.SetConfig(settings_.engine);
        engine_.Reset();
        warnedTcvn3Upper_ = false;
        g_sharedState.WriteSettings(settings_.vietnameseEnabled, settings_.engine);
        aiCfg = settings_.aiBridge;
    }
    aiProvider_.UpdateConfig(aiCfg);
    if (!aiCfg.enabled) {
        aiPopupVisible_.store(false, std::memory_order_release);
        HWND notify = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pendingAiItems_.clear();
            notify = notifyHwnd_;
        }
        if (notify) {
            PostMessageW(notify, WM_APP_AI_HIDE, 0, 0);
        }
    }
}

AppSettings KeyboardHook::GetSettings() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return settings_;
}

void KeyboardHook::SetVietnameseEnabled(bool enabled, bool savePerApp) {
    HWND notify = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        settings_.vietnameseEnabled = enabled;
        engine_.Reset();
        if (savePerApp && settings_.smartSwitchPerApp && !activeExeLower_.empty()) {
            settings_.perAppMode[activeExeLower_] = enabled;
        }
        g_sharedState.WriteMode(enabled);
        notify = notifyHwnd_;
    }
    if (notify) {
        PostMessageW(notify, WM_APP_MODE_CHANGED, enabled ? 1 : 0, 0);
    }
}

bool KeyboardHook::IsVietnameseEnabled() const noexcept {
    std::lock_guard<std::mutex> lock(mutex_);
    return settings_.vietnameseEnabled;
}

bool KeyboardHook::LoadMacrosFromFile(const std::string& utf8Path) {
    const std::wstring widePath = Utf8ToWidePath(utf8Path);
    if (widePath.empty()) {
        return false;
    }
    std::ifstream ifs(widePath.c_str(), std::ios::binary);
    if (!ifs.is_open()) {
        return false;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::lock_guard<std::mutex> lock(mutex_);
    engine_.Macros().Clear();
    engine_.Macros().LoadFromText(ss.str());
    return true;
}

void KeyboardHook::ResetEngine() noexcept {
    HWND notify = nullptr;
    const bool hidePopup = aiPopupVisible_.exchange(false, std::memory_order_acq_rel);
    {
        std::lock_guard<std::mutex> lock(mutex_);
        engine_.Reset();
        lastAiWord_.clear();
        notify = notifyHwnd_;
    }
    if (hidePopup) {
        aiProvider_.CancelPending();
        if (notify) {
            PostMessageW(notify, WM_APP_AI_HIDE, 0, 0);
        }
    }
}

std::vector<SuggestionItem> KeyboardHook::TakePendingAiSuggestions() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<SuggestionItem> out = std::move(pendingAiItems_);
    pendingAiItems_.clear();
    return out;
}

void KeyboardHook::SetAiPopupVisible(bool visible) noexcept {
    aiPopupVisible_.store(visible, std::memory_order_release);
}

void KeyboardHook::CommitAiSuggestion(const std::u16string& suggestionUtf16) {
    if (suggestionUtf16.empty()) return;
    uint32_t eraseCount = 0;
    bool isBrowser = false;
    bool browserFix = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const std::u16string cur = engine_.CurrentCompositionUtf16();
        eraseCount = static_cast<uint32_t>(cur.empty() ? lastAiWord_.size() : cur.size());
        engine_.Reset();
        lastAiWord_.clear();
        isBrowser = IsBrowserProcess(activeExeLower_);
        browserFix = settings_.chromeAddressBarFix && isBrowser && likelyInBrowserOmnibox_;
    }
    aiPopupVisible_.store(false, std::memory_order_release);
    sending_.store(true, std::memory_order_release);
    SendReplacement(eraseCount, suggestionUtf16, {}, false, isBrowser, browserFix, false);
    sending_.store(false, std::memory_order_release);
}

void KeyboardHook::DispatchAiSuggestionAsync(const std::u16string& currentWord) {
    if (currentWord.size() < 2) {
        return;
    }
    bool shouldQuery = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (settings_.aiBridge.enabled &&
            !(settings_.aiBridge.blockSensitiveApps && isSensitiveWindowForAi_)) {
            shouldQuery = true;
            lastAiWord_ = currentWord;
        }
    }
    if (!shouldQuery) {
        return;
    }

    SuggestionContext ctx{};
    ctx.currentWord = currentWord;
    ctx.isSensitiveField = IsFocusedControlPassword();
    if (ctx.isSensitiveField) {
        return;
    }

    aiProvider_.RequestSuggestions(ctx, [this](std::vector<SuggestionItem> items) {
        if (items.empty()) return;
        HWND notify = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pendingAiItems_ = std::move(items);
            notify = notifyHwnd_;
        }
        if (notify) {
            PostMessageW(notify, WM_APP_AI_SUGGESTIONS, 0, 0);
        }
    });
}

void KeyboardHook::UpdateActiveProcess(bool applySmartSwitch) {
    HWND fg = GetForegroundWindow();
    DWORD pid = 0;
    if (fg) {
        GetWindowThreadProcessId(fg, &pid);
    }
    const std::string exe = GetActiveProcessNameLower();
    const std::string title = GetActiveWindowTitleUtf8();
    const bool fullscreenNow = IsFullscreenAppActive(exe);
    const bool sensitiveNow = vunikey::ai::IsSensitiveWindowOrProcess(exe, title);
    bool switched = false;
    bool newMode = false;
    HWND notify = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        engine_.Reset();
        activePid_ = pid;
        lastRootHwnd_ = fg ? GetAncestor(fg, GA_ROOT) : nullptr;
        likelyInBrowserOmnibox_ = false;
        isFullscreenGame_ = fullscreenNow;
        isSensitiveWindowForAi_ = sensitiveNow;
        lastAiWord_.clear();
        if (!exe.empty() && exe != activeExeLower_) {
            activeExeLower_ = exe;
            if (applySmartSwitch && settings_.smartSwitchPerApp) {
                const auto it = settings_.perAppMode.find(exe);
                if (it != settings_.perAppMode.end() && it->second != settings_.vietnameseEnabled) {
                    settings_.vietnameseEnabled = it->second;
                    newMode = it->second;
                    switched = true;
                    g_sharedState.WriteMode(newMode);
                    notify = notifyHwnd_;
                }
            }
        }
    }
    if (aiPopupVisible_.exchange(false, std::memory_order_acq_rel)) {
        aiProvider_.CancelPending();
        HWND hNotify = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            hNotify = notifyHwnd_;
        }
        if (hNotify) {
            PostMessageW(hNotify, WM_APP_AI_HIDE, 0, 0);
        }
    }
    NotifyFocusChangedForPasswordCheck();
    if (switched && notify) {
        PostMessageW(notify, WM_APP_MODE_CHANGED, newMode ? 1 : 0, 0);
    }
}

void KeyboardHook::ToggleVietnameseAndNotify() {
    bool newMode = false;
    HWND notify = nullptr;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        settings_.vietnameseEnabled = !settings_.vietnameseEnabled;
        newMode = settings_.vietnameseEnabled;
        if (settings_.smartSwitchPerApp && !activeExeLower_.empty()) {
            settings_.perAppMode[activeExeLower_] = newMode;
        }
        g_sharedState.WriteMode(newMode);
        engine_.Reset();
        notify = notifyHwnd_;
    }
    if (notify) {
        PostMessageW(notify, WM_APP_MODE_CHANGED, newMode ? 1 : 0, 0);
    }
}

LRESULT KeyboardHook::OnMouseEvent(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0) {
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        if (ms && (ms->flags & LLMHF_INJECTED) == 0 &&
            (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN)) {
            ResetEngine();
            NotifyFocusChangedForPasswordCheck();
            // Ước lượng nhanh người dùng click vào thanh địa chỉ (vùng trên cùng của cửa sổ trình duyệt)
            // hay vào khung chat/nội dung web để tránh gửi Space+BS nhầm vào ô chat web.
            HWND fg = GetForegroundWindow();
            if (fg) {
                RECT wr{};
                if (GetWindowRect(fg, &wr)) {
                    const int relY = static_cast<int>(ms->pt.y - wr.top);
                    int threshold = 115;
                    HMODULE user32 = GetModuleHandleW(L"user32.dll");
                    if (user32) {
                        using DpiFn = UINT(WINAPI*)(HWND);
                        auto fn = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
                        if (fn) {
                            const UINT dpi = fn(fg);
                            if (dpi >= 96) {
                                threshold = MulDiv(115, static_cast<int>(dpi), 96);
                            }
                        }
                    }
                    std::lock_guard<std::mutex> lock(mutex_);
                    likelyInBrowserOmnibox_ = IsBrowserProcess(activeExeLower_) && (relY >= 0 && relY <= threshold);
                }
            }
        }
    }
    return CallNextHookEx(mouseHook_, nCode, wParam, lParam);
}

void KeyboardHook::OnWinEvent(DWORD event, HWND hwnd) {
    if (event == EVENT_SYSTEM_FOREGROUND) {
        UpdateActiveProcess(true);
    } else if (event == EVENT_OBJECT_FOCUS) {
        NotifyFocusChangedForPasswordCheck();
        // SỬA LỖI EDGE "ddang" & EXCEL GÕ THẲNG VÀO Ô (P5-05):
        // - Trên Chrome/Edge, gõ ký tự đầu trên thanh địa chỉ làm popup gợi ý bắn EVENT_OBJECT_FOCUS cùng PID.
        // - Trên Microsoft Excel (excel.exe), gõ ký tự đầu vào ô chưa F2 làm focus chuyển EXCEL7 -> EXCEL6 cùng PID.
        // Chỉ reset khi focus thực sự sang tiến trình KHÁC hoặc sang cửa sổ cấp cao khác ngoài Browser/Excel.
        if (!hwnd) {
            return;
        }
        DWORD evPid = 0;
        GetWindowThreadProcessId(hwnd, &evPid);
        HWND evRoot = GetAncestor(hwnd, GA_ROOT);
        std::lock_guard<std::mutex> lock(mutex_);
        const bool keepBufferSamePid = IsBrowserProcess(activeExeLower_) || IsExcelProcess(activeExeLower_);
        if (evPid != activePid_ || (evRoot && evRoot != lastRootHwnd_ && !keepBufferSamePid)) {
            engine_.Reset();
            activePid_ = evPid;
            lastRootHwnd_ = evRoot;
        }
    }
}

LRESULT KeyboardHook::OnKeyboardEvent(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode < 0) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
    // CHẶN TRIỆT ĐỂ VÒNG LẶP / NHÂN ĐÔI KÝ TỰ:
    // 1. Bỏ qua mọi sự kiện đang phát ra trong lúc vUnikey gửi SendInput (sending_)
    // 2. Bỏ qua magic tag kInjectedMagic
    // 3. Bỏ qua mọi sự kiện có cờ LLKHF_INJECTED (từ Windows/app khác — kể cả khi dwExtraInfo bị xóa!)
    // 4. Bỏ qua gói Unicode VK_PACKET
    if (sending_.load(std::memory_order_acquire) ||
        kb->dwExtraInfo == kInjectedMagic ||
        (kb->flags & LLKHF_INJECTED) != 0 ||
        kb->vkCode == VK_PACKET) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    const bool isKeyDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
    const bool isKeyUp   = (wParam == WM_KEYUP   || wParam == WM_SYSKEYUP);
    const DWORD vk = kb->vkCode;

    // 1. Theo dõi phím bổ trợ (Ctrl, Shift trái/phải riêng biệt, Alt, Win)
    if (IsCtrlVk(vk)) {
        if (isKeyDown) {
            ctrlDown_ = true;
            if (shiftDown_) {
                ctrlShiftChordActive_ = true;
                otherKeyDuringChord_ = false;
            }
            shiftOnlyCandidate_ = false;
            ResetEngine();
        } else if (isKeyUp) {
            ctrlDown_ = false;
            if (ctrlShiftChordActive_ && !otherKeyDuringChord_) {
                SwitchHotkey hk{};
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    hk = settings_.switchHotkey;
                }
                if (hk == SwitchHotkey::CtrlShift) {
                    ctrlShiftChordActive_ = false;
                    ToggleVietnameseAndNotify();
                }
            }
            if (!ctrlDown_ && !shiftDown_) {
                ctrlShiftChordActive_ = false;
                otherKeyDuringChord_ = false;
            }
        }
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (IsShiftVk(vk)) {
        if (vk == VK_LSHIFT)      leftShiftDown_  = isKeyDown;
        else if (vk == VK_RSHIFT) rightShiftDown_ = isKeyDown;
        else { leftShiftDown_ = isKeyDown; rightShiftDown_ = isKeyDown; }

        shiftDown_ = leftShiftDown_ || rightShiftDown_;

        if (isKeyDown) {
            if (ctrlDown_) {
                ctrlShiftChordActive_ = true;
                otherKeyDuringChord_ = false;
                shiftOnlyCandidate_ = false;
            } else if (!altDown_ && !winDown_) {
                shiftOnlyCandidate_ = true;
            }
        } else if (isKeyUp && !shiftDown_) {
            if (ctrlShiftChordActive_ && !otherKeyDuringChord_) {
                SwitchHotkey hk{};
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    hk = settings_.switchHotkey;
                }
                if (hk == SwitchHotkey::CtrlShift) {
                    ctrlShiftChordActive_ = false;
                    ToggleVietnameseAndNotify();
                }
            } else if (shiftOnlyCandidate_ && !ctrlDown_ && !altDown_ && !winDown_) {
                EngineAction restoreAct{};
                bool is8Bit = false;
                bool browserFix = false;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (settings_.vietnameseEnabled && settings_.restoreRawOnShift) {
                        restoreAct = engine_.RestoreRaw();
                        is8Bit = (settings_.engine.encoding == Encoding::TCVN3 ||
                                  settings_.engine.encoding == Encoding::VNIWindows);
                        browserFix = settings_.chromeAddressBarFix && IsBrowserProcess(activeExeLower_);
                    }
                }
                if (restoreAct.kind == ActionKind::Commit &&
                    (restoreAct.backspaceCount > 0 || !restoreAct.replacementUtf16.empty() ||
                     !restoreAct.replacementEncodedBytes.empty())) {
                    const bool isBrowser = IsBrowserProcess(activeExeLower_);
                    sending_.store(true, std::memory_order_release);
                    SendReplacement(
                        restoreAct.backspaceCount,
                        restoreAct.replacementUtf16,
                        restoreAct.replacementEncodedBytes,
                        is8Bit,
                        isBrowser,
                        browserFix);
                    sending_.store(false, std::memory_order_release);
                }
            }
            shiftOnlyCandidate_ = false;
            if (!ctrlDown_ && !shiftDown_) {
                ctrlShiftChordActive_ = false;
                otherKeyDuringChord_ = false;
            }
        }
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (IsAltVk(vk)) {
        altDown_ = isKeyDown;
        shiftOnlyCandidate_ = false;
        if (isKeyDown) {
            ResetEngine();
        }
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (IsWinVk(vk)) {
        winDown_ = isKeyDown;
        shiftOnlyCandidate_ = false;
        if (isKeyDown) {
            ResetEngine();
        }
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    // Có phím khác được bấm trong khi giữ Ctrl/Shift -> không phải hotkey chuyển V/E
    if (isKeyDown) {
        if (ctrlShiftChordActive_) {
            otherKeyDuringChord_ = true;
        }
        shiftOnlyCandidate_ = false;
    }

    if (!isKeyDown) {
        if (lastEventWasSyntheticAlt_ && vk == 'Z') {
            lastEventWasSyntheticAlt_ = false;
            return 1;
        }
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    // 2. Phím tắt toàn cục Ctrl + Shift + F6 -> Chuyển mã Clipboard
    if (ctrlDown_ && shiftDown_ && !altDown_ && vk == VK_F6) {
        HWND notify = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            notify = notifyHwnd_;
        }
        if (notify) {
            PostMessageW(notify, WM_APP_CONVERT_CLIPBOARD, 0, 0);
            return 1;
        }
    }

    // 3. Phím tắt Alt + Z chuyển đổi Việt/Anh
    if (altDown_ && !ctrlDown_ && !winDown_ && vk == 'Z') {
        SwitchHotkey hk{};
        {
            std::lock_guard<std::mutex> lock(mutex_);
            hk = settings_.switchHotkey;
        }
        if (hk == SwitchHotkey::AltZ) {
            lastEventWasSyntheticAlt_ = true;
            SendDummyKeyToClearAltMenu();
            ToggleVietnameseAndNotify();
            return 1;
        }
    }

    // 3b. Phím tắt Alt + 1..3 chọn nhanh gợi ý khi popup NAHA AI Brains đang hiển thị (P7-02)
    if (altDown_ && !ctrlDown_ && !winDown_ && (vk == '1' || vk == '2' || vk == '3') &&
        aiPopupVisible_.load(std::memory_order_acquire)) {
        HWND notify = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            notify = notifyHwnd_;
        }
        if (notify) {
            SendDummyKeyToClearAltMenu();
            PostMessageW(notify, WM_APP_AI_PICK, static_cast<WPARAM>(vk - '1'), 0);
            return 1;
        }
    }

    // 4. Các phím điều hướng / xóa từ -> reset buffer
    switch (vk) {
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
        case VK_HOME: case VK_END:   case VK_PRIOR: case VK_NEXT:
        case VK_DELETE: case VK_ESCAPE: case VK_INSERT:
            ResetEngine();
            return CallNextHookEx(kbHook_, nCode, wParam, lParam);
        default:
            break;
    }

    // 5. Phím tắt hệ thống có Ctrl/Alt/Win -> reset và cho qua (kèm theo dõi focus thanh địa chỉ trình duyệt)
    if (ctrlDown_ || altDown_ || winDown_) {
        if ((ctrlDown_ && !altDown_ && (vk == 'L' || vk == 'T')) ||
            (altDown_ && !ctrlDown_ && vk == 'D')) {
            std::lock_guard<std::mutex> lock(mutex_);
            if (IsBrowserProcess(activeExeLower_)) {
                likelyInBrowserOmnibox_ = true;
            }
        }
        ResetEngine();
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (vk == VK_F6) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (IsBrowserProcess(activeExeLower_)) {
            likelyInBrowserOmnibox_ = true;
        }
        ResetEngine();
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    // 6. Kiểm tra nhanh trạng thái V/E, loại trừ, game fullscreen & ô mật khẩu (không giữ lock khi gọi Win32)
    bool enabled = false;
    bool protectPwd = false;
    bool is8Bit = false;
    bool chromeFix = false;
    bool inOmnibox = false;
    bool isExcluded = false;
    bool bypassFullscreen = false;
    bool legacyAnsiCompat = false;
    std::string exeCopy;
    DWORD activePidCopy = 0;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        enabled = settings_.vietnameseEnabled;
        protectPwd = settings_.protectPasswordFields;
        is8Bit = (settings_.engine.encoding == Encoding::TCVN3 ||
                  settings_.engine.encoding == Encoding::VNIWindows);
        chromeFix = settings_.chromeAddressBarFix;
        inOmnibox = likelyInBrowserOmnibox_;
        exeCopy = activeExeLower_;
        activePidCopy = activePid_;
        isExcluded = (!activeExeLower_.empty() && settings_.excludedApps.count(activeExeLower_) > 0);
        bypassFullscreen = settings_.autoBypassFullscreenGames && isFullscreenGame_;
        legacyAnsiCompat = is8Bit && (settings_.legacyGraphicsCompat || IsLegacyGraphicsProcess(activeExeLower_));
    }

    // Chống xử lý kép (P3-07) & nhả phím an toàn cho danh sách loại trừ (P4-04) / Game Fullscreen (P5-06)
    if (isExcluded || bypassFullscreen || (activePidCopy != 0 && g_sharedState.IsTsfActiveForPid(activePidCopy))) {
        ResetEngine();
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (!enabled) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (protectPwd && IsFocusedControlPassword()) {
        ResetEngine();
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    // 7. Chuyển đổi VK -> KeyEvent chuẩn hóa cho vUnikeyCore
    KeyEvent ev{};
    ev.isShift = shiftDown_;
    ev.isCapsLock = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;

    if (vk == VK_BACK) {
        ev.isBackspace = true;
    } else if (vk == VK_SPACE) {
        ev.isSpace = true;
    } else if (vk == VK_RETURN) {
        ev.isEnter = true;
        if (inOmnibox) {
            std::lock_guard<std::mutex> lock(mutex_);
            likelyInBrowserOmnibox_ = false;
        }
    } else if (vk == VK_TAB) {
        ev.isTab = true;
        if (inOmnibox) {
            std::lock_guard<std::mutex> lock(mutex_);
            likelyInBrowserOmnibox_ = false;
        }
    } else {
        ev.codePoint = TranslateVkToCodePoint(vk, kb->scanCode, shiftDown_, ev.isCapsLock);
        if (ev.codePoint == 0) {
            return CallNextHookEx(kbHook_, nCode, wParam, lParam);
        }
    }

    EngineAction act{};
    HWND warnHwnd = nullptr;
    std::u16string curWordForAi;
    bool aiEnabled = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        act = engine_.ProcessKey(ev);
        aiEnabled = settings_.aiBridge.enabled;
        if (aiEnabled) {
            curWordForAi = engine_.CurrentCompositionUtf16();
        }
        if (act.tcvn3RequiresUpperFont && !warnedTcvn3Upper_) {
            warnedTcvn3Upper_ = true;
            warnHwnd = notifyHwnd_;
        }
    }

    if (warnHwnd) {
        PostMessageW(warnHwnd, WM_APP_TCVN3_UPPER_WARN, 0, 0);
    }

    if (aiEnabled) {
        if (act.kind == ActionKind::Commit || act.kind == ActionKind::Reset) {
            if (aiPopupVisible_.exchange(false, std::memory_order_acq_rel)) {
                aiProvider_.CancelPending();
                HWND hNotify = nullptr;
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    hNotify = notifyHwnd_;
                }
                if (hNotify) {
                    PostMessageW(hNotify, WM_APP_AI_HIDE, 0, 0);
                }
            }
        } else if (curWordForAi.size() >= 2) {
            DispatchAiSuggestionAsync(curWordForAi);
        }
    }

    if (act.kind == ActionKind::PassThrough) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (act.kind == ActionKind::Reset) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    if (act.kind == ActionKind::Commit &&
        act.backspaceCount == 0 &&
        act.replacementUtf16.empty() &&
        act.replacementEncodedBytes.empty()) {
        return CallNextHookEx(kbHook_, nCode, wParam, lParam);
    }

    // Gửi thay thế (tách ra ngoài lock để không bao giờ block luồng + chặn re-entrancy)
    const bool isBrowser = IsBrowserProcess(exeCopy);
    // CHỈ bật workaround Space+BS khi đang ở thanh địa chỉ trình duyệt (inOmnibox = true)
    const bool useBrowserOmniboxFix = chromeFix && isBrowser && inOmnibox;
    sending_.store(true, std::memory_order_release);
    SendReplacement(
        act.backspaceCount,
        act.replacementUtf16,
        act.replacementEncodedBytes,
        is8Bit,
        isBrowser,
        useBrowserOmniboxFix,
        legacyAnsiCompat);
    sending_.store(false, std::memory_order_release);

    // Chặn phím gốc vì vUnikey đã xử lý và phát chuỗi thay thế
    return 1;
}

} // namespace vunikey::hook
