#include "vunikey/ai/suggestion_popup.hpp"

#include <algorithm>
#include <string>

namespace vunikey::ai {

namespace {

int Scale(int px, UINT dpi) noexcept {
    return MulDiv(px, static_cast<int>(dpi), 96);
}

UINT GetMonitorDpiAtPoint(POINT pt) noexcept {
    HMODULE shcore = GetModuleHandleW(L"shcore.dll");
    if (!shcore) shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        using Fn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
        auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(shcore, "GetDpiForMonitor")));
        if (fn) {
            HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
            UINT dx = 96, dy = 96;
            if (mon && SUCCEEDED(fn(mon, 0, &dx, &dy)) && dx >= 96) {
                return dx;
            }
        }
    }
    return 96;
}

std::wstring U16ToWStr(const std::u16string& s) {
    return std::wstring(reinterpret_cast<const wchar_t*>(s.data()), s.size());
}

} // namespace

SuggestionPopup::~SuggestionPopup() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    if (font_) {
        DeleteObject(font_);
        font_ = nullptr;
    }
    if (smallFont_) {
        DeleteObject(smallFont_);
        smallFont_ = nullptr;
    }
}

void SuggestionPopup::SetOnSelect(SelectCallback cb) {
    onSelect_ = std::move(cb);
}

bool SuggestionPopup::TryGetActiveCaretScreenRect(RECT& outRect) noexcept {
    HWND fg = GetForegroundWindow();
    if (fg) {
        const DWORD tid = GetWindowThreadProcessId(fg, nullptr);
        GUITHREADINFO gti{};
        gti.cbSize = sizeof(GUITHREADINFO);
        if (tid != 0 && GetGUIThreadInfo(tid, &gti) && gti.hwndCaret) {
            RECT rc = gti.rcCaret;
            POINT tl{ rc.left, rc.top };
            POINT br{ rc.right, rc.bottom };
            if (ClientToScreen(gti.hwndCaret, &tl) && ClientToScreen(gti.hwndCaret, &br)) {
                outRect = { tl.x, tl.y, br.x, br.y };
                if (outRect.bottom <= outRect.top) {
                    outRect.bottom = outRect.top + 20;
                }
                return true;
            }
        }
    }
    POINT pt{};
    if (GetCursorPos(&pt)) {
        outRect = { pt.x, pt.y, pt.x + 2, pt.y + 20 };
        return true;
    }
    return false;
}

bool SuggestionPopup::EnsureCreated() {
    if (hwnd_ && IsWindow(hwnd_)) {
        return true;
    }
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        wc.lpszClassName = L"vUnikeyAiSuggestionPopup";
        RegisterClassExW(&wc);
        registered = true;
    }

    hwnd_ = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"vUnikeyAiSuggestionPopup",
        L"",
        WS_POPUP | WS_BORDER,
        0, 0, 220, 80,
        nullptr, nullptr, hInst, this);
    return hwnd_ != nullptr;
}

