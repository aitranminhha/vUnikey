#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>
#include <string>

namespace vunikey::ui {

// Mở hộp thoại Quản lý Gõ tắt (Macro) trực quan (hỗ trợ Import/Export file .txt tương thích UniKey)
void ShowMacroManagerDialog(
    HWND owner,
    const std::string& macroFilePathUtf8,
    std::function<bool(const std::string&)> onReloadMacro);

} // namespace vunikey::ui
