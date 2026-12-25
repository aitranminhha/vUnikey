#pragma once

#include "vunikey/tsf/tsf_compat.hpp"

namespace vunikey::tsf {

// Defines the thin dotted/solid underline shown under active TSF composition text.
class DisplayAttributeInfo final : public ITfDisplayAttributeInfo {
public:
    DisplayAttributeInfo();
    ~DisplayAttributeInfo();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // ITfDisplayAttributeInfo
    HRESULT STDMETHODCALLTYPE GetGUID(GUID* pguid) override;
    HRESULT STDMETHODCALLTYPE GetDescription(BSTR* pbstrDesc) override;
    HRESULT STDMETHODCALLTYPE GetAttributeInfo(TF_DISPLAYATTRIBUTE* pda) override;
    HRESULT STDMETHODCALLTYPE SetAttributeInfo(const TF_DISPLAYATTRIBUTE* pda) override;
    HRESULT STDMETHODCALLTYPE Reset() override;

private:
    LONG refCount_ = 1;
    TF_DISPLAYATTRIBUTE attr_{};
};

class EnumDisplayAttributeInfo final : public IEnumTfDisplayAttributeInfo {
public:
    EnumDisplayAttributeInfo();
    ~EnumDisplayAttributeInfo();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // IEnumTfDisplayAttributeInfo
    HRESULT STDMETHODCALLTYPE Clone(IEnumTfDisplayAttributeInfo** ppEnum) override;
    HRESULT STDMETHODCALLTYPE Next(ULONG ulCount, ITfDisplayAttributeInfo** rgInfo, ULONG* pcFetched) override;
    HRESULT STDMETHODCALLTYPE Reset() override;
    HRESULT STDMETHODCALLTYPE Skip(ULONG ulCount) override;

private:
    LONG refCount_ = 1;
    ULONG index_ = 0;
};

} // namespace vunikey::tsf
