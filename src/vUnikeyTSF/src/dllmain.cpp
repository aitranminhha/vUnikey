#include "vunikey/tsf/guids.hpp"
#include "vunikey/tsf/text_service.hpp"

#include <new>

HINSTANCE g_hInst = nullptr;
static LONG g_dllRefCount = 0;

void DllAddRef() noexcept {
    InterlockedIncrement(&g_dllRefCount);
}

void DllRelease() noexcept {
    InterlockedDecrement(&g_dllRefCount);
}

namespace {

class ClassFactory final : public IClassFactory {
public:
    ClassFactory() { DllAddRef(); }
    ~ClassFactory() { DllRelease(); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppvObj = static_cast<IClassFactory*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&refCount_));
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const LONG c = InterlockedDecrement(&refCount_);
        if (c == 0) {
            delete this;
        }
        return static_cast<ULONG>(c);
    }

    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (pUnkOuter != nullptr) {
            return CLASS_E_NOAGGREGATION;
        }
        auto* svc = new (std::nothrow) vunikey::tsf::TextService();
        if (!svc) {
            return E_OUTOFMEMORY;
        }
        const HRESULT hr = svc->QueryInterface(riid, ppvObj);
        svc->Release();
        return hr;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL fLock) override {
        if (fLock) DllAddRef();
        else       DllRelease();
        return S_OK;
    }

private:
    LONG refCount_ = 1;
};

} // namespace

BOOL WINAPI DllMain(HINSTANCE hInstance, DWORD reason, LPVOID /*reserved*/) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_hInst = hInstance;
        DisableThreadLibraryCalls(hInstance);
    }
    return TRUE;
}

STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!ppv) return E_INVALIDARG;
    *ppv = nullptr;
    if (!IsEqualCLSID(rclsid, vunikey::tsf::CLSID_VUnikeyTextService)) {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
    auto* factory = new (std::nothrow) ClassFactory();
    if (!factory) {
        return E_OUTOFMEMORY;
    }
    const HRESULT hr = factory->QueryInterface(riid, ppv);
    factory->Release();
    return hr;
}

STDAPI DllCanUnloadNow() {
    return (InterlockedCompareExchange(&g_dllRefCount, 0, 0) == 0) ? S_OK : S_FALSE;
}
