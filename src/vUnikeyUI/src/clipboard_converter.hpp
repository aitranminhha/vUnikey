#pragma once

#include "vunikey/converter.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <string>

namespace vunikey::ui {

struct ClipboardConvertReport {
    bool success = false;
    bool tcvn3RequiresUpperFont = false;
    std::wstring message;
};

// Chuyển mã văn bản trong Clipboard có cơ chế thử lại an toàn khi OpenClipboard đang bị khóa
ClipboardConvertReport ConvertClipboardText(
    HWND ownerHwnd,
    vunikey::Encoding source,
    vunikey::Encoding target,
    const vunikey::ConvertOptions& opts = {});

} // namespace vunikey::ui
