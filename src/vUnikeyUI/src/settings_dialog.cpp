#include "settings_dialog.hpp"
#include "app_config.hpp"
#include "clipboard_converter.hpp"
#include "macro_dialog.hpp"
#include "smart_switch_dialog.hpp"
#include "version.hpp"

#include <commctrl.h>
#include <shellapi.h>

#include <string>

namespace vunikey::ui {

namespace {

constexpr int IDI_APPICON = 101;
constexpr int IDC_FOOTER_COPY  = 2998;
constexpr int IDC_FOOTER_BRAND = 2999;
constexpr const wchar_t* kWebsiteLabel = L"www.vUnikey.naha.com.vn";
constexpr const wchar_t* kWebsiteUrl   = L"https://www.vunikey.naha.com.vn";

int ScaleDpi(int px, UINT dpi) {
    return MulDiv(px, static_cast<int>(dpi), 96);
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

HFONT CreateUiFont(UINT dpi, bool bold = false, int pointSize = 9, bool underline = false) {
    return CreateFontW(
        -MulDiv(pointSize, static_cast<int>(dpi), 72), 0, 0, 0,
        bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, underline ? TRUE : FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

void CenterWindow(HWND hwnd) {
    RECT rc{};
    GetWindowRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    const int sx = GetSystemMetrics(SM_CXSCREEN);
    const int sy = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, nullptr, (sx - w) / 2, (sy - h) / 2, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

void SetControlFont(HWND ctrl, HFONT font) {
    SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

HICON LoadAppIcon(HINSTANCE hInst, bool small) {
    const int cx = GetSystemMetrics(small ? SM_CXSMICON : SM_CXICON);
    const int cy = GetSystemMetrics(small ? SM_CYSMICON : SM_CYICON);
    return static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
}

// ============================================================
// Hộp thoại Chuyển mã Clipboard (NFC / NFD / TCVN3 / VNI-Win)
// ============================================================
enum ConvertCtrlId : int {
    IDC_CONV_SRC       = 2101,
    IDC_CONV_DST       = 2102,
    IDC_CONV_CASE      = 2103,
    IDC_CONV_STRIP     = 2104,
    IDC_CONV_UPPERFONT = 2105,
    IDC_CONV_RUN       = 2106,
    IDC_CONV_CLOSE     = 2107,
};

struct ConvertDialogState {
    HWND cbSrc = nullptr;
    HWND cbDst = nullptr;
    HWND cbCase = nullptr;
    HWND chkStrip = nullptr;
    HWND chkUpperFont = nullptr;
    HFONT font = nullptr;
    HFONT copyFont = nullptr;
    HFONT footerFont = nullptr;
    HWND copyLbl = nullptr;
    HWND footerLbl = nullptr;
};

vunikey::Encoding ComboIdxToEncoding(int idx) {
    switch (idx) {
        case 1:  return vunikey::Encoding::UnicodeNFD;
        case 2:  return vunikey::Encoding::TCVN3;
        case 3:  return vunikey::Encoding::VNIWindows;
        default: return vunikey::Encoding::UnicodeNFC;
    }
}

void PopulateEncodingCombo(HWND cb, int defaultIdx) {
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Unicode dựng sẵn (NFC)"));
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Unicode tổ hợp (NFD)"));
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"TCVN3 (ABC / .VnTime)"));
    SendMessageW(cb, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"VNI Windows (VNI-Times)"));
    SendMessageW(cb, CB_SETCURSEL, static_cast<WPARAM>(defaultIdx), 0);
}

LRESULT CALLBACK ConvertWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<ConvertDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<ConvertDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            const UINT dpi = GetWindowDpiSafe(hwnd);
            auto S = [dpi](int v) { return ScaleDpi(v, dpi); };
            st->font = CreateUiFont(dpi, false, 9);
            st->copyFont = CreateUiFont(dpi, false, 8, false);
            st->footerFont = CreateUiFont(dpi, false, 8, true);

            auto addLabel = [&](const wchar_t* text, int x, int y, int w, int h) {
                HWND ctl = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
                                           S(x), S(y), S(w), S(h), hwnd, nullptr, cs->hInstance, nullptr);
                SetControlFont(ctl, st->font);
            };

            addLabel(L"Bảng mã nguồn:", 18, 20, 120, 22);
            st->cbSrc = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                        S(145), S(16), S(225), S(180), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_SRC)), cs->hInstance, nullptr);
            SetControlFont(st->cbSrc, st->font);
            PopulateEncodingCombo(st->cbSrc, 2);

            addLabel(L"Bảng mã đích:", 18, 54, 120, 22);
            st->cbDst = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                        S(145), S(50), S(225), S(180), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_DST)), cs->hInstance, nullptr);
            SetControlFont(st->cbDst, st->font);
            PopulateEncodingCombo(st->cbDst, 0);

            addLabel(L"Chuyển kiểu chữ:", 18, 88, 120, 22);
            st->cbCase = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                         S(145), S(84), S(225), S(160), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_CASE)), cs->hInstance, nullptr);
            SetControlFont(st->cbCase, st->font);
            SendMessageW(st->cbCase, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Giữ nguyên"));
            SendMessageW(st->cbCase, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"CHỮ IN HOA"));
            SendMessageW(st->cbCase, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"chữ in thường"));
            SendMessageW(st->cbCase, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Viết Hoa Đầu Mỗi Từ"));
            SendMessageW(st->cbCase, CB_SETCURSEL, 0, 0);

            st->chkStrip = CreateWindowExW(0, L"BUTTON", L"Loại bỏ toàn bộ dấu tiếng Việt",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                           S(18), S(122), S(350), S(22), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_STRIP)), cs->hInstance, nullptr);
            SetControlFont(st->chkStrip, st->font);

            st->chkUpperFont = CreateWindowExW(0, L"BUTTON", L"Nguồn TCVN3 là font chữ HOA (.VnTimeH)",
                                               WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                               S(18), S(148), S(350), S(22), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_UPPERFONT)), cs->hInstance, nullptr);
            SetControlFont(st->chkUpperFont, st->font);

            HWND hint = CreateWindowExW(0, L"STATIC",
                L"Hướng dẫn: 1) Bôi đen văn bản && bấm Ctrl+C\n"
                L"2) Chọn Nguồn / Đích rồi bấm Chuyển mã Clipboard\n"
                L"3) Quay lại văn bản && bấm Ctrl+V (hoặc dùng nhanh Ctrl+Shift+F6).",
                WS_CHILD | WS_VISIBLE | SS_LEFT,
                S(18), S(180), S(352), S(64), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(hint, st->font);

            HWND btnRun = CreateWindowExW(0, L"BUTTON", L"Chuyển mã Clipboard",
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                          S(130), S(252), S(148), S(30), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_RUN)), cs->hInstance, nullptr);
            SetControlFont(btnRun, st->font);

            HWND btnClose = CreateWindowExW(0, L"BUTTON", L"Đóng",
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                            S(288), S(252), S(82), S(30), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CONV_CLOSE)), cs->hInstance, nullptr);
            SetControlFont(btnClose, st->font);

            // Chỉ gạch chân phần www.vUnikey.naha.com.vn; ký tự © đứng riêng không gạch chân
            st->copyLbl = CreateWindowExW(0, L"STATIC", L"\u00A9",
                                          WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                          S(214), S(290), S(16), S(18),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FOOTER_COPY)), cs->hInstance, nullptr);
            SetControlFont(st->copyLbl, st->copyFont);

            st->footerLbl = CreateWindowExW(0, L"STATIC", kWebsiteLabel,
                                            WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_NOTIFY,
                                            S(232), S(290), S(138), S(18),
                                            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FOOTER_BRAND)), cs->hInstance, nullptr);
            SetControlFont(st->footerLbl, st->footerFont);
            return 0;
        }
        case WM_SETCURSOR: {
            if (st && reinterpret_cast<HWND>(wParam) == st->footerLbl) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_CTLCOLORSTATIC: {
            if (st) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                HWND ctrl = reinterpret_cast<HWND>(lParam);
                if (ctrl == st->footerLbl) {
                    SetTextColor(hdc, RGB(37, 99, 235));
                    SetBkMode(hdc, TRANSPARENT);
                    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
                }
                if (ctrl == st->copyLbl) {
                    SetTextColor(hdc, RGB(100, 116, 139));
                    SetBkMode(hdc, TRANSPARENT);
                    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
                }
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            if (id == IDC_FOOTER_BRAND && HIWORD(wParam) == STN_CLICKED) {
                ShellExecuteW(hwnd, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_CONV_RUN && st) {
                const auto src = ComboIdxToEncoding(static_cast<int>(SendMessageW(st->cbSrc, CB_GETCURSEL, 0, 0)));
                const auto dst = ComboIdxToEncoding(static_cast<int>(SendMessageW(st->cbDst, CB_GETCURSEL, 0, 0)));
                vunikey::ConvertOptions opts{};
                opts.stripDiacritics = (SendMessageW(st->chkStrip, BM_GETCHECK, 0, 0) == BST_CHECKED);
                opts.tcvn3SourceIsUpperFont = (SendMessageW(st->chkUpperFont, BM_GETCHECK, 0, 0) == BST_CHECKED);
                const int cIdx = static_cast<int>(SendMessageW(st->cbCase, CB_GETCURSEL, 0, 0));
                if (cIdx == 1)      opts.caseTransform = vunikey::CaseTransform::Upper;
                else if (cIdx == 2) opts.caseTransform = vunikey::CaseTransform::Lower;
                else if (cIdx == 3) opts.caseTransform = vunikey::CaseTransform::Title;

                const auto rep = ConvertClipboardText(hwnd, src, dst, opts);
                MessageBoxW(hwnd, rep.message.c_str(), L"vUnikey — Chuyển mã Clipboard",
                            rep.success ? (rep.tcvn3RequiresUpperFont ? MB_ICONWARNING : MB_ICONINFORMATION) : MB_ICONERROR);
            } else if (id == IDC_CONV_CLOSE || id == IDCANCEL) {
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            if (st) {
                if (st->font) DeleteObject(st->font);
                if (st->copyFont) DeleteObject(st->copyFont);
                if (st->footerFont) DeleteObject(st->footerFont);
                delete st;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

// ============================================================
// Hộp thoại Cấu hình chính vUnikey (Win32 thuần)
// ============================================================
enum SettingsCtrlId : int {
    IDC_SET_ENC        = 2001,
    IDC_SET_METHOD     = 2002,
    IDC_SET_HOTKEY     = 2003,
    IDC_SET_UILANG     = 2004,
    IDC_CHK_FREE_TONE  = 2010,
    IDC_CHK_NEW_TONE   = 2011,
    IDC_CHK_SPELLCHECK = 2012,
    IDC_CHK_AUTOREST   = 2013,
    IDC_CHK_MACRO      = 2014,
    IDC_CHK_EXT_W      = 2015,
    IDC_CHK_SMARTSW    = 2016,
    IDC_CHK_SHIFT_RAW  = 2017,
    IDC_CHK_BROWSERFIX = 2018,
    IDC_CHK_PWD_PROT   = 2019,
    IDC_CHK_AUTOSTART  = 2020,
    IDC_CHK_GAME_BYP   = 2021,
    IDC_CHK_LEGACY_GFX = 2022,
    IDC_BTN_OPEN_MACRO = 2030,
    IDC_BTN_RELOAD_MAC = 2031,
    IDC_BTN_OPEN_CONV  = 2032,
    IDC_BTN_DEFAULT    = 2039,
    IDC_BTN_SAVE       = 2040,
    IDC_BTN_CANCEL     = 2041,
};

struct SettingsDialogState {
    vunikey::hook::AppSettings settings{};
    SettingsSavedCallback onSaved;
    ReloadMacroCallback onReloadMacro;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT copyFont = nullptr;
    HFONT footerFont = nullptr;
    HWND copyLbl = nullptr;
    HWND footerLbl = nullptr;
    HWND cbEnc = nullptr;
    HWND cbMethod = nullptr;
    HWND cbHotkey = nullptr;
    HWND cbUiLang = nullptr;
    HWND chkFreeTone = nullptr;
    HWND chkNewTone = nullptr;
    HWND chkSpellCheck = nullptr;
    HWND chkAutoRestore = nullptr;
    HWND chkMacro = nullptr;
    HWND chkExtW = nullptr;
    HWND chkSmartSwitch = nullptr;
    HWND chkShiftRaw = nullptr;
    HWND chkBrowserFix = nullptr;
    HWND chkPwdProt = nullptr;
    HWND chkGameBypass = nullptr;
    HWND chkLegacyGfx = nullptr;
    HWND chkAutoStart = nullptr;
};

void SetChecked(HWND h, bool val) {
    SendMessageW(h, BM_SETCHECK, val ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool IsChecked(HWND h) {
    return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void SyncControlsFromSettings(SettingsDialogState* st) {
    SendMessageW(st->cbEnc, CB_SETCURSEL, static_cast<WPARAM>(st->settings.engine.encoding), 0);
    SendMessageW(st->cbMethod, CB_SETCURSEL, static_cast<WPARAM>(st->settings.engine.inputMethod), 0);
    SendMessageW(st->cbHotkey, CB_SETCURSEL, static_cast<WPARAM>(st->settings.switchHotkey), 0);
    SendMessageW(st->cbUiLang, CB_SETCURSEL, static_cast<WPARAM>(st->settings.uiLanguage), 0);
    SetChecked(st->chkFreeTone, st->settings.engine.freeTonePlacement);
    SetChecked(st->chkNewTone, st->settings.engine.toneStyle == vunikey::ToneStyle::New);
    SetChecked(st->chkSpellCheck, st->settings.engine.spellCheck);
    SetChecked(st->chkAutoRestore, st->settings.engine.autoRestore);
    SetChecked(st->chkMacro, st->settings.engine.macroEnabled);
    SetChecked(st->chkExtW, st->settings.engine.extendedTelexW);
    SetChecked(st->chkSmartSwitch, st->settings.smartSwitchPerApp);
    SetChecked(st->chkShiftRaw, st->settings.restoreRawOnShift);
    SetChecked(st->chkBrowserFix, st->settings.chromeAddressBarFix);
    SetChecked(st->chkPwdProt, st->settings.protectPasswordFields);
    SetChecked(st->chkGameBypass, st->settings.autoBypassFullscreenGames);
    SetChecked(st->chkLegacyGfx, st->settings.legacyGraphicsCompat);
    SetChecked(st->chkAutoStart, st->settings.autoStart);
}

void ReadControlsIntoSettings(SettingsDialogState* st) {
    st->settings.engine.encoding = ComboIdxToEncoding(static_cast<int>(SendMessageW(st->cbEnc, CB_GETCURSEL, 0, 0)));
    const int im = static_cast<int>(SendMessageW(st->cbMethod, CB_GETCURSEL, 0, 0));
    st->settings.engine.inputMethod = (im == 1) ? vunikey::InputMethod::VNI
                                    : (im == 2) ? vunikey::InputMethod::VIQR
                                                : vunikey::InputMethod::Telex;
    st->settings.switchHotkey = (SendMessageW(st->cbHotkey, CB_GETCURSEL, 0, 0) == 1)
                                ? vunikey::hook::SwitchHotkey::AltZ
                                : vunikey::hook::SwitchHotkey::CtrlShift;
    st->settings.uiLanguage = (SendMessageW(st->cbUiLang, CB_GETCURSEL, 0, 0) == 1)
                              ? vunikey::hook::UiLanguage::English
                              : vunikey::hook::UiLanguage::Vietnamese;
    st->settings.engine.freeTonePlacement = IsChecked(st->chkFreeTone);
    st->settings.engine.toneStyle = IsChecked(st->chkNewTone) ? vunikey::ToneStyle::New : vunikey::ToneStyle::Old;
    st->settings.engine.spellCheck = IsChecked(st->chkSpellCheck);
    st->settings.engine.autoRestore = IsChecked(st->chkAutoRestore);
    st->settings.engine.macroEnabled = IsChecked(st->chkMacro);
    st->settings.engine.extendedTelexW = IsChecked(st->chkExtW);
    st->settings.smartSwitchPerApp = IsChecked(st->chkSmartSwitch);
    st->settings.restoreRawOnShift = IsChecked(st->chkShiftRaw);
    st->settings.chromeAddressBarFix = IsChecked(st->chkBrowserFix);
    st->settings.protectPasswordFields = IsChecked(st->chkPwdProt);
    st->settings.autoBypassFullscreenGames = IsChecked(st->chkGameBypass);
    st->settings.legacyGraphicsCompat = IsChecked(st->chkLegacyGfx);
    st->settings.autoStart = IsChecked(st->chkAutoStart);
}

void ApplyDefaultsToControls(SettingsDialogState* st) {
    SendMessageW(st->cbEnc, CB_SETCURSEL, 0, 0);    // Unicode dựng sẵn (NFC)
    SendMessageW(st->cbMethod, CB_SETCURSEL, 0, 0); // Telex
    SendMessageW(st->cbHotkey, CB_SETCURSEL, 0, 0); // Ctrl+Shift
    SendMessageW(st->cbUiLang, CB_SETCURSEL, 0, 0); // Tiếng Việt
    SetChecked(st->chkFreeTone, true);
    SetChecked(st->chkNewTone, true);
    SetChecked(st->chkSpellCheck, true);
    SetChecked(st->chkAutoRestore, true);
    SetChecked(st->chkMacro, true);
    SetChecked(st->chkExtW, true);
    SetChecked(st->chkSmartSwitch, false);
    SetChecked(st->chkShiftRaw, false);
    SetChecked(st->chkBrowserFix, true);
    SetChecked(st->chkPwdProt, true);
    SetChecked(st->chkGameBypass, true);
    SetChecked(st->chkLegacyGfx, false);
    SetChecked(st->chkAutoStart, false);
}

LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<SettingsDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<SettingsDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            const UINT dpi = GetWindowDpiSafe(hwnd);
            auto S = [dpi](int v) { return ScaleDpi(v, dpi); };
            const bool en = (st->settings.uiLanguage == vunikey::hook::UiLanguage::English);
            auto T = [en](const wchar_t* viStr, const wchar_t* enStr) { return en ? enStr : viStr; };

            st->font = CreateUiFont(dpi, false, 9);
            st->boldFont = CreateUiFont(dpi, true, 9);
            st->copyFont = CreateUiFont(dpi, false, 8, false);
            st->footerFont = CreateUiFont(dpi, false, 8, true);

            auto addLabel = [&](const wchar_t* text, int x, int y, int w, int h, bool bold = false) {
                HWND c = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE,
                                         S(x), S(y), S(w), S(h), hwnd, nullptr, cs->hInstance, nullptr);
                SetControlFont(c, bold ? st->boldFont : st->font);
                return c;
            };
            auto addCheck = [&](const wchar_t* text, int x, int y, int w, int id, bool checked) {
                HWND c = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                                         S(x), S(y), S(w), S(22), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), cs->hInstance, nullptr);
                SetControlFont(c, st->font);
                SetChecked(c, checked);
                return c;
            };

            addLabel(T(L"vUnikey — Bộ gõ tiếng Việt cho người Việt",
                       L"vUnikey — Modern Vietnamese Input Method"), 18, 12, 424, 22, true);

            // Cột chọn cơ bản
            addLabel(T(L"Bảng mã:", L"Charset:"), 18, 46, 100, 22);
            st->cbEnc = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                        S(120), S(42), S(322), S(160), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SET_ENC)), cs->hInstance, nullptr);
            SetControlFont(st->cbEnc, st->font);
            PopulateEncodingCombo(st->cbEnc, static_cast<int>(st->settings.engine.encoding));

            addLabel(T(L"Kiểu gõ:", L"Method:"), 18, 80, 100, 22);
            st->cbMethod = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                           S(120), S(76), S(128), S(140), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SET_METHOD)), cs->hInstance, nullptr);
            SetControlFont(st->cbMethod, st->font);
            SendMessageW(st->cbMethod, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Telex"));
            SendMessageW(st->cbMethod, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"VNI"));
            SendMessageW(st->cbMethod, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"VIQR"));
            SendMessageW(st->cbMethod, CB_SETCURSEL, static_cast<WPARAM>(st->settings.engine.inputMethod), 0);

            addLabel(T(L"Phím chuyển:", L"Switch key:"), 260, 80, 86, 22);
            st->cbHotkey = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                           S(348), S(76), S(94), S(120), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SET_HOTKEY)), cs->hInstance, nullptr);
            SetControlFont(st->cbHotkey, st->font);
            SendMessageW(st->cbHotkey, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Ctrl+Shift"));
            SendMessageW(st->cbHotkey, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Alt+Z"));
            SendMessageW(st->cbHotkey, CB_SETCURSEL, static_cast<WPARAM>(st->settings.switchHotkey), 0);

            // Nhóm tùy chọn 2 cột gọn gàng (6 hàng x 2 cột)
            HWND grp = CreateWindowExW(0, L"BUTTON",
                                       T(L"Tùy chọn gõ && tương thích Windows", L"Typing && Windows Compatibility"),
                                       WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                       S(16), S(112), S(426), S(186), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(grp, st->boldFont);

            st->chkFreeTone    = addCheck(T(L"Bỏ dấu tự do",                   L"Free tone placement"),          28, 136, 198, IDC_CHK_FREE_TONE,  st->settings.engine.freeTonePlacement);
            st->chkNewTone     = addCheck(T(L"Đặt dấu kiểu mới (oà, uý)",      L"Modern tone style (oà, uý)"),   28, 160, 198, IDC_CHK_NEW_TONE,   st->settings.engine.toneStyle == vunikey::ToneStyle::New);
            st->chkSpellCheck  = addCheck(T(L"Kiểm tra chính tả thông minh",   L"Smart Vietnamese spellcheck"),  28, 184, 198, IDC_CHK_SPELLCHECK, st->settings.engine.spellCheck);
            st->chkAutoRestore = addCheck(T(L"Tự khôi phục từ sai quy tắc",    L"Auto-restore English words"),   28, 208, 198, IDC_CHK_AUTOREST,   st->settings.engine.autoRestore);
            st->chkMacro       = addCheck(T(L"Cho phép gõ tắt (Macro)",        L"Enable text macros"),           28, 232, 198, IDC_CHK_MACRO,      st->settings.engine.macroEnabled);
            st->chkLegacyGfx   = addCheck(T(L"App đồ họa/CAD (.VnTime/VNI)",   L"Legacy Graphics/CAD (.VnTime)"),28, 256, 198, IDC_CHK_LEGACY_GFX, st->settings.legacyGraphicsCompat);

            st->chkExtW        = addCheck(T(L"Telex mở rộng (w -> ư)",         L"Extended Telex (w -> ư)"),      234, 136, 202, IDC_CHK_EXT_W,      st->settings.engine.extendedTelexW);
            st->chkSmartSwitch = addCheck(T(L"Nhớ V/E theo từng ứng dụng",     L"Smart Switch per application"), 234, 160, 202, IDC_CHK_SMARTSW,    st->settings.smartSwitchPerApp);
            st->chkShiftRaw    = addCheck(T(L"Thả riêng Shift để hoàn nguyên", L"Tap Shift to restore raw"),     234, 184, 202, IDC_CHK_SHIFT_RAW,  st->settings.restoreRawOnShift);
            st->chkBrowserFix  = addCheck(T(L"Sửa gợi ý URL (Chrome/Edge)",    L"Browser Omnibox URL fix"),      234, 208, 202, IDC_CHK_BROWSERFIX, st->settings.chromeAddressBarFix);
            st->chkPwdProt     = addCheck(T(L"Bảo vệ ô mật khẩu (UIA/TSF)",    L"Password field guard (UIA)"),   234, 232, 202, IDC_CHK_PWD_PROT,   st->settings.protectPasswordFields);
            st->chkGameBypass  = addCheck(T(L"Tự nhả phím Game toàn màn hình", L"Bypass Fullscreen D3D Games"),  234, 256, 202, IDC_CHK_GAME_BYP,   st->settings.autoBypassFullscreenGames);

            st->chkAutoStart   = addCheck(T(L"Khởi động cùng Windows",         L"Start with Windows"),           28, 308, 210, IDC_CHK_AUTOSTART,  st->settings.autoStart);

            addLabel(T(L"Ngôn ngữ:", L"UI Lang:"), 260, 311, 66, 20);
            st->cbUiLang = CreateWindowExW(0, L"COMBOBOX", nullptr, WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                           S(330), S(306), S(112), S(100), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SET_UILANG)), cs->hInstance, nullptr);
            SetControlFont(st->cbUiLang, st->font);
            SendMessageW(st->cbUiLang, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Tiếng Việt"));
            SendMessageW(st->cbUiLang, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"English"));
            SendMessageW(st->cbUiLang, CB_SETCURSEL, static_cast<WPARAM>(st->settings.uiLanguage), 0);

            // Công cụ nhanh
            HWND bMacOpen = CreateWindowExW(0, L"BUTTON", T(L"Quản lý Gõ tắt...", L"Macro Manager..."),
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                            S(16), S(342), S(134), S(28), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_OPEN_MACRO)), cs->hInstance, nullptr);
            HWND bMacRel  = CreateWindowExW(0, L"BUTTON", T(L"Smart Switch...", L"Smart Switch..."),
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                            S(156), S(342), S(126), S(28), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_RELOAD_MAC)), cs->hInstance, nullptr);
            HWND bConv    = CreateWindowExW(0, L"BUTTON", T(L"Chuyển mã Clipboard...", L"Clipboard Converter..."),
                                            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                            S(288), S(342), S(154), S(28), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_OPEN_CONV)), cs->hInstance, nullptr);
            SetControlFont(bMacOpen, st->font);
            SetControlFont(bMacRel, st->font);
            SetControlFont(bConv, st->font);

            // Nút Mặc định / Lưu & Đóng / Hủy
            HWND bDefault = CreateWindowExW(0, L"BUTTON", T(L"Mặc định", L"Defaults"), WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                            S(16), S(386), S(96), S(30), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_DEFAULT)), cs->hInstance, nullptr);
            HWND bSave = CreateWindowExW(0, L"BUTTON", T(L"Lưu && Đóng", L"Save && Close"), WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                         S(230), S(386), S(116), S(30), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_SAVE)), cs->hInstance, nullptr);
            HWND bCancel = CreateWindowExW(0, L"BUTTON", T(L"Hủy", L"Cancel"), WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                           S(354), S(386), S(88), S(30), hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BTN_CANCEL)), cs->hInstance, nullptr);
            SetControlFont(bDefault, st->font);
            SetControlFont(bSave, st->font);
            SetControlFont(bCancel, st->font);

            // Chỉ gạch chân phần www.vUnikey.naha.com.vn; ký tự © đứng riêng không gạch chân
            st->copyLbl = CreateWindowExW(0, L"STATIC", L"\u00A9",
                                          WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                          S(286), S(424), S(16), S(18),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FOOTER_COPY)), cs->hInstance, nullptr);
            SetControlFont(st->copyLbl, st->copyFont);

            st->footerLbl = CreateWindowExW(0, L"STATIC", kWebsiteLabel,
                                            WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_NOTIFY,
                                            S(304), S(424), S(138), S(18),
                                            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_FOOTER_BRAND)), cs->hInstance, nullptr);
            SetControlFont(st->footerLbl, st->footerFont);
            return 0;
        }
        case WM_SETCURSOR: {
            if (st && reinterpret_cast<HWND>(wParam) == st->footerLbl) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_CTLCOLORSTATIC: {
            if (st) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                HWND ctrl = reinterpret_cast<HWND>(lParam);
                if (ctrl == st->footerLbl) {
                    SetTextColor(hdc, RGB(37, 99, 235));
                    SetBkMode(hdc, TRANSPARENT);
                    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
                }
                if (ctrl == st->copyLbl) {
                    SetTextColor(hdc, RGB(100, 116, 139));
                    SetBkMode(hdc, TRANSPARENT);
                    return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_BTNFACE));
                }
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            if (!st) return 0;
            if (id == IDC_FOOTER_BRAND && HIWORD(wParam) == STN_CLICKED) {
                ShellExecuteW(hwnd, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_BTN_OPEN_MACRO) {
                ShowMacroManagerDialog(hwnd, st->settings.macroFilePath, st->onReloadMacro);
            } else if (id == IDC_BTN_RELOAD_MAC) {
                ReadControlsIntoSettings(st);
                auto onSavedCopy = st->onSaved;
                ShowSmartSwitchDialog(
                    hwnd,
                    st->settings,
                    [hwnd, onSavedCopy](const vunikey::hook::AppSettings& updated) {
                        if (IsWindow(hwnd)) {
                            auto* cur = reinterpret_cast<SettingsDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
                            if (cur) {
                                cur->settings = updated;
                                SyncControlsFromSettings(cur);
                            }
                        }
                        if (onSavedCopy) {
                            onSavedCopy(updated);
                        }
                    });
            } else if (id == IDC_BTN_OPEN_CONV) {
                ShowClipboardConverterDialog(hwnd);
            } else if (id == IDC_BTN_DEFAULT) {
                ApplyDefaultsToControls(st);
                MessageBoxW(hwnd,
                            L"Đã đặt lại các tùy chọn về cấu hình mặc định (Unicode NFC, Telex, Ctrl+Shift).\nBấm \"Lưu & Đóng\" để áp dụng.",
                            L"vUnikey — Mặc định", MB_ICONINFORMATION);
            } else if (id == IDC_BTN_SAVE) {
                ReadControlsIntoSettings(st);
                if (st->onSaved) {
                    st->onSaved(st->settings);
                }
                DestroyWindow(hwnd);
            } else if (id == IDC_BTN_CANCEL || id == IDCANCEL) {
                DestroyWindow(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            if (st) {
                if (st->font) DeleteObject(st->font);
                if (st->boldFont) DeleteObject(st->boldFont);
                if (st->copyFont) DeleteObject(st->copyFont);
                if (st->footerFont) DeleteObject(st->footerFont);
                delete st;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

HWND g_settingsHwnd = nullptr;
HWND g_convertHwnd = nullptr;

} // namespace

void ShowClipboardConverterDialog(HWND ownerHwnd) {
    if (g_convertHwnd && IsWindow(g_convertHwnd)) {
        SetForegroundWindow(g_convertHwnd);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ConvertWndProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadAppIcon(hInst, false);
        wc.hIconSm = LoadAppIcon(hInst, true);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"vUnikeyConvertDialog";
        RegisterClassExW(&wc);
        registered = true;
    }

    const UINT dpi = GetWindowDpiSafe(ownerHwnd);
    auto* state = new ConvertDialogState{};
    RECT rc{ 0, 0, ScaleDpi(392, dpi), ScaleDpi(318, dpi) };
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);

    g_convertHwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"vUnikeyConvertDialog",
        kConvertTitle,
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        ownerHwnd, nullptr, hInst, state);

    if (g_convertHwnd) {
        CenterWindow(g_convertHwnd);
        ShowWindow(g_convertHwnd, SW_SHOW);
        UpdateWindow(g_convertHwnd);
    } else {
        delete state;
    }
}

void ShowSettingsDialog(
    HWND ownerHwnd,
    const vunikey::hook::AppSettings& currentSettings,
    SettingsSavedCallback onSaved,
    ReloadMacroCallback onReloadMacro) {

    if (g_settingsHwnd && IsWindow(g_settingsHwnd)) {
        SetForegroundWindow(g_settingsHwnd);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = SettingsWndProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadAppIcon(hInst, false);
        wc.hIconSm = LoadAppIcon(hInst, true);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"vUnikeySettingsDialog";
        RegisterClassExW(&wc);
        registered = true;
    }

    const UINT dpi = GetWindowDpiSafe(ownerHwnd);
    auto* state = new SettingsDialogState{};
    state->settings = currentSettings;
    state->onSaved = std::move(onSaved);
    state->onReloadMacro = std::move(onReloadMacro);

    RECT rc{ 0, 0, ScaleDpi(460, dpi), ScaleDpi(452, dpi) };
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);

    const wchar_t* title = (currentSettings.uiLanguage == vunikey::hook::UiLanguage::English)
                               ? kSettingsTitleEn
                               : kSettingsTitle;
    g_settingsHwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"vUnikeySettingsDialog",
        title,
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        ownerHwnd, nullptr, hInst, state);

    if (g_settingsHwnd) {
        CenterWindow(g_settingsHwnd);
        ShowWindow(g_settingsHwnd, SW_SHOW);
        UpdateWindow(g_settingsHwnd);
    } else {
        delete state;
    }
}

} // namespace vunikey::ui
