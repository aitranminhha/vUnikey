#include "vunikey/tsf/langbar_button.hpp"
#include "vunikey/tsf/guids.hpp"
#include "vunikey/tsf/text_service.hpp"

#include <cstring>

extern void DllAddRef() noexcept;
extern void DllRelease() noexcept;

namespace vunikey::tsf {

namespace {

HICON CreateSmallBadgeIcon(wchar_t letter, COLORREF bgColor) {
    constexpr int size = 16;
    BITMAPV5HEADER bi{};
    bi.bV5Size = sizeof(BITMAPV5HEADER);
    bi.bV5Width = size;
    bi.bV5Height = -size;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    HDC hdcScreen = GetDC(nullptr);
    HDC hdc = CreateCompatibleDC(hdcScreen);
    void* bits = nullptr;
    HBITMAP bmpColor = CreateDIBSection(hdc, reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP bmpMask = CreateBitmap(size, size, 1, 1, nullptr);
    ReleaseDC(nullptr, hdcScreen);

    if (!bmpColor || !bmpMask) {
        if (bmpColor) DeleteObject(bmpColor);
        if (bmpMask) DeleteObject(bmpMask);
        DeleteDC(hdc);
        return nullptr;
    }

    HGDIOBJ oldBmp = SelectObject(hdc, bmpColor);
    HBRUSH brush = CreateSolidBrush(bgColor);
    RECT rc{ 0, 0, size, size };
    FillRect(hdc, &rc, brush);
    DeleteObject(brush);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    HFONT font = CreateFontW(
        -12, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ oldFont = SelectObject(hdc, font);
    DrawTextW(hdc, &letter, 1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
    DeleteObject(font);
    SelectObject(hdc, oldBmp);
    DeleteDC(hdc);

    // Force full alpha on drawn 16x16 badge
    auto* px = static_cast<DWORD*>(bits);
    for (int i = 0; i < size * size; ++i) {
        px[i] |= 0xFF000000u;
    }

    ICONINFO ii{};
    ii.fIcon = TRUE;
    ii.hbmMask = bmpMask;
    ii.hbmColor = bmpColor;
    HICON icon = CreateIconIndirect(&ii);
    DeleteObject(bmpColor);
    DeleteObject(bmpMask);
    return icon;
}

} // namespace

LangBarItemButton::LangBarItemButton(TextService* service)
    : service_(service) {
    DllAddRef();
}

LangBarItemButton::~LangBarItemButton() {
    if (sink_) {
        sink_->Release();
        sink_ = nullptr;
    }
    if (iconV_) DestroyIcon(iconV_);
    if (iconE_) DestroyIcon(iconE_);
    DllRelease();
}

void LangBarItemButton::EnsureIcons() {
    if (!iconV_) iconV_ = CreateSmallBadgeIcon(L'V', RGB(211, 47, 47));
    if (!iconE_) iconE_ = CreateSmallBadgeIcon(L'E', RGB(25, 118, 210));
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_ITfLangBarItem) ||
        IsEqualIID(riid, IID_ITfLangBarItemButton)) {
        *ppvObj = static_cast<ITfLangBarItemButton*>(this);
        AddRef();
        return S_OK;
    }
    if (IsEqualIID(riid, IID_ITfSource)) {
        *ppvObj = static_cast<ITfSource*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE LangBarItemButton::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&refCount_));
}

ULONG STDMETHODCALLTYPE LangBarItemButton::Release() {
    const LONG c = InterlockedDecrement(&refCount_);
    if (c == 0) {
        delete this;
    }
    return static_cast<ULONG>(c);
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::GetInfo(TF_LANGBARITEMINFO* pInfo) {
    if (!pInfo) return E_INVALIDARG;
    std::memset(pInfo, 0, sizeof(*pInfo));
    pInfo->clsidService = CLSID_VUnikeyTextService;
    pInfo->guidItem = GUID_VUnikeyLangBarItem;
    pInfo->dwStyle = TF_LBI_STYLE_BTN_BUTTON | TF_LBI_STYLE_SHOWNINTRAY;
    pInfo->ulSort = 0;
    wcsncpy(pInfo->szDescription, L"vUnikey V/E", TF_LBI_DESC_MAXLEN - 1);
    return S_OK;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::GetStatus(DWORD* pdwStatus) {
    if (!pdwStatus) return E_INVALIDARG;
    *pdwStatus = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::Show(WINBOOL /*fShow*/) {
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::GetTooltipString(BSTR* pbstrToolTip) {
    if (!pbstrToolTip) return E_INVALIDARG;
    const bool v = service_ ? service_->IsVietnameseEnabled() : true;
    *pbstrToolTip = SysAllocString(v ? kLangBarTooltipV : kLangBarTooltipE);
    return *pbstrToolTip ? S_OK : E_OUTOFMEMORY;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::OnClick(TfLBIClick click, POINT /*pt*/, const RECT* /*prcArea*/) {
    if (click == TF_LBI_CLK_LEFT && service_) {
        service_->ToggleVietnamese();
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::InitMenu(ITfMenu* /*pMenu*/) {
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::OnMenuSelect(UINT /*wID*/) {
    return E_NOTIMPL;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::GetIcon(HICON* phIcon) {
    if (!phIcon) return E_INVALIDARG;
    EnsureIcons();
    const bool v = service_ ? service_->IsVietnameseEnabled() : true;
    HICON src = v ? iconV_ : iconE_;
    *phIcon = src ? CopyIcon(src) : nullptr;
    return *phIcon ? S_OK : E_FAIL;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::GetText(BSTR* pbstrText) {
    if (!pbstrText) return E_INVALIDARG;
    const bool v = service_ ? service_->IsVietnameseEnabled() : true;
    *pbstrText = SysAllocString(v ? L"V" : L"E");
    return *pbstrText ? S_OK : E_OUTOFMEMORY;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) {
    if (!punk || !pdwCookie) return E_INVALIDARG;
    if (!IsEqualIID(riid, IID_ITfLangBarItemSink)) {
        return CONNECT_E_CANNOTCONNECT;
    }
    if (sink_) {
        return CONNECT_E_ADVISELIMIT;
    }
    if (FAILED(punk->QueryInterface(IID_ITfLangBarItemSink, reinterpret_cast<void**>(&sink_)))) {
        return E_NOINTERFACE;
    }
    sinkCookie_ = 1;
    *pdwCookie = sinkCookie_;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE LangBarItemButton::UnadviseSink(DWORD dwCookie) {
    if (dwCookie != sinkCookie_ || !sink_) {
        return CONNECT_E_NOCONNECTION;
    }
    sink_->Release();
    sink_ = nullptr;
    sinkCookie_ = TF_INVALID_COOKIE;
    return S_OK;
}

void LangBarItemButton::NotifyChanged(DWORD flags) {
    if (sink_) {
        sink_->OnUpdate(flags);
    }
}

} // namespace vunikey::tsf
