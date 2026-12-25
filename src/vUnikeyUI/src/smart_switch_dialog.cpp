#include "smart_switch_dialog.hpp"
#include "app_config.hpp"
#include "version.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace vunikey::ui {

namespace {

constexpr int IDI_APPICON = 101;
constexpr const wchar_t* kWebsiteLabel = L"www.vUnikey.naha.com.vn";
constexpr const wchar_t* kWebsiteUrl   = L"https://www.vunikey.naha.com.vn";

enum SmartCtrlId : int {
    IDC_SS_LIST       = 3201,
    IDC_SS_EXE        = 3202,
    IDC_SS_MODE       = 3203,
    IDC_SS_ADD        = 3204,
    IDC_SS_DEL        = 3205,
    IDC_SS_PRESET     = 3206,
    IDC_SS_BACKUP     = 3207,
    IDC_SS_RESTORE    = 3208,
    IDC_SS_SAVE       = 3209,
    IDC_SS_CANCEL     = 3210,
    IDC_SS_COPY_LBL   = 3298,
    IDC_SS_FOOTER_LBL = 3299,
};

struct SmartDialogState {
    vunikey::hook::AppSettings settings{};
    std::function<void(const vunikey::hook::AppSettings&)> onApply;
    HWND listView = nullptr;
    HWND editExe = nullptr;
    HWND cbMode = nullptr;
    HWND copyLbl = nullptr;
    HWND footerLbl = nullptr;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT copyFont = nullptr;
    HFONT footerFont = nullptr;
};

HWND g_smartHwnd = nullptr;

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

void SetControlFont(HWND ctrl, HFONT font) {
    SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

void CenterWindow(HWND hwnd) {
    RECT rc{};
    GetWindowRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    SetWindowPos(hwnd, nullptr,
                 (GetSystemMetrics(SM_CXSCREEN) - w) / 2,
                 (GetSystemMetrics(SM_CYSCREEN) - h) / 2,
                 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

std::wstring GetEditText(HWND edit) {
    const int len = GetWindowTextLengthW(edit);
    if (len <= 0) return {};
    std::wstring s(static_cast<std::size_t>(len), L'\0');
    GetWindowTextW(edit, s.data(), len + 1);
    return s;
}

std::string NormalizeExeName(std::string raw) {
    auto isWs = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!raw.empty() && isWs(static_cast<unsigned char>(raw.front()))) raw.erase(raw.begin());
    while (!raw.empty() && isWs(static_cast<unsigned char>(raw.back())))  raw.pop_back();
    const std::size_t slash = raw.find_last_of("\\/");
    if (slash != std::string::npos) {
        raw = raw.substr(slash + 1);
    }
    for (char& c : raw) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    if (!raw.empty() && raw.find('.') == std::string::npos) {
        raw += ".exe";
    }
    return raw;
}

void RefreshSmartList(SmartDialogState* st) {
    if (!st || !st->listView) return;
    SendMessageW(st->listView, LVM_DELETEALLITEMS, 0, 0);

    struct Row {
        std::string exe;
        int mode; // 0 = E, 1 = V, 2 = Exclude
    };
    std::vector<Row> rows;
    for (const auto& exe : st->settings.excludedApps) {
        rows.push_back({ exe, 2 });
    }
    for (const auto& [exe, isVi] : st->settings.perAppMode) {
        if (st->settings.excludedApps.count(exe) == 0) {
            rows.push_back({ exe, isVi ? 1 : 0 });
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return a.exe < b.exe;
    });

    int idx = 0;
    for (const auto& r : rows) {
        std::wstring exeW = Utf8ToWide(r.exe);
        std::wstring modeW = (r.mode == 2) ? L"Loại trừ hoàn toàn (Bỏ qua)"
                           : (r.mode == 1) ? L"Tiếng Việt (V)"
                                           : L"Tiếng Anh (E)";
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = idx;
        item.iSubItem = 0;
        item.pszText = exeW.data();
        ListView_InsertItem(st->listView, &item);
        ListView_SetItemText(st->listView, idx, 1, modeW.data());
        ++idx;
    }
}

bool PickIniFile(HWND owner, bool saveMode, std::wstring& outPath) {
    wchar_t buf[MAX_PATH * 2]{};
    if (saveMode) {
        wcsncpy(buf, L"vUnikey_backup.ini", std::size(buf) - 1);
    }
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"vUnikey Config (*.ini)\0*.ini\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = static_cast<DWORD>(std::size(buf));
    ofn.lpstrDefExt = L"ini";
    ofn.Flags = saveMode
        ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST)
        : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);

    const BOOL ok = saveMode ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (ok) {
        outPath = buf;
        return true;
    }
    return false;
}

LRESULT CALLBACK SmartWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<SmartDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<SmartDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            const UINT dpi = GetWindowDpiSafe(hwnd);
            auto S = [dpi](int v) { return ScaleDpi(v, dpi); };
            st->font = CreateUiFont(dpi, false, 9);
            st->boldFont = CreateUiFont(dpi, true, 10);
            st->copyFont = CreateUiFont(dpi, false, 8, false);
            st->footerFont = CreateUiFont(dpi, false, 8, true);

