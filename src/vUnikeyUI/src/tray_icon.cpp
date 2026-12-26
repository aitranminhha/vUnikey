#include "tray_icon.hpp"

#include <shellapi.h>

namespace vunikey::ui {

namespace {

int GetSmallIconSizeForDpi(UINT dpi) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        using Fn = int(WINAPI*)(int, UINT);
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetSystemMetricsForDpi")));
        if (fn) {
            const int s = fn(SM_CXSMICON, dpi);
            if (s > 0) return s;
        }
    }
    const int s = GetSystemMetrics(SM_CXSMICON);
    return s > 0 ? s : 16;
}

UINT GetWindowDpiSafe(HWND hwnd) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32 && hwnd) {
        using Fn = UINT(WINAPI*)(HWND);
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(user32, "GetDpiForWindow")));
        if (fn) {
            const UINT d = fn(hwnd);
            if (d >= 96) return d;
        }
    }
    return 96;
}

} // namespace

TrayIcon::~TrayIcon() {
    Remove();
    DestroyIcons();
}

void TrayIcon::DestroyIcons() noexcept {
    if (iconV_) {
        DestroyIcon(iconV_);
        iconV_ = nullptr;
    }
    if (iconE_) {
        DestroyIcon(iconE_);
        iconE_ = nullptr;
    }
}

