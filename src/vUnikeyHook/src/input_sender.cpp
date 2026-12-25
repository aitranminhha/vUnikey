#include "vunikey/hook/input_sender.hpp"

#include <cstring>
#include <vector>

namespace vunikey::hook {

namespace {

void PushVirtualKey(std::vector<INPUT>& inputs, WORD vk, bool keyUp) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = keyUp ? KEYEVENTF_KEYUP : 0;
    in.ki.dwExtraInfo = kInjectedMagic;
    inputs.push_back(in);
}

void PushUnicodeChar(std::vector<INPUT>& inputs, wchar_t ch) {
    // Gửi phím vật lý thật (VK_SPACE / VK_RETURN / VK_TAB) để Win11 Notepad (RichEditD2DPT)
    // và trình soạn thảo rich-text trên web không bỏ qua LF (\n) hoặc làm lệch ranh giới từ.
    if (ch == L' ') {
        PushVirtualKey(inputs, VK_SPACE, false);
        PushVirtualKey(inputs, VK_SPACE, true);
        return;
    }
    if (ch == L'\n') {
        PushVirtualKey(inputs, VK_RETURN, false);
        PushVirtualKey(inputs, VK_RETURN, true);
        return;
    }
    if (ch == L'\t') {
        PushVirtualKey(inputs, VK_TAB, false);
        PushVirtualKey(inputs, VK_TAB, true);
        return;
    }

    INPUT down{};
    down.type = INPUT_KEYBOARD;
    down.ki.wVk = 0;
    down.ki.wScan = static_cast<WORD>(ch);
    down.ki.dwFlags = KEYEVENTF_UNICODE;
    down.ki.dwExtraInfo = kInjectedMagic;
    inputs.push_back(down);

    INPUT up = down;
    up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
    inputs.push_back(up);
}

bool TryOpenClipboardFast() {
    for (int i = 0; i < 4; ++i) {
        if (OpenClipboard(nullptr)) {
            return true;
        }
        Sleep(2);
    }
    return false;
}

// Chế độ xuất chuyên biệt cho app đồ họa/kế toán cũ (.VnTime / VNI-Times trên Photoshop, AutoCAD, CorelDRAW):
// Dán song song CF_TEXT (byte 8-bit) + CF_UNICODETEXT (CP1252) và tự khôi phục Clipboard cũ.
bool TryPaste8BitViaClipboard(const std::string& encodedBytes, const std::wstring& wide1252) {
    if (encodedBytes.empty()) {
        return true;
    }
    if (!TryOpenClipboardFast()) {
        return false;
    }

    // Lưu tạm văn bản Clipboard cũ nếu có (giới hạn 128 KB để không ảnh hưởng hiệu năng)
    bool hadPrevText = false;
    std::wstring prevText;
    if (HANDLE hOld = GetClipboardData(CF_UNICODETEXT)) {
        const SIZE_T sz = GlobalSize(hOld);
        if (sz > 0 && sz <= 128 * 1024) {
            if (const auto* ptr = static_cast<const wchar_t*>(GlobalLock(hOld))) {
                prevText = ptr;
                hadPrevText = true;
                GlobalUnlock(hOld);
            }
        }
    }

    EmptyClipboard();

    HGLOBAL hAnsi = GlobalAlloc(GMEM_MOVEABLE, encodedBytes.size() + 1);
    if (hAnsi) {
        if (auto* p = static_cast<char*>(GlobalLock(hAnsi))) {
            std::memcpy(p, encodedBytes.data(), encodedBytes.size());
            p[encodedBytes.size()] = '\0';
            GlobalUnlock(hAnsi);
        }
        if (!SetClipboardData(CF_TEXT, hAnsi)) {
            GlobalFree(hAnsi);
        }
    }

    if (!wide1252.empty()) {
        const std::size_t bytes = (wide1252.size() + 1) * sizeof(wchar_t);
        HGLOBAL hUni = GlobalAlloc(GMEM_MOVEABLE, bytes);
        if (hUni) {
            if (auto* p = static_cast<wchar_t*>(GlobalLock(hUni))) {
                std::memcpy(p, wide1252.c_str(), bytes);
                GlobalUnlock(hUni);
            }
            if (!SetClipboardData(CF_UNICODETEXT, hUni)) {
                GlobalFree(hUni);
            }
        }
    }
    CloseClipboard();

    // Gửi Ctrl + V có gắn kInjectedMagic
    std::vector<INPUT> paste;
    paste.reserve(4);
    PushVirtualKey(paste, VK_CONTROL, false);
    PushVirtualKey(paste, 'V', false);
    PushVirtualKey(paste, 'V', true);
    PushVirtualKey(paste, VK_CONTROL, true);
    SendInput(static_cast<UINT>(paste.size()), paste.data(), sizeof(INPUT));

    // Đợi ứng dụng đồ họa nhận xong Ctrl+V rồi khôi phục lại Clipboard cũ
    if (hadPrevText) {
        Sleep(18);
        if (TryOpenClipboardFast()) {
            EmptyClipboard();
            const std::size_t bytes = (prevText.size() + 1) * sizeof(wchar_t);
            HGLOBAL hRestore = GlobalAlloc(GMEM_MOVEABLE, bytes);
            if (hRestore) {
                if (auto* p = static_cast<wchar_t*>(GlobalLock(hRestore))) {
                    std::memcpy(p, prevText.c_str(), bytes);
                    GlobalUnlock(hRestore);
                }
                if (!SetClipboardData(CF_UNICODETEXT, hRestore)) {
                    GlobalFree(hRestore);
                }
            }
            CloseClipboard();
        }
    }
    return true;
}

} // namespace

