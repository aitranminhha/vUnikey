#pragma once

#include "vunikey/hook/app_settings.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

namespace vunikey::ui {

inline constexpr UINT WM_TRAY_CALLBACK = WM_APP + 201;

// ID lệnh menu chuột phải trên System Tray
enum TrayMenuId : UINT {
    IDM_TOGGLE_MODE       = 1001,
    IDM_METHOD_TELEX      = 1010,
    IDM_METHOD_VNI        = 1011,
    IDM_METHOD_VIQR       = 1012,
    IDM_ENC_NFC           = 1020,
    IDM_ENC_NFD           = 1021,
    IDM_ENC_TCVN3         = 1022,
    IDM_ENC_VNI           = 1023,
    IDM_TOGGLE_NEW_TONE   = 1030,
    IDM_TOGGLE_SPELLCHECK = 1031,
    IDM_TOGGLE_MACRO      = 1032,
    IDM_CONVERT_CLIPBOARD = 1040,
    IDM_OPEN_MACRO_MGR    = 1041,
    IDM_OPEN_SMART_SWITCH = 1042,
    IDM_OPEN_AI_BRIDGE    = 1043,
    IDM_TOGGLE_UI_LANG    = 1045,
    IDM_CHECK_UPDATE      = 1046,
    IDM_RESTART_AS_ADMIN  = 1047,
    IDM_OPEN_SETTINGS     = 1050,
    IDM_EXIT              = 1099,
};

class TrayIcon {
public:
    TrayIcon() = default;
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Create(HWND hwnd, bool vietnameseEnabled);
    void Remove() noexcept;
    void Restore(bool vietnameseEnabled); // Gọi lại khi explorer.exe restart (TaskbarCreated)

    void UpdateMode(bool vietnameseEnabled);
    void ShowBalloon(const wchar_t* title, const wchar_t* text, DWORD flags = NIIF_INFO);
    void ShowContextMenu(HWND hwnd, const vunikey::hook::AppSettings& settings);

private:
    HWND hwnd_ = nullptr;
    HICON iconV_ = nullptr;
    HICON iconE_ = nullptr;
    bool added_ = false;
    UINT currentDpi_ = 96;

    void BuildIconsForDpi(UINT dpi);
    void DestroyIcons() noexcept;
    HICON CreateLetterBadgeIcon(wchar_t letter, COLORREF bgColor, int sizePx);
};

} // namespace vunikey::ui