            HWND hdr = CreateWindowExW(
                0, L"STATIC", L"Smart Switch (Nhớ V/E theo ứng dụng) && Danh sách loại trừ",
                WS_CHILD | WS_VISIBLE,
                S(16), S(12), S(488), S(22), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(hdr, st->boldFont);

            st->listView = CreateWindowExW(
                WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                S(16), S(40), S(488), S(180),
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_LIST)), cs->hInstance, nullptr);
            SetControlFont(st->listView, st->font);
            ListView_SetExtendedListViewStyle(st->listView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH;
            wchar_t c1[] = L"Tên tiến trình (.exe)";
            col.cx = S(210);
            col.pszText = c1;
            ListView_InsertColumn(st->listView, 0, &col);

            wchar_t c2[] = L"Hành vi tự động";
            col.cx = S(254);
            col.pszText = c2;
            ListView_InsertColumn(st->listView, 1, &col);

            // Hàng nhập ứng dụng
            HWND lExe = CreateWindowExW(0, L"STATIC", L"Tiến trình:", WS_CHILD | WS_VISIBLE,
                                        S(16), S(232), S(68), S(20), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(lExe, st->font);
            st->editExe = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                          S(86), S(228), S(162), S(24),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_EXE)), cs->hInstance, nullptr);
            SetControlFont(st->editExe, st->font);

            st->cbMode = CreateWindowExW(0, L"COMBOBOX", nullptr,
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                         S(256), S(228), S(248), S(120),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_MODE)), cs->hInstance, nullptr);
            SetControlFont(st->cbMode, st->font);
            SendMessageW(st->cbMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Tự chuyển Tiếng Anh (E)"));
            SendMessageW(st->cbMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Tự chuyển Tiếng Việt (V)"));
            SendMessageW(st->cbMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Loại trừ hoàn toàn (Game/Tool)"));
            SendMessageW(st->cbMode, CB_SETCURSEL, 0, 0);

            HWND bAdd = CreateWindowExW(0, L"BUTTON", L"Thêm / Cập nhật", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(16), S(262), S(124), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_ADD)), cs->hInstance, nullptr);
            HWND bDel = CreateWindowExW(0, L"BUTTON", L"Xóa mục chọn", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(146), S(262), S(112), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_DEL)), cs->hInstance, nullptr);
            HWND bPre = CreateWindowExW(0, L"BUTTON", L"Thêm mẫu Dev/Office phổ biến", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(264), S(262), S(240), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_PRESET)), cs->hInstance, nullptr);
            SetControlFont(bAdd, st->font);
            SetControlFont(bDel, st->font);
            SetControlFont(bPre, st->font);

            // Nhóm Sao lưu / Khôi phục cấu hình (P4-07)
            HWND grp = CreateWindowExW(0, L"BUTTON", L"Sao lưu && Khôi phục cấu hình (1 file .ini — không lưu phím gõ)",
                                       WS_CHILD | WS_VISIBLE | BS_GROUPBOX,
                                       S(16), S(300), S(488), S(62), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(grp, st->boldFont);

            HWND bBak = CreateWindowExW(0, L"BUTTON", L"Xuất cấu hình (.ini)...", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(28), S(324), S(224), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_BACKUP)), cs->hInstance, nullptr);
            HWND bRes = CreateWindowExW(0, L"BUTTON", L"Nhập cấu hình (.ini)...", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(266), S(324), S(226), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_RESTORE)), cs->hInstance, nullptr);
            SetControlFont(bBak, st->font);
            SetControlFont(bRes, st->font);

            HWND bSave = CreateWindowExW(0, L"BUTTON", L"Lưu && Áp dụng",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                         S(284), S(374), S(124), S(30),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_SAVE)), cs->hInstance, nullptr);
            HWND bCancel = CreateWindowExW(0, L"BUTTON", L"Đóng", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                           S(416), S(374), S(88), S(30),
                                           hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_CANCEL)), cs->hInstance, nullptr);
            SetControlFont(bSave, st->font);
            SetControlFont(bCancel, st->font);

            st->copyLbl = CreateWindowExW(0, L"STATIC", L"\u00A9",
                                          WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                          S(348), S(410), S(16), S(18),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_COPY_LBL)), cs->hInstance, nullptr);
            SetControlFont(st->copyLbl, st->copyFont);
            st->footerLbl = CreateWindowExW(0, L"STATIC", kWebsiteLabel,
                                            WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_NOTIFY,
                                            S(366), S(410), S(138), S(18),
                                            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_SS_FOOTER_LBL)), cs->hInstance, nullptr);
            SetControlFont(st->footerLbl, st->footerFont);

            RefreshSmartList(st);
            return 0;
        }
        case WM_NOTIFY: {
            if (!st) return 0;
            auto* nm = reinterpret_cast<NMHDR*>(lParam);
            if (nm && nm->idFrom == IDC_SS_LIST && nm->code == LVN_ITEMCHANGED) {
                auto* lvn = reinterpret_cast<NMLISTVIEW*>(lParam);
                if ((lvn->uNewState & LVIS_SELECTED) != 0 && lvn->iItem >= 0) {
                    wchar_t ebuf[256]{};
                    ListView_GetItemText(st->listView, lvn->iItem, 0, ebuf, static_cast<int>(std::size(ebuf)));
                    SetWindowTextW(st->editExe, ebuf);
                    const std::string key = NormalizeExeName(WideToUtf8(ebuf));
                    int mode = 0;
                    if (st->settings.excludedApps.count(key) > 0) mode = 2;
                    else if (st->settings.perAppMode.count(key) > 0 && st->settings.perAppMode[key]) mode = 1;
                    SendMessageW(st->cbMode, CB_SETCURSEL, static_cast<WPARAM>(mode), 0);
                }
            }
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
            if (!st) return 0;
            const int id = LOWORD(wParam);
            if (id == IDC_SS_FOOTER_LBL && HIWORD(wParam) == STN_CLICKED) {
                ShellExecuteW(hwnd, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_SS_ADD) {
                const std::string exe = NormalizeExeName(WideToUtf8(GetEditText(st->editExe)));
                if (exe.empty()) {
                    MessageBoxW(hwnd, L"Vui lòng nhập tên tiến trình (ví dụ: code.exe, wt.exe, winword.exe).",
                                L"vUnikey — Smart Switch", MB_ICONWARNING);
                    return 0;
                }
                const int mode = static_cast<int>(SendMessageW(st->cbMode, CB_GETCURSEL, 0, 0));
                if (mode == 2) {
                    st->settings.perAppMode.erase(exe);
                    st->settings.excludedApps.insert(exe);
                } else {
                    st->settings.excludedApps.erase(exe);
                    st->settings.perAppMode[exe] = (mode == 1);
                    st->settings.smartSwitchPerApp = true;
                }
                RefreshSmartList(st);
                SetWindowTextW(st->editExe, L"");
                SetFocus(st->editExe);
            } else if (id == IDC_SS_DEL) {
                const int sel = ListView_GetNextItem(st->listView, -1, LVNI_SELECTED);
                if (sel >= 0) {
                    wchar_t ebuf[256]{};
                    ListView_GetItemText(st->listView, sel, 0, ebuf, static_cast<int>(std::size(ebuf)));
                    const std::string exe = NormalizeExeName(WideToUtf8(ebuf));
                    st->settings.perAppMode.erase(exe);
                    st->settings.excludedApps.erase(exe);
                    RefreshSmartList(st);
                    SetWindowTextW(st->editExe, L"");
                }
            } else if (id == IDC_SS_PRESET) {
                st->settings.smartSwitchPerApp = true;
                st->settings.perAppMode["code.exe"] = false;
                st->settings.perAppMode["wt.exe"] = false;
                st->settings.perAppMode["cmd.exe"] = false;
                st->settings.perAppMode["powershell.exe"] = false;
                st->settings.perAppMode["pwsh.exe"] = false;
                st->settings.perAppMode["winword.exe"] = true;
                st->settings.perAppMode["excel.exe"] = true;
                RefreshSmartList(st);
            } else if (id == IDC_SS_BACKUP) {
                std::wstring path;
                if (PickIniFile(hwnd, true, path)) {
                    if (SaveSettingsToPath(st->settings, path, false)) {
                        MessageBoxW(hwnd, L"Đã sao lưu toàn bộ cấu hình vUnikey ra file .ini thành công!",
                                    L"vUnikey — Sao lưu cấu hình", MB_ICONINFORMATION);
                    } else {
                        MessageBoxW(hwnd, L"Không thể ghi file sao lưu.", L"vUnikey — Sao lưu cấu hình", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_SS_RESTORE) {
                std::wstring path;
                if (PickIniFile(hwnd, false, path)) {
                    st->settings = LoadSettingsFromPath(path);
                    RefreshSmartList(st);
                    MessageBoxW(hwnd,
                                L"Đã nạp cấu hình từ file sao lưu!\nBấm \"Lưu & Áp dụng\" để áp dụng ngay.",
                                L"vUnikey — Khôi phục cấu hình", MB_ICONINFORMATION);
                }
            } else if (id == IDC_SS_SAVE) {
                if (st->onApply) {
                    st->onApply(st->settings);
                }
                DestroyWindow(hwnd);
            } else if (id == IDC_SS_CANCEL || id == IDCANCEL) {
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
            g_smartHwnd = nullptr;
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

void ShowSmartSwitchDialog(
    HWND owner,
    const vunikey::hook::AppSettings& currentSettings,
    std::function<void(const vunikey::hook::AppSettings&)> onApplySettings) {

    if (g_smartHwnd && IsWindow(g_smartHwnd)) {
        ShowWindow(g_smartHwnd, SW_SHOW);
        SetForegroundWindow(g_smartHwnd);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = SmartWndProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APPICON));
        wc.hIconSm = static_cast<HICON>(LoadImageW(
            hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        wc.lpszClassName = L"vUnikeySmartSwitchDialog";
        RegisterClassExW(&wc);
        registered = true;
    }

    auto* st = new SmartDialogState{};
    st->settings = currentSettings;
    st->onApply = std::move(onApplySettings);

    const UINT dpi = GetWindowDpiSafe(owner);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT rc{ 0, 0, ScaleDpi(520, dpi), ScaleDpi(436, dpi) };
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);

    g_smartHwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"vUnikeySmartSwitchDialog",
        kSmartSwitchTitle,
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        owner, nullptr, hInst, st);
    if (g_smartHwnd) {
        CenterWindow(g_smartHwnd);
        ShowWindow(g_smartHwnd, SW_SHOW);
        SetForegroundWindow(g_smartHwnd);
    } else {
        delete st;
    }
}

} // namespace vunikey::ui
