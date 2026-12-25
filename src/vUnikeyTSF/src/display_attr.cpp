#include "vunikey/tsf/display_attr.hpp"
#include "vunikey/tsf/guids.hpp"

#include <new>

extern void DllAddRef() noexcept;
extern void DllRelease() noexcept;

namespace vunikey::tsf {

DisplayAttributeInfo::DisplayAttributeInfo() {
    DllAddRef();
    Reset();
}

DisplayAttributeInfo::~DisplayAttributeInfo() {
    DllRelease();
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfDisplayAttributeInfo)) {
        *ppvObj = static_cast<ITfDisplayAttributeInfo*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE DisplayAttributeInfo::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&refCount_));
}

ULONG STDMETHODCALLTYPE DisplayAttributeInfo::Release() {
    const LONG c = InterlockedDecrement(&refCount_);
    if (c == 0) {
        delete this;
    }
    return static_cast<ULONG>(c);
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::GetGUID(GUID* pguid) {
    if (!pguid) return E_INVALIDARG;
    *pguid = GUID_VUnikeyDisplayAttr;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::GetDescription(BSTR* pbstrDesc) {
    if (!pbstrDesc) return E_INVALIDARG;
    *pbstrDesc = SysAllocString(kDisplayAttrDesc);
    return *pbstrDesc ? S_OK : E_OUTOFMEMORY;
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::GetAttributeInfo(TF_DISPLAYATTRIBUTE* pda) {
    if (!pda) return E_INVALIDARG;
    *pda = attr_;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::SetAttributeInfo(const TF_DISPLAYATTRIBUTE* pda) {
    if (!pda) return E_INVALIDARG;
    attr_ = *pda;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE DisplayAttributeInfo::Reset() {
    attr_ = {};
    attr_.crText.type = TF_CT_NONE;
    attr_.crBk.type = TF_CT_NONE;
    attr_.lsStyle = TF_LS_DOT;
    attr_.fBoldLine = FALSE;
    attr_.crLine.type = TF_CT_NONE;
    attr_.bAttr = TF_ATTR_INPUT;
    return S_OK;
}

// -----------------------------------------------------------------------------

EnumDisplayAttributeInfo::EnumDisplayAttributeInfo() {
    DllAddRef();
}

EnumDisplayAttributeInfo::~EnumDisplayAttributeInfo() {
    DllRelease();
}

HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IEnumTfDisplayAttributeInfo)) {
        *ppvObj = static_cast<IEnumTfDisplayAttributeInfo*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE EnumDisplayAttributeInfo::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&refCount_));
}

ULONG STDMETHODCALLTYPE EnumDisplayAttributeInfo::Release() {
    const LONG c = InterlockedDecrement(&refCount_);
    if (c == 0) {
        delete this;
    }
    return static_cast<ULONG>(c);
}

HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo::Clone(IEnumTfDisplayAttributeInfo** ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    auto* cloned = new (std::nothrow) EnumDisplayAttributeInfo();
    if (!cloned) {
        *ppEnum = nullptr;
        return E_OUTOFMEMORY;
    }
    cloned->index_ = index_;
    *ppEnum = cloned;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo::Next(
    ULONG ulCount,
    ITfDisplayAttributeInfo** rgInfo,
    ULONG* pcFetched) {
    if (pcFetched) *pcFetched = 0;
    if (ulCount == 0) return S_OK;
    if (!rgInfo) return E_INVALIDARG;

    ULONG fetched = 0;
    while (fetched < ulCount && index_ < 1) {
        auto* info = new (std::nothrow) DisplayAttributeInfo();
        if (!info) {
            for (ULONG i = 0; i < fetched; ++i) {
                rgInfo[i]->Release();
                rgInfo[i] = nullptr;
            }
            return E_OUTOFMEMORY;
        }
        rgInfo[fetched++] = info;
        ++index_;
    }
    if (pcFetched) *pcFetched = fetched;
    return (fetched == ulCount) ? S_OK : S_FALSE;
}

HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo::Reset() {
    index_ = 0;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo::Skip(ULONG ulCount) {
    if (ulCount == 0) return S_OK;
    if (index_ == 0) {
        index_ = 1;
        return (ulCount == 1) ? S_OK : S_FALSE;
    }
    return S_FALSE;
}

} // namespace vunikey::tsf
