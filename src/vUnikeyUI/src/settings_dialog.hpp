#pragma once

#include "vunikey/hook/app_settings.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>

namespace vunikey::ui {

using SettingsSavedCallback = std::function<void(const vunikey::hook::AppSettings&)>;
using ReloadMacroCallback = std::function<bool(const std::string&)>;

// Mở hộp thoại cấu hình Win32 thuần (tự co giãn DPI, mở tức thì)
void ShowSettingsDialog(
    HWND ownerHwnd,
    const vunikey::hook::AppSettings& currentSettings,
    SettingsSavedCallback onSaved,
    ReloadMacroCallback onReloadMacro);

// Mở hộp thoại công cụ Chuyển mã Clipboard (NFC <-> NFD <-> TCVN3 <-> VNI Windows)
void ShowClipboardConverterDialog(HWND ownerHwnd);

} // namespace vunikey::ui
