#include "ai_dialog.hpp"
#include "app_config.hpp"
#include "i18n.hpp"
#include "version.hpp"
#include "vunikey/ai/named_pipe_provider.hpp"

#include <shellapi.h>

#include <string>

namespace vunikey::ui {

namespace {

constexpr int IDI_APPICON = 101;
constexpr const wchar_t* kWebsiteLabel = L"www.vUnikey.naha.com.vn";
constexpr const wchar_t* kWebsiteUrl   = L"https://www.vunikey.naha.com.vn";

enum AiCtrlId : int {
    IDC_AI_ENABLE     = 3301,
    IDC_AI_LOCAL_ONLY = 3302,
    IDC_AI_PRIVACY    = 3303,
    IDC_AI_PIPE       = 3304,
    IDC_AI_PROBE      = 3305,
    IDC_AI_SAVE       = 3306,
    IDC_AI_CANCEL     = 3307,
    IDC_AI_COPY_LBL   = 3398,
    IDC_AI_FOOTER_LBL = 3399,
};

struct AiDialogState {
    vunikey::hook::AppSettings settings{};
    std::function<void(const vunikey::hook::AppSettings&)> onApply;
    HWND chkEnable = nullptr;
    HWND chkLocalOnly = nullptr;
    HWND chkPrivacy = nullptr;
    HWND editPipe = nullptr;
    HWND copyLbl = nullptr;
    HWND footerLbl = nullptr;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT copyFont = nullptr;
    HFONT footerFont = nullptr;
};

HWND g_aiHwnd = nullptr;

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

HFONT CreateUiFont(UINT dpi, bool bold = false, int pt = 9, bool underline = false) {
    return CreateFontW(
        -MulDiv(pt, static_cast<int>(dpi), 72), 0, 0, 0,
        bold ? FW_SEMIBOLD : FW_NORMAL, FALSE, underline ? TRUE : FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
}

void SetControlFont(HWND ctrl, HFONT f) {
    SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(f), TRUE);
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

std::wstring GetEditText(HWND h) {
    const int len = GetWindowTextLengthW(h);
    if (len <= 0) return {};
    std::wstring s(static_cast<std::size_t>(len) + 1, L'\0');
    GetWindowTextW(h, s.data(), len + 1);
    s.resize(static_cast<std::size_t>(len));
    return s;
}

LRESULT CALLBACK AiWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* st = reinterpret_cast<AiDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<AiDialogState*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            const UINT dpi = GetWindowDpiSafe(hwnd);
            auto S = [dpi](int v) { return ScaleDpi(v, dpi); };
            const auto lang = st->settings.uiLanguage;

            st->font = CreateUiFont(dpi, false, 9);
            st->boldFont = CreateUiFont(dpi, true, 9);
            st->copyFont = CreateUiFont(dpi, false, 8, false);
            st->footerFont = CreateUiFont(dpi, false, 8, true);

            HWND hdr = CreateWindowExW(
                0, L"STATIC",
                Tr(lang,
                   L"NAHA AI Brains — Cầu nối gợi ý ngữ cảnh bất đồng bộ (IPC)",
                   L"NAHA AI Brains — Async Context Suggestion Bridge (IPC)"),
                WS_CHILD | WS_VISIBLE,
                S(16), S(12), S(450), S(22), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(hdr, st->boldFont);

            auto addCheck = [&](const wchar_t* text, int x, int y, int w, int id, bool checked) {
                HWND c = CreateWindowExW(
                    0, L"BUTTON", text,
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                    S(x), S(y), S(w), S(22), hwnd,
                    reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), cs->hInstance, nullptr);
                SetControlFont(c, st->font);
                SendMessageW(c, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
                return c;
            };

            st->chkEnable = addCheck(
                Tr(lang,
                   L"Bật cầu nối gợi ý NAHA AI Brains (Opt-in — mặc định tắt)",
                   L"Enable NAHA AI Brains bridge (Opt-in — off by default)"),
                18, 44, 446, IDC_AI_ENABLE, st->settings.aiBridge.enabled);

            st->chkLocalOnly = addCheck(
                Tr(lang,
                   L"Chế độ Local-only (chỉ dùng Named Pipe nội bộ \\\\.\\pipe\\...)",
                   L"Local-only mode (allow local \\\\.\\pipe\\... IPC only)"),
                18, 72, 446, IDC_AI_LOCAL_ONLY, st->settings.aiBridge.localOnly);

            st->chkPrivacy = addCheck(
                Tr(lang,
                   L"Tự động chặn ở ô mật khẩu, trình duyệt ẩn danh && trang ngân hàng",
                   L"Auto-block in passwords, incognito tabs && banking windows"),
                18, 100, 446, IDC_AI_PRIVACY, st->settings.aiBridge.blockSensitiveApps);

            HWND lPipe = CreateWindowExW(
                0, L"STATIC",
                Tr(lang, L"Named Pipe (tiến trình NAHA AI Brains):", L"Named Pipe (NAHA AI Brains worker):"),
                WS_CHILD | WS_VISIBLE,
                S(18), S(134), S(446), S(18), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(lPipe, st->font);

            st->editPipe = CreateWindowExW(
                WS_EX_CLIENTEDGE, L"EDIT",
                Utf8ToWide(st->settings.aiBridge.pipeName).c_str(),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                S(18), S(156), S(318), S(24), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_PIPE)), cs->hInstance, nullptr);
            SetControlFont(st->editPipe, st->font);

            HWND bProbe = CreateWindowExW(
                0, L"BUTTON",
                Tr(lang, L"Kiểm tra Pipe", L"Test Pipe"),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                S(344), S(155), S(118), S(26), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_PROBE)), cs->hInstance, nullptr);
            SetControlFont(bProbe, st->font);

