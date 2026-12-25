#pragma once

#include "vunikey/hook/app_settings.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace vunikey::ui {

// Kiểm tra cập nhật thủ công (Opt-in 100%, chỉ gọi GitHub API khi người dùng bấm nút)
// Chạy bất đồng bộ trên worker thread để không bao giờ treo giao diện.
void CheckForUpdatesAsync(HWND ownerHwnd, vunikey::hook::UiLanguage lang);

} // namespace vunikey::ui
