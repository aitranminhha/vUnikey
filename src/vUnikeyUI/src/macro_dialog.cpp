#include "macro_dialog.hpp"
#include "app_config.hpp"
#include "version.hpp"
#include "vunikey/macro.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace vunikey::ui {

namespace {

constexpr int IDI_APPICON = 101;
constexpr const wchar_t* kWebsiteLabel = L"www.vUnikey.naha.com.vn";
constexpr const wchar_t* kWebsiteUrl   = L"https://www.vunikey.naha.com.vn";

enum MacroCtrlId : int {
    IDC_MAC_LIST       = 3101,
    IDC_MAC_KEY        = 3102,
    IDC_MAC_VAL        = 3103,
    IDC_MAC_ADD        = 3104,
    IDC_MAC_DEL        = 3105,
    IDC_MAC_IMPORT     = 3106,
    IDC_MAC_EXPORT     = 3107,
    IDC_MAC_OPEN_RAW   = 3108,
    IDC_MAC_SAVE       = 3109,
    IDC_MAC_CANCEL     = 3110,
    IDC_MAC_COPY_LBL   = 3198,
    IDC_MAC_FOOTER_LBL = 3199,
};

struct MacroDialogState {
    std::string filePathUtf8;
    std::function<bool(const std::string&)> onReloadMacro;
    vunikey::MacroTable table{};
    HWND listView = nullptr;
    HWND editKey = nullptr;
    HWND editVal = nullptr;
    HWND copyLbl = nullptr;
    HWND footerLbl = nullptr;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT copyFont = nullptr;
    HFONT footerFont = nullptr;
};

HWND g_macroHwnd = nullptr;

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

std::string TrimUtf8(std::string s) {
    auto isWs = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!s.empty() && isWs(static_cast<unsigned char>(s.front()))) s.erase(s.begin());
    while (!s.empty() && isWs(static_cast<unsigned char>(s.back())))  s.pop_back();
    return s;
}

bool LoadMacroFileIntoTable(const std::wstring& path, vunikey::MacroTable& table, bool clearFirst) {
    std::ifstream ifs(path.c_str(), std::ios::binary);
    if (!ifs.is_open()) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    if (clearFirst) table.Clear();
    table.LoadFromText(ss.str());
    return true;
}

