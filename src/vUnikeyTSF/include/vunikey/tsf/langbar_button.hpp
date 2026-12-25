#pragma once

#include "vunikey/tsf/tsf_compat.hpp"

namespace vunikey::tsf {

class TextService;

// V/E toggle button on Windows Language Bar / Taskbar Input Indicator (P3-06).
class LangBarItemButton final : public ITfLangBarItemButton, public ITfSource {
public:
    explicit LangBarItemButton(TextService* service);
    ~LangBarItemButton();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // ITfLangBarItem
    HRESULT STDMETHODCALLTYPE GetInfo(TF_LANGBARITEMINFO* pInfo) override;
    HRESULT STDMETHODCALLTYPE GetStatus(DWORD* pdwStatus) override;
    HRESULT STDMETHODCALLTYPE Show(WINBOOL fShow) override;
    HRESULT STDMETHODCALLTYPE GetTooltipString(BSTR* pbstrToolTip) override;

    // ITfLangBarItemButton
    HRESULT STDMETHODCALLTYPE OnClick(TfLBIClick click, POINT pt, const RECT* prcArea) override;
    HRESULT STDMETHODCALLTYPE InitMenu(ITfMenu* pMenu) override;
    HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT wID) override;
    HRESULT STDMETHODCALLTYPE GetIcon(HICON* phIcon) override;
    HRESULT STDMETHODCALLTYPE GetText(BSTR* pbstrText) override;

    // ITfSource
    HRESULT STDMETHODCALLTYPE AdviseSink(REFIID riid, IUnknown* punk, DWORD* pdwCookie) override;
    HRESULT STDMETHODCALLTYPE UnadviseSink(DWORD dwCookie) override;

    void NotifyChanged(DWORD flags = TF_LBI_TEXT | TF_LBI_ICON | TF_LBI_TOOLTIP);
    void Detach() noexcept { service_ = nullptr; }

private:
    LONG refCount_ = 1;
    TextService* service_ = nullptr;
    ITfLangBarItemSink* sink_ = nullptr;
    DWORD sinkCookie_ = TF_INVALID_COOKIE;
    HICON iconV_ = nullptr;
    HICON iconE_ = nullptr;

    void EnsureIcons();
};

} // namespace vunikey::tsf
