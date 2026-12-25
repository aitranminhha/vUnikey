#pragma once

#include "vunikey/hook/app_settings.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>

namespace vunikey::ui {

// Hộp thoại cấu hình cầu nối NAHA AI Brains (P7-01, P7-02, P7-03: Opt-in, Local-only, Privacy Guard)
void ShowAiBridgeDialog(
    HWND owner,
    const vunikey::hook::AppSettings& currentSettings,
    std::function<void(const vunikey::hook::AppSettings&)> onApplySettings);

} // namespace vunikey::ui
