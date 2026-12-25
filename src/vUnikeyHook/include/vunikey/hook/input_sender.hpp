#pragma once

#include <cstdint>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace vunikey::hook {

// Dấu nhận diện các sự kiện bàn phím do chính vUnikey phát ra (tránh lặp vô tận)
inline constexpr ULONG_PTR kInjectedMagic = static_cast<ULONG_PTR>(0x56554E4BUL); // "VUNK"

// Gửi tổ hợp xóa (VK_BACK) và chuỗi ký tự thay thế (Unicode UTF-16 hoặc byte 8-bit TCVN3/VNI)
// isBrowserProcess: bật khoảng nghỉ siêu ngắn (3ms) giữa pha xóa và pha chèn để Chrome/Edge/Quill không nhân đôi ký tự (WWord)
// browserOmniboxFix: chỉ bật Space+BS khi đang ở thanh địa chỉ trình duyệt (Omnibox)
void SendReplacement(
    uint32_t backspaceCount,
    const std::u16string& textUtf16,
    const std::string& encodedBytes,
    bool is8BitEncoding,
    bool isBrowserProcess,
    bool browserOmniboxFix,
    bool legacyAnsiClipboardMode = false);

// Gửi phím vô hại (0xE8) để ngăn Windows kích hoạt thanh menu sau phím tắt Alt+Z
void SendDummyKeyToClearAltMenu();

} // namespace vunikey::hook
