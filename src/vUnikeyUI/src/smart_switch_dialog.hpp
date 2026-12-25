#pragma once

#include "vunikey/hook/app_settings.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>

namespace vunikey::ui {

// Mở hộp thoại Smart Switch theo ứng dụng, Danh sách loại trừ (P4-04) & Sao lưu/Khôi phục cấu hình (P4-07)
void ShowSmartSwitchDialog(
    HWND owner,
    const vunikey::hook::AppSettings& currentSettings,
    std::function<void(const vunikey::hook::AppSettings&)> onApplySettings);

} // namespace vunikey::ui
