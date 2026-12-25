#include "vunikey/hook/input_sender.hpp"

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

} // namespace

void SendReplacement(
    uint32_t backspaceCount,
    const std::u16string& textUtf16,
    const std::string& encodedBytes,
    bool is8BitEncoding,
    bool /*isBrowserProcess*/,
    bool browserOmniboxFix) {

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

    // 2. Pha chèn ký tự mới (mỗi ký tự là 1 cặp down+up riêng để tránh lỗi Win11 Notepad/WinUI
    //    gộp burst KEYEVENTF_UNICODE/VK_PACKET làm ký tự trước bị ghi đè thành ký tự cuối, vd: EX->XX, Ex->xx)
    std::vector<wchar_t> chars;
    if (is8BitEncoding) {
        if (!encodedBytes.empty()) {
            const int wlen = MultiByteToWideChar(
                1252, 0, encodedBytes.data(), static_cast<int>(encodedBytes.size()), nullptr, 0);
            if (wlen > 0) {
                std::wstring wide(static_cast<std::size_t>(wlen), L'\0');
                MultiByteToWideChar(
                    1252, 0, encodedBytes.data(), static_cast<int>(encodedBytes.size()), wide.data(), wlen);
                chars.assign(wide.begin(), wide.end());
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