void SendReplacement(
    uint32_t backspaceCount,
    const std::u16string& textUtf16,
    const std::string& encodedBytes,
    bool is8BitEncoding,
    bool /*isBrowserProcess*/,
    bool browserOmniboxFix,
    bool legacyAnsiClipboardMode) {

    const bool hasErase = (backspaceCount > 0 || browserOmniboxFix);

    // 1. Pha xóa ký tự (VK_BACK)
    std::vector<INPUT> eraseInputs;
    if (hasErase) {
        eraseInputs.reserve((static_cast<std::size_t>(backspaceCount) + 2) * 2);

        // CHỈ gửi Space + Backspace khi đang ở thanh địa chỉ trình duyệt (Omnibox)
        if (browserOmniboxFix && backspaceCount > 0) {
            PushVirtualKey(eraseInputs, VK_SPACE, false);
            PushVirtualKey(eraseInputs, VK_SPACE, true);
            PushVirtualKey(eraseInputs, VK_BACK, false);
            PushVirtualKey(eraseInputs, VK_BACK, true);
        }

        for (uint32_t i = 0; i < backspaceCount; ++i) {
            PushVirtualKey(eraseInputs, VK_BACK, false);
            PushVirtualKey(eraseInputs, VK_BACK, true);
        }
    }

    // 2. Pha chuẩn bị ký tự mới
    std::wstring wide1252;
    std::vector<wchar_t> chars;
    if (is8BitEncoding) {
        if (!encodedBytes.empty()) {
            const int wlen = MultiByteToWideChar(
                1252, 0, encodedBytes.data(), static_cast<int>(encodedBytes.size()), nullptr, 0);
            if (wlen > 0) {
                wide1252.assign(static_cast<std::size_t>(wlen), L'\0');
                MultiByteToWideChar(
                    1252, 0, encodedBytes.data(), static_cast<int>(encodedBytes.size()), wide1252.data(), wlen);
                chars.assign(wide1252.begin(), wide1252.end());
            }
        }
    } else {
        chars.reserve(textUtf16.size());
        for (char16_t ch : textUtf16) {
            chars.push_back(static_cast<wchar_t>(ch));
        }
    }

    if (!eraseInputs.empty()) {
        SendInput(static_cast<UINT>(eraseInputs.size()), eraseInputs.data(), sizeof(INPUT));
        if (!chars.empty()) {
            Sleep(3);
        }
    }

    if (is8BitEncoding && legacyAnsiClipboardMode && !encodedBytes.empty()) {
        if (TryPaste8BitViaClipboard(encodedBytes, wide1252)) {
            return;
        }
    }

    // Gửi từng cặp down+up riêng để tránh lỗi Win11 Notepad/WinUI gộp burst KEYEVENTF_UNICODE (EX->XX)
    if (!chars.empty()) {
        const DWORD charDelayMs = (chars.size() <= 16) ? 3 : ((chars.size() <= 60) ? 1 : 0);
        for (std::size_t i = 0; i < chars.size(); ++i) {
            std::vector<INPUT> one;
            one.reserve(2);
            PushUnicodeChar(one, chars[i]);
            SendInput(static_cast<UINT>(one.size()), one.data(), sizeof(INPUT));
            if (charDelayMs > 0 && i + 1 < chars.size()) {
                Sleep(charDelayMs);
            }
        }
    }
}

void SendDummyKeyToClearAltMenu() {
    INPUT inputs[2]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = 0xE8;
    inputs[0].ki.dwExtraInfo = kInjectedMagic;

    inputs[1] = inputs[0];
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, inputs, sizeof(INPUT));
}

} // namespace vunikey::hook