bool SaveTableToMacroFile(const std::wstring& path, const vunikey::MacroTable& table) {
    std::ofstream ofs(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << table.SaveToText();
    return ofs.good();
}

void RefreshListView(MacroDialogState* st) {
    if (!st || !st->listView) return;
    SendMessageW(st->listView, LVM_DELETEALLITEMS, 0, 0);
    auto entries = st->table.List();
    std::sort(entries.begin(), entries.end(), [](const auto& a, const auto& b) {
        return a.key < b.key;
    });

    int idx = 0;
    for (const auto& entry : entries) {
        std::wstring k = Utf8ToWide(entry.key);
        std::wstring v = Utf8ToWide(entry.value);
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = idx;
        item.iSubItem = 0;
        item.pszText = k.data();
        ListView_InsertItem(st->listView, &item);
        ListView_SetItemText(st->listView, idx, 1, v.data());
        ++idx;
    }
}

bool PickTextFile(HWND owner, bool saveMode, std::wstring& outPath) {
    wchar_t buf[MAX_PATH * 2]{};
    if (saveMode) {
        wcsncpy(buf, L"vUnikey_macros.txt", std::size(buf) - 1);
    }
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"UniKey / vUnikey Macro (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = static_cast<DWORD>(std::size(buf));
    ofn.lpstrDefExt = L"txt";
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

LRESULT CALLBACK MacroWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<MacroDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<MacroDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            const UINT dpi = GetWindowDpiSafe(hwnd);
            auto S = [dpi](int v) { return ScaleDpi(v, dpi); };
            st->font = CreateUiFont(dpi, false, 9);
            st->boldFont = CreateUiFont(dpi, true, 10);
            st->copyFont = CreateUiFont(dpi, false, 8, false);
            st->footerFont = CreateUiFont(dpi, false, 8, true);

            HWND hdr = CreateWindowExW(
                0, L"STATIC", L"Quản lý bảng Gõ tắt (Macro — tương thích file .txt UniKey)",
                WS_CHILD | WS_VISIBLE,
                S(16), S(12), S(488), S(22), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(hdr, st->boldFont);

            st->listView = CreateWindowExW(
                WS_EX_CLIENTEDGE, WC_LISTVIEWW, nullptr,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                S(16), S(40), S(488), S(196),
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_LIST)), cs->hInstance, nullptr);
            SetControlFont(st->listView, st->font);
            ListView_SetExtendedListViewStyle(st->listView, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

            LVCOLUMNW col{};
            col.mask = LVCF_TEXT | LVCF_WIDTH;
            wchar_t col1Text[] = L"Từ viết tắt";
            col.cx = S(130);
            col.pszText = col1Text;
            ListView_InsertColumn(st->listView, 0, &col);

            wchar_t col2Text[] = L"Nội dung thay thế (tự giữ Hoa/thường)";
            col.cx = S(334);
            col.pszText = col2Text;
            ListView_InsertColumn(st->listView, 1, &col);

            // Hàng thêm / sửa
            HWND lKey = CreateWindowExW(0, L"STATIC", L"Từ tắt:", WS_CHILD | WS_VISIBLE,
                                        S(16), S(248), S(54), S(20), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(lKey, st->font);
            st->editKey = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                          S(70), S(244), S(96), S(24),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_KEY)), cs->hInstance, nullptr);
            SetControlFont(st->editKey, st->font);

            HWND lVal = CreateWindowExW(0, L"STATIC", L"Thay bằng:", WS_CHILD | WS_VISIBLE,
                                        S(176), S(248), S(68), S(20), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(lVal, st->font);
            st->editVal = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", nullptr,
                                          WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                          S(246), S(244), S(258), S(24),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_VAL)), cs->hInstance, nullptr);
            SetControlFont(st->editVal, st->font);

            HWND bAdd = CreateWindowExW(0, L"BUTTON", L"Thêm / Cập nhật", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(16), S(278), S(118), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_ADD)), cs->hInstance, nullptr);
            HWND bDel = CreateWindowExW(0, L"BUTTON", L"Xóa mục chọn", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(140), S(278), S(104), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_DEL)), cs->hInstance, nullptr);
            HWND bImp = CreateWindowExW(0, L"BUTTON", L"Import .txt...", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(254), S(278), S(96), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_IMPORT)), cs->hInstance, nullptr);
            HWND bExp = CreateWindowExW(0, L"BUTTON", L"Export .txt...", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(356), S(278), S(92), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_EXPORT)), cs->hInstance, nullptr);
            HWND bRaw = CreateWindowExW(0, L"BUTTON", L"File", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                        S(454), S(278), S(50), S(28),
                                        hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_OPEN_RAW)), cs->hInstance, nullptr);
            SetControlFont(bAdd, st->font);
            SetControlFont(bDel, st->font);
            SetControlFont(bImp, st->font);
            SetControlFont(bExp, st->font);
            SetControlFont(bRaw, st->font);

            HWND hint = CreateWindowExW(
                0, L"STATIC",
                L"Mẹo: Nhập chữ thường (vd: ko -> không). vUnikey tự động đổi Ko -> Không, KO -> KHÔNG.",
                WS_CHILD | WS_VISIBLE,
                S(16), S(314), S(488), S(20), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(hint, st->copyFont);

            HWND bSave = CreateWindowExW(0, L"BUTTON", L"Lưu && Áp dụng",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                         S(284), S(342), S(124), S(30),
                                         hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_SAVE)), cs->hInstance, nullptr);
            HWND bCancel = CreateWindowExW(0, L"BUTTON", L"Đóng", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                                           S(416), S(342), S(88), S(30),
                                           hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_CANCEL)), cs->hInstance, nullptr);
            SetControlFont(bSave, st->font);
            SetControlFont(bCancel, st->font);

            st->copyLbl = CreateWindowExW(0, L"STATIC", L"\u00A9",
                                          WS_CHILD | WS_VISIBLE | SS_RIGHT,
                                          S(348), S(378), S(16), S(18),
                                          hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_COPY_LBL)), cs->hInstance, nullptr);
            SetControlFont(st->copyLbl, st->copyFont);
            st->footerLbl = CreateWindowExW(0, L"STATIC", kWebsiteLabel,
                                            WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_NOTIFY,
                                            S(366), S(378), S(138), S(18),
                                            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_MAC_FOOTER_LBL)), cs->hInstance, nullptr);
            SetControlFont(st->footerLbl, st->footerFont);

            EnsureDefaultMacroFileExists(st->filePathUtf8);
            LoadMacroFileIntoTable(Utf8ToWide(st->filePathUtf8), st->table, true);
            RefreshListView(st);
            return 0;
        }
        case WM_NOTIFY: {
            if (!st) return 0;
            auto* nm = reinterpret_cast<NMHDR*>(lParam);
            if (nm && nm->idFrom == IDC_MAC_LIST && nm->code == LVN_ITEMCHANGED) {
                auto* lvn = reinterpret_cast<NMLISTVIEW*>(lParam);
                if ((lvn->uNewState & LVIS_SELECTED) != 0 && lvn->iItem >= 0) {
                    wchar_t kbuf[256]{};
                    wchar_t vbuf[1024]{};
                    ListView_GetItemText(st->listView, lvn->iItem, 0, kbuf, static_cast<int>(std::size(kbuf)));
                    ListView_GetItemText(st->listView, lvn->iItem, 1, vbuf, static_cast<int>(std::size(vbuf)));
                    SetWindowTextW(st->editKey, kbuf);
                    SetWindowTextW(st->editVal, vbuf);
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
            if (id == IDC_MAC_FOOTER_LBL && HIWORD(wParam) == STN_CLICKED) {
                ShellExecuteW(hwnd, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_MAC_ADD) {
                const std::string k = TrimUtf8(WideToUtf8(GetEditText(st->editKey)));
                const std::string v = TrimUtf8(WideToUtf8(GetEditText(st->editVal)));
                if (k.empty() || v.empty()) {
                    MessageBoxW(hwnd, L"Vui lòng nhập cả \"Từ tắt\" và \"Thay bằng\".", L"vUnikey — Gõ tắt", MB_ICONWARNING);
                    return 0;
                }
                st->table.Set(k, v);
                RefreshListView(st);
                SetWindowTextW(st->editKey, L"");
                SetWindowTextW(st->editVal, L"");
                SetFocus(st->editKey);
            } else if (id == IDC_MAC_DEL) {
                const int sel = ListView_GetNextItem(st->listView, -1, LVNI_SELECTED);
                if (sel >= 0) {
                    wchar_t kbuf[256]{};
                    ListView_GetItemText(st->listView, sel, 0, kbuf, static_cast<int>(std::size(kbuf)));
                    st->table.Remove(WideToUtf8(kbuf));
                    RefreshListView(st);
                    SetWindowTextW(st->editKey, L"");
                    SetWindowTextW(st->editVal, L"");
                }
            } else if (id == IDC_MAC_IMPORT) {
                std::wstring chosen;
                if (PickTextFile(hwnd, false, chosen)) {
                    const std::size_t before = st->table.Size();
                    if (LoadMacroFileIntoTable(chosen, st->table, false)) {
                        RefreshListView(st);
                        const std::wstring msgText =
                            L"Đã nhập bảng gõ tắt thành công! Tổng số mục hiện tại: " +
                            std::to_wstring(st->table.Size()) + L" (tăng thêm " +
                            std::to_wstring(st->table.Size() >= before ? st->table.Size() - before : 0) +
                            L" mục mới).\nBấm \"Lưu & Áp dụng\" để kích hoạt.";
                        MessageBoxW(hwnd, msgText.c_str(), L"vUnikey — Import Macro", MB_ICONINFORMATION);
                    } else {
                        MessageBoxW(hwnd, L"Không thể đọc file đã chọn.", L"vUnikey — Import Macro", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_MAC_EXPORT) {
                std::wstring chosen;
                if (PickTextFile(hwnd, true, chosen)) {
                    if (SaveTableToMacroFile(chosen, st->table)) {
                        MessageBoxW(hwnd, L"Đã xuất bảng gõ tắt thành công (định dạng UTF-8 tương thích UniKey).",
                                    L"vUnikey — Export Macro", MB_ICONINFORMATION);
                    } else {
                        MessageBoxW(hwnd, L"Không thể ghi file xuất.", L"vUnikey — Export Macro", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_MAC_OPEN_RAW) {
                EnsureDefaultMacroFileExists(st->filePathUtf8);
                ShellExecuteW(hwnd, L"open", Utf8ToWide(st->filePathUtf8).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_MAC_SAVE) {
                const std::wstring targetPath = Utf8ToWide(st->filePathUtf8);
                if (!SaveTableToMacroFile(targetPath, st->table)) {
                    MessageBoxW(hwnd, L"Không thể lưu file macros.txt.", L"vUnikey — Gõ tắt", MB_ICONERROR);
                    return 0;
                }
                if (st->onReloadMacro) {
                    st->onReloadMacro(st->filePathUtf8);
                }
                DestroyWindow(hwnd);
            } else if (id == IDC_MAC_CANCEL || id == IDCANCEL) {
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
            g_macroHwnd = nullptr;
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

void ShowMacroManagerDialog(
    HWND owner,
    const std::string& macroFilePathUtf8,
    std::function<bool(const std::string&)> onReloadMacro) {

    if (g_macroHwnd && IsWindow(g_macroHwnd)) {
        ShowWindow(g_macroHwnd, SW_SHOW);
        SetForegroundWindow(g_macroHwnd);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = MacroWndProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APPICON));
        wc.hIconSm = static_cast<HICON>(LoadImageW(
            hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        wc.lpszClassName = L"vUnikeyMacroDialog";
        RegisterClassExW(&wc);
        registered = true;
    }

    auto* st = new MacroDialogState{};
    st->filePathUtf8 = macroFilePathUtf8;
    st->onReloadMacro = std::move(onReloadMacro);

    const UINT dpi = GetWindowDpiSafe(owner);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT rc{ 0, 0, ScaleDpi(520, dpi), ScaleDpi(404, dpi) };
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);

    g_macroHwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"vUnikeyMacroDialog",
        kMacroTitle,
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        owner, nullptr, hInst, st);
    if (g_macroHwnd) {
        CenterWindow(g_macroHwnd);
        ShowWindow(g_macroHwnd, SW_SHOW);
        SetForegroundWindow(g_macroHwnd);
    } else {
        delete st;
    }
}

} // namespace vunikey::ui