            HWND note = CreateWindowExW(
                0, L"STATIC",
                Tr(lang,
                   L"Cam kết: Luồng gõ phím không bao giờ chờ phản hồi AI (< 1 ms).\n"
                   L"Khi popup gợi ý hiện dưới con trỏ: bấm Alt+1..3 để chọn, Esc để ẩn.",
                   L"Guarantee: Keystroke path never blocks on AI (< 1 ms).\n"
                   L"When suggestions appear below caret: press Alt+1..3 to pick, Esc to hide."),
                WS_CHILD | WS_VISIBLE,
                S(18), S(190), S(446), S(38), hwnd, nullptr, cs->hInstance, nullptr);
            SetControlFont(note, st->copyFont);

            HWND bSave = CreateWindowExW(
                0, L"BUTTON",
                Tr(lang, L"Lưu && Áp dụng", L"Save && Apply"),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                S(246), S(238), S(122), S(30), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_SAVE)), cs->hInstance, nullptr);
            HWND bCancel = CreateWindowExW(
                0, L"BUTTON",
                Tr(lang, L"Đóng", L"Close"),
                WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                S(374), S(238), S(88), S(30), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_CANCEL)), cs->hInstance, nullptr);
            SetControlFont(bSave, st->font);
            SetControlFont(bCancel, st->font);

            st->copyLbl = CreateWindowExW(
                0, L"STATIC", L"\u00A9",
                WS_CHILD | WS_VISIBLE | SS_RIGHT,
                S(306), S(276), S(16), S(18), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_COPY_LBL)), cs->hInstance, nullptr);
            SetControlFont(st->copyLbl, st->copyFont);
            st->footerLbl = CreateWindowExW(
                0, L"STATIC", kWebsiteLabel,
                WS_CHILD | WS_VISIBLE | SS_RIGHT | SS_NOTIFY,
                S(324), S(276), S(138), S(18), hwnd,
                reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_AI_FOOTER_LBL)), cs->hInstance, nullptr);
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
            if (!st) return 0;
            const int id = LOWORD(wParam);
            const auto lang = st->settings.uiLanguage;
            if (id == IDC_AI_FOOTER_LBL && HIWORD(wParam) == STN_CLICKED) {
                ShellExecuteW(hwnd, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_AI_PROBE) {
                const std::string pipe = WideToUtf8(GetEditText(st->editPipe));
                const bool localOnly = (SendMessageW(st->chkLocalOnly, BM_GETCHECK, 0, 0) == BST_CHECKED);
                if (localOnly && !vunikey::ai::IsLocalOnlyPipeName(pipe)) {
                    MessageBoxW(
                        hwnd,
                        Tr(lang,
                           L"Tên Pipe không hợp lệ cho chế độ Local-only!\nPhải bắt đầu bằng: \\\\.\\pipe\\...",
                           L"Invalid Pipe name for Local-only mode!\nMust start with: \\\\.\\pipe\\..."),
                        L"vUnikey — NAHA AI Brains",
                        MB_ICONWARNING);
                } else {
                    const bool alive = vunikey::ai::NamedPipeSuggestionProvider::ProbePipeAvailable(pipe, localOnly, 200);
                    MessageBoxW(
                        hwnd,
                        alive
                            ? Tr(lang,
                                 L"Kết nối thành công! Dịch vụ NAHA AI Brains đang lắng nghe trên Named Pipe này.",
                                 L"Connected! NAHA AI Brains worker is listening on this Named Pipe.")
                            : Tr(lang,
                                 L"Chưa phát hiện tiến trình NAHA AI Brains đang chạy trên Pipe này.\n(Bộ gõ vUnikey vẫn hoạt động bình thường, không bị ảnh hưởng.)",
                                 L"No NAHA AI Brains worker detected on this Pipe yet.\n(vUnikey typing continues normally without any delay.)"),
                        L"vUnikey — NAHA AI Brains",
                        alive ? MB_ICONINFORMATION : MB_ICONWARNING);
                }
            } else if (id == IDC_AI_SAVE) {
                const std::string pipe = WideToUtf8(GetEditText(st->editPipe));
                const bool localOnly = (SendMessageW(st->chkLocalOnly, BM_GETCHECK, 0, 0) == BST_CHECKED);
                if (localOnly && !vunikey::ai::IsLocalOnlyPipeName(pipe)) {
                    MessageBoxW(
                        hwnd,
                        Tr(lang,
                           L"Chế độ Local-only chỉ chấp nhận đường dẫn \\\\.\\pipe\\...",
                           L"Local-only mode requires a \\\\.\\pipe\\... path."),
                        L"vUnikey — NAHA AI Brains",
                        MB_ICONWARNING);
                    return 0;
                }
                st->settings.aiBridge.enabled = (SendMessageW(st->chkEnable, BM_GETCHECK, 0, 0) == BST_CHECKED);
                st->settings.aiBridge.localOnly = localOnly;
                st->settings.aiBridge.blockSensitiveApps = (SendMessageW(st->chkPrivacy, BM_GETCHECK, 0, 0) == BST_CHECKED);
                st->settings.aiBridge.pipeName = pipe.empty() ? vunikey::ai::kDefaultPipeName : pipe;
                if (st->onApply) {
                    st->onApply(st->settings);
                }
                DestroyWindow(hwnd);
            } else if (id == IDC_AI_CANCEL || id == IDCANCEL) {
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
            g_aiHwnd = nullptr;
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace

void ShowAiBridgeDialog(
    HWND owner,
    const vunikey::hook::AppSettings& currentSettings,
    std::function<void(const vunikey::hook::AppSettings&)> onApplySettings) {

    if (g_aiHwnd && IsWindow(g_aiHwnd)) {
        ShowWindow(g_aiHwnd, SW_SHOW);
        SetForegroundWindow(g_aiHwnd);
        return;
    }

    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AiWndProc;
        wc.hInstance = hInst;
        wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_APPICON));
        wc.hIconSm = static_cast<HICON>(LoadImageW(
            hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
            GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
        wc.lpszClassName = L"vUnikeyAiBridgeDialog";
        RegisterClassExW(&wc);
        registered = true;
    }

    auto* st = new AiDialogState{};
    st->settings = currentSettings;
    st->onApply = std::move(onApplySettings);

    const UINT dpi = GetWindowDpiSafe(owner);
    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
    RECT rc{ 0, 0, ScaleDpi(480, dpi), ScaleDpi(302, dpi) };
    AdjustWindowRectEx(&rc, style, FALSE, WS_EX_DLGMODALFRAME);

    g_aiHwnd = CreateWindowExW(
        WS_EX_DLGMODALFRAME,
        L"vUnikeyAiBridgeDialog",
        kAiBridgeTitle,
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        owner, nullptr, hInst, st);
    if (g_aiHwnd) {
        CenterWindow(g_aiHwnd);
        ShowWindow(g_aiHwnd, SW_SHOW);
        SetForegroundWindow(g_aiHwnd);
    } else {
        delete st;
    }
}

} // namespace vunikey::ui