void SuggestionPopup::ShowAt(const RECT& caretScreenRect, const std::vector<SuggestionItem>& items) {
    if (items.empty()) {
        Hide();
        return;
    }
    if (!EnsureCreated()) {
        return;
    }

    items_.assign(items.begin(), items.begin() + std::min<std::size_t>(items.size(), 3));

    const POINT anchor{ caretScreenRect.left, caretScreenRect.bottom };
    const UINT newDpi = GetMonitorDpiAtPoint(anchor);
    if (!font_ || newDpi != dpi_) {
        dpi_ = newDpi;
        if (font_) DeleteObject(font_);
        if (smallFont_) DeleteObject(smallFont_);
        font_ = CreateFontW(
            -MulDiv(9, static_cast<int>(dpi_), 72), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        smallFont_ = CreateFontW(
            -MulDiv(8, static_cast<int>(dpi_), 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    }

    const int rowH = Scale(24, dpi_);
    const int footerH = Scale(20, dpi_);
    const int pad = Scale(6, dpi_);
    const int w = Scale(270, dpi_);
    const int h = pad * 2 + static_cast<int>(items_.size()) * rowH + footerH;

    int x = caretScreenRect.left;
    int y = caretScreenRect.bottom + Scale(4, dpi_);

    // Giữ popup luôn nằm gọn trong màn hình làm việc
    HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (mon && GetMonitorInfoW(mon, &mi)) {
        if (x + w > mi.rcWork.right) x = mi.rcWork.right - w - 4;
        if (x < mi.rcWork.left) x = mi.rcWork.left + 4;
        if (y + h > mi.rcWork.bottom) y = caretScreenRect.top - h - Scale(4, dpi_);
        if (y < mi.rcWork.top) y = mi.rcWork.top + 4;
    }

    SetWindowPos(hwnd_, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    InvalidateRect(hwnd_, nullptr, TRUE);
}

void SuggestionPopup::Hide() noexcept {
    items_.clear();
    if (hwnd_ && IsWindow(hwnd_)) {
        ShowWindow(hwnd_, SW_HIDE);
    }
}

bool SuggestionPopup::IsVisible() const noexcept {
    return hwnd_ && IsWindow(hwnd_) && IsWindowVisible(hwnd_) != FALSE && !items_.empty();
}

bool SuggestionPopup::PickByIndex(std::size_t index) {
    if (!IsVisible() || index >= items_.size()) {
        return false;
    }
    const SuggestionItem chosen = items_[index];
    Hide();
    if (onSelect_) {
        onSelect_(chosen);
    }
    return true;
}

void SuggestionPopup::Paint(HDC hdc) {
    RECT rc{};
    GetClientRect(hwnd_, &rc);

    HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
    FillRect(hdc, &rc, bg);
    DeleteObject(bg);

    SetBkMode(hdc, TRANSPARENT);
    const int pad = Scale(6, dpi_);
    const int rowH = Scale(24, dpi_);

    HGDIOBJ oldFont = SelectObject(hdc, font_);
    for (std::size_t i = 0; i < items_.size(); ++i) {
        RECT row{ pad, pad + static_cast<int>(i) * rowH, rc.right - pad, pad + static_cast<int>(i + 1) * rowH };
        if (i == 0) {
            HBRUSH hi = CreateSolidBrush(RGB(239, 246, 255));
            FillRect(hdc, &row, hi);
            DeleteObject(hi);
        }
        SetTextColor(hdc, RGB(37, 99, 235));
        std::wstring num = std::to_wstring(i + 1) + L". ";
        RECT numRc = row;
        numRc.left += Scale(4, dpi_);
        DrawTextW(hdc, num.c_str(), -1, &numRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        SetTextColor(hdc, RGB(15, 23, 42));
        RECT txtRc = row;
        txtRc.left += Scale(22, dpi_);
        std::wstring label = U16ToWStr(items_[i].text);
        if (!items_[i].reason.empty()) {
            label += L"  (" + U16ToWStr(items_[i].reason) + L")";
        }
        DrawTextW(hdc, label.c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }

    SelectObject(hdc, smallFont_);
    SetTextColor(hdc, RGB(100, 116, 139));
    RECT foot{ pad, rc.bottom - Scale(20, dpi_), rc.right - pad, rc.bottom - Scale(2, dpi_) };
    DrawTextW(hdc, L"NAHA AI · Alt+1..3 chọn · Esc ẩn", -1, &foot, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    SelectObject(hdc, oldFont);
}

LRESULT CALLBACK SuggestionPopup::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<SuggestionPopup*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return TRUE;
        }
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_LBUTTONUP: {
            if (self && !self->items_.empty()) {
                const int y = static_cast<short>(HIWORD(lParam));
                const int pad = Scale(6, self->dpi_);
                const int rowH = Scale(24, self->dpi_);
                if (y >= pad) {
                    const std::size_t idx = static_cast<std::size_t>((y - pad) / rowH);
                    if (idx < self->items_.size()) {
                        (void)self->PickByIndex(idx);
                    }
                }
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            if (self) {
                self->Paint(hdc);
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

} // namespace vunikey::ai