HICON TrayIcon::CreateLetterBadgeIcon(wchar_t letter, COLORREF bgColor, int sizePx) {
    const int sz = (sizePx < 16) ? 16 : sizePx;
    // Vẽ ở độ phân giải 32-bit DIB sắc nét có nền bo góc cho cả Dark & Light Taskbar
    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sz;
    bmi.bmiHeader.biHeight = -sz; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP colorBmp = CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP maskBmp = CreateBitmap(sz, sz, 1, 1, nullptr);

    HGDIOBJ oldBmp = SelectObject(memDc, colorBmp);

    // Xóa nền trong suốt
    RECT full{ 0, 0, sz, sz };
    HBRUSH zeroBrush = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    FillRect(memDc, &full, zeroBrush);

    // Vẽ khung bo góc màu nổi (đỏ cho V, xanh cho E)
    const int r = (sz >= 24) ? (sz / 5) : 3;
    HBRUSH badgeBrush = CreateSolidBrush(bgColor);
    HPEN nullPen = static_cast<HPEN>(GetStockObject(NULL_PEN));
    HGDIOBJ oldBrush = SelectObject(memDc, badgeBrush);
    HGDIOBJ oldPen = SelectObject(memDc, nullPen);
    RoundRect(memDc, 0, 0, sz + 1, sz + 1, r * 2, r * 2);
    SelectObject(memDc, oldPen);
    SelectObject(memDc, oldBrush);
    DeleteObject(badgeBrush);

    // Vẽ chữ cái V / E trắng đậm căn giữa
    SetBkMode(memDc, TRANSPARENT);
    SetTextColor(memDc, RGB(255, 255, 255));
    HFONT font = CreateFontW(
        -MulDiv(sz, 82, 100), 0, 0, 0, FW_HEAVY, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(memDc, font);
    wchar_t text[2]{ letter, L'\0' };
    DrawTextW(memDc, text, 1, &full, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(memDc, oldFont);
    DeleteObject(font);

    // Đảm bảo kênh alpha = 255 cho các pixel đã vẽ trên nền trong suốt
    if (bits) {
        auto* px = static_cast<DWORD*>(bits);
        const int total = sz * sz;
        for (int i = 0; i < total; ++i) {
            if ((px[i] & 0x00FFFFFFu) != 0) {
                px[i] |= 0xFF000000u;
            }
        }
    }

    SelectObject(memDc, oldBmp);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = maskBmp;
    ii.hbmColor = colorBmp;
    HICON icon = CreateIconIndirect(&ii);

    DeleteObject(colorBmp);
    DeleteObject(maskBmp);
    return icon;
}

void TrayIcon::BuildIconsForDpi(UINT dpi) {
    DestroyIcons();
    currentDpi_ = dpi;
    const int sz = GetSmallIconSizeForDpi(dpi);
    iconV_ = CreateLetterBadgeIcon(L'V', RGB(220, 38, 38), sz); // Đỏ (#DC2626)
    iconE_ = CreateLetterBadgeIcon(L'E', RGB(37, 99, 235), sz); // Xanh dương (#2563EB)
}

bool TrayIcon::Create(HWND hwnd, bool vietnameseEnabled) {
    hwnd_ = hwnd;
    BuildIconsForDpi(GetWindowDpiSafe(hwnd));

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    nid.uCallbackMessage = WM_TRAY_CALLBACK;
    nid.hIcon = vietnameseEnabled ? iconV_ : iconE_;
    lstrcpynW(nid.szTip,
              vietnameseEnabled ? L"vUnikey — Chế độ Tiếng Việt (V)" : L"vUnikey — Chế độ Tiếng Anh (E)",
              static_cast<int>(std::size(nid.szTip)));

    added_ = Shell_NotifyIconW(NIM_ADD, &nid) != FALSE;
    return added_;
}

void TrayIcon::Restore(bool vietnameseEnabled) {
    if (!hwnd_) return;
    added_ = false;
    Create(hwnd_, vietnameseEnabled);
}

void TrayIcon::Remove() noexcept {
    if (!added_ || !hwnd_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    added_ = false;
}

void TrayIcon::UpdateMode(bool vietnameseEnabled) {
    if (!added_ || !hwnd_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_ICON | NIF_TIP;
    nid.hIcon = vietnameseEnabled ? iconV_ : iconE_;
    lstrcpynW(nid.szTip,
              vietnameseEnabled ? L"vUnikey — Chế độ Tiếng Việt (V)" : L"vUnikey — Chế độ Tiếng Anh (E)",
              static_cast<int>(std::size(nid.szTip)));
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayIcon::ShowBalloon(const wchar_t* title, const wchar_t* text, DWORD flags) {
    if (!added_ || !hwnd_) return;
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(NOTIFYICONDATAW);
    nid.hWnd = hwnd_;
    nid.uID = 1;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = flags;
    lstrcpynW(nid.szInfoTitle, title ? title : L"vUnikey", static_cast<int>(std::size(nid.szInfoTitle)));
    lstrcpynW(nid.szInfo, text ? text : L"", static_cast<int>(std::size(nid.szInfo)));
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

void TrayIcon::ShowContextMenu(HWND hwnd, const vunikey::hook::AppSettings& s) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    const auto lang = s.uiLanguage;
    auto T = [lang](const wchar_t* vi, const wchar_t* en) {
        return (lang == vunikey::hook::UiLanguage::English) ? en : vi;
    };

    AppendMenuW(menu, MF_STRING, IDM_TOGGLE_MODE,
                s.vietnameseEnabled
                    ? T(L"Chuyển sang Tiếng Anh (E)", L"Switch to English (E)")
                    : T(L"Chuyển sang Tiếng Việt (V)", L"Switch to Vietnamese (V)"));
    SetMenuDefaultItem(menu, IDM_TOGGLE_MODE, FALSE);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    // Submenu Kiểu gõ
    HMENU methodMenu = CreatePopupMenu();
    AppendMenuW(methodMenu, MF_STRING | (s.engine.inputMethod == vunikey::InputMethod::Telex ? MF_CHECKED : 0), IDM_METHOD_TELEX, L"Telex");
    AppendMenuW(methodMenu, MF_STRING | (s.engine.inputMethod == vunikey::InputMethod::VNI   ? MF_CHECKED : 0), IDM_METHOD_VNI,   L"VNI");
    AppendMenuW(methodMenu, MF_STRING | (s.engine.inputMethod == vunikey::InputMethod::VIQR  ? MF_CHECKED : 0), IDM_METHOD_VIQR,  L"VIQR");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(methodMenu), T(L"Kiểu gõ", L"Input Method"));

    // Submenu Bảng mã
    HMENU encMenu = CreatePopupMenu();
    AppendMenuW(encMenu, MF_STRING | (s.engine.encoding == vunikey::Encoding::UnicodeNFC ? MF_CHECKED : 0), IDM_ENC_NFC,   T(L"Unicode dựng sẵn (NFC)", L"Unicode Precomposed (NFC)"));
    AppendMenuW(encMenu, MF_STRING | (s.engine.encoding == vunikey::Encoding::UnicodeNFD ? MF_CHECKED : 0), IDM_ENC_NFD,   T(L"Unicode tổ hợp (NFD)",   L"Unicode Decomposed (NFD)"));
    AppendMenuW(encMenu, MF_STRING | (s.engine.encoding == vunikey::Encoding::TCVN3      ? MF_CHECKED : 0), IDM_ENC_TCVN3, L"TCVN3 (ABC / .VnTime)");
    AppendMenuW(encMenu, MF_STRING | (s.engine.encoding == vunikey::Encoding::VNIWindows ? MF_CHECKED : 0), IDM_ENC_VNI,   L"VNI Windows (VNI-Times)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(encMenu), T(L"Bảng mã", L"Character Set"));

    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (s.engine.toneStyle == vunikey::ToneStyle::New ? MF_CHECKED : 0), IDM_TOGGLE_NEW_TONE,   T(L"Đặt dấu kiểu mới (oà, uý)", L"Modern Tone Style (oà, uý)"));
    AppendMenuW(menu, MF_STRING | (s.engine.spellCheck                           ? MF_CHECKED : 0), IDM_TOGGLE_SPELLCHECK, T(L"Kiểm tra chính tả && Tự khôi phục", L"Smart Spellcheck && Auto-Restore"));
    AppendMenuW(menu, MF_STRING | (s.engine.macroEnabled                         ? MF_CHECKED : 0), IDM_TOGGLE_MACRO,      T(L"Cho phép gõ tắt (Macro)", L"Enable Macros (Shortcuts)"));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_CONVERT_CLIPBOARD, T(L"Chuyển mã Clipboard (Ctrl+Shift+F6)", L"Convert Clipboard (Ctrl+Shift+F6)"));
    AppendMenuW(menu, MF_STRING, IDM_OPEN_MACRO_MGR,    T(L"Quản lý Gõ tắt (Macro)...", L"Macro Manager..."));
    AppendMenuW(menu, MF_STRING, IDM_OPEN_SMART_SWITCH, T(L"Smart Switch && Sao lưu...", L"Smart Switch && Backup..."));
    AppendMenuW(menu, MF_STRING | (s.aiBridge.enabled ? MF_CHECKED : 0),
                IDM_OPEN_AI_BRIDGE, T(L"NAHA AI Brains (IPC)...", L"NAHA AI Brains (IPC)..."));
    AppendMenuW(menu, MF_STRING, IDM_OPEN_SETTINGS,     T(L"Cấu hình vUnikey...", L"vUnikey Settings..."));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);

    // Kiểm tra quyền Admin hiện tại để hiển thị tùy chọn dự phòng gõ trong app Admin (P5-02)
    bool isElevated = false;
    HANDLE hToken = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken) && hToken) {
        TOKEN_ELEVATION elev{};
        DWORD retLen = 0;
        if (GetTokenInformation(hToken, TokenElevation, &elev, sizeof(elev), &retLen)) {
            isElevated = (elev.TokenIsElevated != 0);
        }
        CloseHandle(hToken);
    }
    if (isElevated) {
        AppendMenuW(menu, MF_STRING | MF_GRAYED | MF_CHECKED, 0,
                    T(L"Đang chạy quyền Admin (UIPI OK)", L"Running as Administrator (UIPI OK)"));
    } else {
        AppendMenuW(menu, MF_STRING, IDM_RESTART_AS_ADMIN,
                    T(L"Khởi động lại quyền Admin (gõ app Admin)", L"Restart as Administrator (Admin apps)"));
    }

    AppendMenuW(menu, MF_STRING, IDM_TOGGLE_UI_LANG,    T(L"Switch UI to English", L"Chuyển giao diện Tiếng Việt"));
    AppendMenuW(menu, MF_STRING, IDM_CHECK_UPDATE,      T(L"Kiểm tra cập nhật...", L"Check for Updates..."));
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_EXIT,              T(L"Thoát vUnikey", L"Exit vUnikey"));

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace vunikey::ui
