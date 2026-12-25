#include "vunikey/hook/window_info.hpp"
#include "vunikey/utf.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <uiautomation.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <string>

namespace vunikey::hook {

namespace {

constexpr auto kBrowserNames = std::to_array<std::string_view>({
    "chrome.exe",
    "msedge.exe",
    "brave.exe",
    "coccoc.exe",
    "browser.exe", // Cốc Cốc cũ
    "firefox.exe",
    "opera.exe",
    "vivaldi.exe",
});

constexpr auto kLegacyGraphicsNames = std::to_array<std::string_view>({
    "photoshop.exe",
    "illustrator.exe",
    "acad.exe",
    "coreldrw.exe",
    "indesign.exe",
    "afterfx.exe",
});

// Inline GUID constants để tránh khác biệt link uuid giữa MinGW & MSVC
constexpr GUID kClsidCUIAutomation = {
    0xff48dba4, 0x60ef, 0x4201, { 0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e }
};
constexpr GUID kIidIUIAutomation = {
    0x30cbe57d, 0xd9d0, 0x452a, { 0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee }
};

std::atomic<bool> g_uiaIsPassword{false};
std::atomic<bool> g_pwdMonitorStop{false};
HANDLE g_pwdWakeEvent = nullptr;
HANDLE g_pwdThread = nullptr;

DWORD WINAPI PasswordMonitorThreadProc(LPVOID /*param*/) {
    const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IUIAutomation* uia = nullptr;
    if (SUCCEEDED(hrCo)) {
        CoCreateInstance(
            kClsidCUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
            kIidIUIAutomation, reinterpret_cast<void**>(&uia));
    }

    while (!g_pwdMonitorStop.load(std::memory_order_acquire)) {
        const DWORD waitRes = WaitForSingleObject(g_pwdWakeEvent, 1500);
        if (g_pwdMonitorStop.load(std::memory_order_acquire)) {
            break;
        }
        if (waitRes == WAIT_OBJECT_0) {
            // Debounce ngắn để trình duyệt/Electron cập nhật xong focus DOM
            Sleep(25);
        }
        if (!uia) {
            g_uiaIsPassword.store(false, std::memory_order_relaxed);
            continue;
        }

        bool isPwd = false;
        IUIAutomationElement* focused = nullptr;
        if (SUCCEEDED(uia->GetFocusedElement(&focused)) && focused) {
            BOOL uiaPwd = FALSE;
            if (SUCCEEDED(focused->get_CurrentIsPassword(&uiaPwd)) && uiaPwd != FALSE) {
                isPwd = true;
            }
            focused->Release();
        }
        g_uiaIsPassword.store(isPwd, std::memory_order_relaxed);
    }

    if (uia) {
        uia->Release();
    }
    if (SUCCEEDED(hrCo)) {
        CoUninitialize();
    }
    g_uiaIsPassword.store(false, std::memory_order_relaxed);
    return 0;
}

bool IsFocusedControlWin32Password() noexcept {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        return false;
    }
    const DWORD tid = GetWindowThreadProcessId(fg, nullptr);
    if (tid == 0) {
        return false;
    }
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(GUITHREADINFO);
    if (!GetGUIThreadInfo(tid, &gti) || !gti.hwndFocus) {
        return false;
    }
    const LONG_PTR style = GetWindowLongPtrW(gti.hwndFocus, GWL_STYLE);
    return (style & ES_PASSWORD) != 0;
}

} // namespace

std::string GetActiveProcessNameLower() {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        return {};
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == 0) {
        return {};
    }

    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) {
        return {};
    }

    wchar_t fullPath[MAX_PATH * 2]{};
    DWORD size = static_cast<DWORD>(std::size(fullPath));
    std::string result;
    if (QueryFullProcessImageNameW(proc, 0, fullPath, &size) && size > 0) {
        std::wstring_view pathView(fullPath, size);
        const std::size_t slash = pathView.find_last_of(L"\\/");
        const std::wstring_view baseName = (slash == std::wstring_view::npos) ? pathView : pathView.substr(slash + 1);
        std::u16string u16(reinterpret_cast<const char16_t*>(baseName.data()), baseName.size());
        result = Utf16ToUtf8(u16);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
            return static_cast<char>((ch >= 'A' && ch <= 'Z') ? (ch + 32) : ch);
        });
    }
    CloseHandle(proc);
    return result;
}

std::string GetActiveWindowTitleUtf8() {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        return {};
    }
    wchar_t title[512]{};
    const int len = GetWindowTextW(fg, title, static_cast<int>(std::size(title)));
    if (len <= 0) {
        return {};
    }
    std::u16string u16(reinterpret_cast<const char16_t*>(title), static_cast<std::size_t>(len));
    return Utf16ToUtf8(u16);
}

bool IsBrowserProcess(std::string_view exeNameLower) noexcept {
    for (std::string_view name : kBrowserNames) {
        if (exeNameLower == name) {
            return true;
        }
    }
    return false;
}

bool IsExcelProcess(std::string_view exeNameLower) noexcept {
    return exeNameLower == "excel.exe";
}

bool IsLegacyGraphicsProcess(std::string_view exeNameLower) noexcept {
    for (std::string_view name : kLegacyGraphicsNames) {
        if (exeNameLower == name) {
            return true;
        }
    }
    return false;
}

bool IsFullscreenAppActive(std::string_view activeExeLower) noexcept {
    // Không bao giờ coi trình duyệt (vd xem YouTube fullscreen rồi gõ chat) hay explorer là game D3D
    if (activeExeLower.empty() || activeExeLower == "explorer.exe" || IsBrowserProcess(activeExeLower)) {
        return false;
    }
    QUERY_USER_NOTIFICATION_STATE state = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&state))) {
        return state == QUNS_RUNNING_D3D_FULL_SCREEN;
    }
    return false;
}

void StartPasswordMonitor() noexcept {
    if (g_pwdThread) {
        return;
    }
    g_pwdMonitorStop.store(false, std::memory_order_release);
    g_uiaIsPassword.store(false, std::memory_order_relaxed);
    g_pwdWakeEvent = CreateEventW(nullptr, FALSE, TRUE, nullptr);
    if (!g_pwdWakeEvent) {
        return;
    }
    g_pwdThread = CreateThread(nullptr, 0, PasswordMonitorThreadProc, nullptr, 0, nullptr);
    if (!g_pwdThread) {
        CloseHandle(g_pwdWakeEvent);
        g_pwdWakeEvent = nullptr;
    }
}

void StopPasswordMonitor() noexcept {
    if (!g_pwdThread) {
        return;
    }
    g_pwdMonitorStop.store(true, std::memory_order_release);
    if (g_pwdWakeEvent) {
        SetEvent(g_pwdWakeEvent);
    }
    WaitForSingleObject(g_pwdThread, 1000);
    CloseHandle(g_pwdThread);
    g_pwdThread = nullptr;
    if (g_pwdWakeEvent) {
        CloseHandle(g_pwdWakeEvent);
        g_pwdWakeEvent = nullptr;
    }
    g_uiaIsPassword.store(false, std::memory_order_relaxed);
}

void NotifyFocusChangedForPasswordCheck() noexcept {
    if (g_pwdWakeEvent) {
        SetEvent(g_pwdWakeEvent);
    }
}

bool IsFocusedControlPassword() noexcept {
    if (g_uiaIsPassword.load(std::memory_order_relaxed)) {
        return true;
    }
    return IsFocusedControlWin32Password();
}

} // namespace vunikey::hook
