#pragma once

#include "vunikey/engine.hpp"
#include "vunikey/tsf/shared_state.hpp"
#include "vunikey/tsf/tsf_compat.hpp"

#include <string>

namespace vunikey::tsf {

class LangBarItemButton;

class TextService final
    : public ITfTextInputProcessorEx
    , public ITfThreadMgrEventSink
    , public ITfKeyEventSink
    , public ITfCompositionSink
    , public ITfDisplayAttributeProvider {
public:
    TextService();
    ~TextService();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

    // ITfTextInputProcessor
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* ptim, TfClientId tid) override;
    HRESULT STDMETHODCALLTYPE Deactivate() override;

    // ITfTextInputProcessorEx
    HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) override;

    // ITfThreadMgrEventSink
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr* pdim) override;
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr* pdim) override;
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) override;
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext* pic) override;
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext* pic) override;

    // ITfKeyEventSink
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL fForeground) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) override;
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) override;

    // ITfCompositionSink
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie ecWrite, ITfComposition* pComposition) override;

    // ITfDisplayAttributeProvider
    HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) override;
    HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) override;

    // Helpers used by EditSession & LangBarItemButton
    [[nodiscard]] ITfComposition* GetComposition() const noexcept { return composition_; }
    void SetComposition(ITfComposition* comp) noexcept;
    [[nodiscard]] TfGuidAtom GetDisplayAttrAtom() const noexcept { return displayAttrAtom_; }
    [[nodiscard]] bool IsVietnameseEnabled() const noexcept { return vietnameseEnabled_; }
    void ToggleVietnamese();
    void OnCompositionEndedInternal() noexcept;

private:
    LONG refCount_ = 1;
    ITfThreadMgr* threadMgr_ = nullptr;
    TfClientId clientId_ = TF_CLIENTID_NULL;
    DWORD threadMgrEventSinkCookie_ = TF_INVALID_COOKIE;
    ITfComposition* composition_ = nullptr;
    TfGuidAtom displayAttrAtom_ = TF_INVALID_GUIDATOM;
    LangBarItemButton* langBarItem_ = nullptr;

    Engine engine_{};
    SharedState sharedState_{};
    LONG lastSyncedSeq_ = -1;
    bool vietnameseEnabled_ = true;
    bool secureMode_ = false;
    bool composing_ = false;
    ITfContext* lastCheckedPwdCtx_ = nullptr;
    bool cachedIsPasswordCtx_ = false;

    void SyncFromSharedState();
    bool IsContextPasswordProtected(ITfContext* pic);
    void InvalidatePasswordScopeCache() noexcept {
        lastCheckedPwdCtx_ = nullptr;
        cachedIsPasswordCtx_ = false;
    }
    bool IsKeyEaten(WPARAM vk, LPARAM lParam, bool& outIsToggle) const;
    void RequestEndComposition(ITfContext* pic);
    void InitDisplayAttributeAtom();
    bool InitLangBarItem();
    void UninitLangBarItem();
    bool AdviseThreadMgrEventSink();
    void UnadviseThreadMgrEventSink();
    bool AdviseKeyEventSink();
    void UnadviseKeyEventSink();
};

} // namespace vunikey::tsf
