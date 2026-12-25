#include "vunikey/tsf/text_service.hpp"
#include "vunikey/tsf/display_attr.hpp"
#include "vunikey/tsf/edit_session.hpp"
#include "vunikey/tsf/guids.hpp"
#include "vunikey/tsf/langbar_button.hpp"
#include "vunikey/utf.hpp"

#include <inputscope.h>
#include <oleauto.h>
#include <new>

extern void DllAddRef() noexcept;
extern void DllRelease() noexcept;

namespace vunikey::tsf {

namespace {

// Inline GUID constants để tương thích link cả MinGW lẫn MSVC
constexpr GUID kGuidPropInputScope = {
    0x1713dd5a, 0x68e7, 0x4a5b, { 0x9a, 0xf6, 0x59, 0x2a, 0x59, 0x5c, 0x77, 0x8d }
};
constexpr GUID kIidITfInputScope = {
    0xfde1eaee, 0x6924, 0x4cdf, { 0x91, 0xe7, 0xda, 0x38, 0xcf, 0xf5, 0x55, 0x9d }
};

class PasswordScopeCheckSession final : public ITfEditSession {
public:
    explicit PasswordScopeCheckSession(ITfContext* ctx, bool* outIsPassword) noexcept
        : ctx_(ctx), outIsPassword_(outIsPassword) {
        if (ctx_) ctx_->AddRef();
    }
    ~PasswordScopeCheckSession() {
        if (ctx_) ctx_->Release();
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override {
        if (!ppvObj) return E_INVALIDARG;
        *ppvObj = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
            *ppvObj = static_cast<ITfEditSession*>(this);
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
        if (c == 0) delete this;
        return static_cast<ULONG>(c);
    }

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override {
        if (!ctx_ || !outIsPassword_) return S_OK;
        *outIsPassword_ = false;

        TF_SELECTION sel{};
        ULONG fetched = 0;
        if (FAILED(ctx_->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) || fetched == 0 || !sel.range) {
            return S_OK;
        }

        ITfReadOnlyProperty* prop = nullptr;
        if (SUCCEEDED(ctx_->GetAppProperty(kGuidPropInputScope, &prop)) && prop) {
            VARIANT var{};
            VariantInit(&var);
            if (SUCCEEDED(prop->GetValue(ec, sel.range, &var)) && var.vt == VT_UNKNOWN && var.punkVal) {
                ITfInputScope* scope = nullptr;
                if (SUCCEEDED(var.punkVal->QueryInterface(kIidITfInputScope, reinterpret_cast<void**>(&scope))) && scope) {
                    InputScope* scopes = nullptr;
                    UINT count = 0;
                    if (SUCCEEDED(scope->GetInputScopes(&scopes, &count)) && scopes) {
                        for (UINT i = 0; i < count; ++i) {
                            if (scopes[i] == IS_PASSWORD) {
                                *outIsPassword_ = true;
                                break;
                            }
                        }
                        CoTaskMemFree(scopes);
                    }
                    scope->Release();
                }
            }
            VariantClear(&var);
            prop->Release();
        }

        sel.range->Release();
        return S_OK;
    }

private:
    LONG refCount_ = 1;
    ITfContext* ctx_ = nullptr;
    bool* outIsPassword_ = nullptr;
};

bool IsModifierDown(int vk) noexcept {
    return (GetKeyState(vk) & 0x8000) != 0;
}

char32_t TranslateVk(UINT vk, LPARAM lParam, bool shiftDown, bool capsLock) noexcept {
    BYTE state[256]{};
    if (shiftDown) state[VK_SHIFT] = 0x80;
    if (capsLock)  state[VK_CAPITAL] = 0x01;
    const UINT scan = (static_cast<UINT>(lParam) >> 16) & 0xFFu;
    wchar_t buf[4]{};
    // Flag 4 prevents clobbering dead-key states on Win10 1607+
    const int n = ToUnicode(vk, scan, state, buf, 4, 4);
    if (n == 1) {
        return static_cast<char32_t>(buf[0]);
    }
    return 0;
}

bool IsHardResetKey(WPARAM vk) noexcept {
    switch (vk) {
        case VK_LEFT: case VK_RIGHT: case VK_UP: case VK_DOWN:
        case VK_HOME: case VK_END: case VK_PRIOR: case VK_NEXT:
        case VK_DELETE: case VK_ESCAPE: case VK_INSERT:
            return true;
        default:
            return false;
    }
}

} // namespace

TextService::TextService() {
    DllAddRef();
}

TextService::~TextService() {
    Deactivate();
    DllRelease();
}

HRESULT STDMETHODCALLTYPE TextService::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;

    if (IsEqualIID(riid, IID_IUnknown) ||
        IsEqualIID(riid, IID_ITfTextInputProcessor) ||
        IsEqualIID(riid, IID_ITfTextInputProcessorEx)) {
        *ppvObj = static_cast<ITfTextInputProcessorEx*>(this);
    } else if (IsEqualIID(riid, IID_ITfThreadMgrEventSink)) {
        *ppvObj = static_cast<ITfThreadMgrEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfKeyEventSink)) {
        *ppvObj = static_cast<ITfKeyEventSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfCompositionSink)) {
        *ppvObj = static_cast<ITfCompositionSink*>(this);
    } else if (IsEqualIID(riid, IID_ITfDisplayAttributeProvider)) {
        *ppvObj = static_cast<ITfDisplayAttributeProvider*>(this);
    }

    if (*ppvObj) {
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE TextService::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&refCount_));
}

ULONG STDMETHODCALLTYPE TextService::Release() {
    const LONG c = InterlockedDecrement(&refCount_);
    if (c == 0) {
        delete this;
    }
    return static_cast<ULONG>(c);
}

void TextService::SetComposition(ITfComposition* comp) noexcept {
    if (composition_ == comp) return;
    if (composition_) {
        composition_->Release();
    }
    composition_ = comp;
    if (composition_) {
        composition_->AddRef();
        composing_ = true;
    } else {
        composing_ = false;
    }
}

void TextService::OnCompositionEndedInternal() noexcept {
    SetComposition(nullptr);
    engine_.Reset();
    composing_ = false;
}

void TextService::SyncFromSharedState() {
    if (!sharedState_.IsOpen()) {
        sharedState_.OpenOrCreate(false);
    }
    if (!sharedState_.IsOpen()) {
        return;
    }
    const LONG seq = sharedState_.ReadSeq();
    if (seq != lastSyncedSeq_ && seq >= 0) {
        bool v = vietnameseEnabled_;
        EngineConfig cfg = engine_.GetConfig();
        if (sharedState_.ReadSnapshot(v, cfg)) {
            const bool modeChanged = (v != vietnameseEnabled_);
            vietnameseEnabled_ = v;
            engine_.SetConfig(cfg);
            lastSyncedSeq_ = seq;
            if (modeChanged && langBarItem_) {
                langBarItem_->NotifyChanged();
            }
        }
    }
}

void TextService::ToggleVietnamese() {
    vietnameseEnabled_ = !vietnameseEnabled_;
    engine_.Reset();
    if (sharedState_.IsOpen()) {
        sharedState_.WriteMode(vietnameseEnabled_);
        lastSyncedSeq_ = sharedState_.ReadSeq();
    }
    if (langBarItem_) {
        langBarItem_->NotifyChanged();
    }
}

void TextService::InitDisplayAttributeAtom() {
    ITfCategoryMgr* catMgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfCategoryMgr, reinterpret_cast<void**>(&catMgr))) && catMgr) {
        catMgr->RegisterGUID(GUID_VUnikeyDisplayAttr, &displayAttrAtom_);
        catMgr->Release();
    }
}

bool TextService::AdviseThreadMgrEventSink() {
    ITfSource* src = nullptr;
    if (FAILED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&src))) || !src) {
        return false;
    }
    const HRESULT hr = src->AdviseSink(
        IID_ITfThreadMgrEventSink,
        static_cast<ITfThreadMgrEventSink*>(this),
        &threadMgrEventSinkCookie_);
    src->Release();
    return SUCCEEDED(hr);
}

void TextService::UnadviseThreadMgrEventSink() {
    if (!threadMgr_ || threadMgrEventSinkCookie_ == TF_INVALID_COOKIE) {
        return;
    }
    ITfSource* src = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfSource, reinterpret_cast<void**>(&src))) && src) {
        src->UnadviseSink(threadMgrEventSinkCookie_);
        src->Release();
    }
    threadMgrEventSinkCookie_ = TF_INVALID_COOKIE;
}

bool TextService::AdviseKeyEventSink() {
    ITfKeystrokeMgr* keyMgr = nullptr;
    if (FAILED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keyMgr))) || !keyMgr) {
        return false;
    }
    const HRESULT hr = keyMgr->AdviseKeyEventSink(
        clientId_, static_cast<ITfKeyEventSink*>(this), TRUE);
    keyMgr->Release();
    return SUCCEEDED(hr);
}

void TextService::UnadviseKeyEventSink() {
    if (!threadMgr_ || clientId_ == TF_CLIENTID_NULL) {
        return;
    }
    ITfKeystrokeMgr* keyMgr = nullptr;
    if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfKeystrokeMgr, reinterpret_cast<void**>(&keyMgr))) && keyMgr) {
        keyMgr->UnadviseKeyEventSink(clientId_);
        keyMgr->Release();
    }
}

bool TextService::InitLangBarItem() {
    if (!threadMgr_) return false;
    ITfLangBarItemMgr* mgr = nullptr;
    if (FAILED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&mgr))) || !mgr) {
        return false;
    }
    langBarItem_ = new (std::nothrow) LangBarItemButton(this);
    bool ok = false;
    if (langBarItem_) {
        ok = SUCCEEDED(mgr->AddItem(static_cast<ITfLangBarItem*>(langBarItem_)));
        if (!ok) {
            langBarItem_->Detach();
            langBarItem_->Release();
            langBarItem_ = nullptr;
        }
    }
    mgr->Release();
    return ok;
}

void TextService::UninitLangBarItem() {
    if (!langBarItem_) return;
    if (threadMgr_) {
        ITfLangBarItemMgr* mgr = nullptr;
        if (SUCCEEDED(threadMgr_->QueryInterface(IID_ITfLangBarItemMgr, reinterpret_cast<void**>(&mgr))) && mgr) {
            mgr->RemoveItem(static_cast<ITfLangBarItem*>(langBarItem_));
            mgr->Release();
        }
    }
    langBarItem_->Detach();
    langBarItem_->Release();
    langBarItem_ = nullptr;
}

void TextService::RequestEndComposition(ITfContext* pic) {
    if (!pic || (!composition_ && !composing_)) {
        engine_.Reset();
        return;
    }
    auto* session = new (std::nothrow) EndCompositionSession(this, pic);
    if (session) {
        HRESULT hrSession = E_FAIL;
        pic->RequestEditSession(clientId_, session, TF_ES_ASYNCDONTCARE | TF_ES_READWRITE, &hrSession);
        session->Release();
    }
}

// ITfTextInputProcessor
HRESULT STDMETHODCALLTYPE TextService::Activate(ITfThreadMgr* ptim, TfClientId tid) {
    return ActivateEx(ptim, tid, 0);
}

// ITfTextInputProcessorEx
HRESULT STDMETHODCALLTYPE TextService::ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) {
    if (!ptim) return E_INVALIDARG;
    Deactivate();

    threadMgr_ = ptim;
    threadMgr_->AddRef();
    clientId_ = tid;
    secureMode_ = (dwFlags & TF_TMAE_SECUREMODE) != 0;

    sharedState_.OpenOrCreate(false);
    SyncFromSharedState();
    InitDisplayAttributeAtom();

    if (!AdviseThreadMgrEventSink() || !AdviseKeyEventSink()) {
        Deactivate();
        return E_FAIL;
    }

    InitLangBarItem();
    sharedState_.UpdateTsfHeartbeat(GetCurrentProcessId());
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::Deactivate() {
    OnCompositionEndedInternal();
    UninitLangBarItem();
    UnadviseKeyEventSink();
    UnadviseThreadMgrEventSink();
    sharedState_.Close();

    if (threadMgr_) {
        threadMgr_->Release();
        threadMgr_ = nullptr;
    }
    clientId_ = TF_CLIENTID_NULL;
    lastSyncedSeq_ = -1;
    secureMode_ = false;
    InvalidatePasswordScopeCache();
    return S_OK;
}

bool TextService::IsContextPasswordProtected(ITfContext* pic) {
    if (secureMode_) {
        return true;
    }
    if (!pic) {
        return false;
    }
    if (pic == lastCheckedPwdCtx_) {
        return cachedIsPasswordCtx_;
    }

    bool isPwd = false;
    auto* session = new (std::nothrow) PasswordScopeCheckSession(pic, &isPwd);
    if (session) {
        HRESULT hrSession = E_FAIL;
        pic->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READ, &hrSession);
        session->Release();
    }
    lastCheckedPwdCtx_ = pic;
    cachedIsPasswordCtx_ = isPwd;
    return isPwd;
}

// ITfThreadMgrEventSink
HRESULT STDMETHODCALLTYPE TextService::OnInitDocumentMgr(ITfDocumentMgr* /*pdim*/) { return S_OK; }
HRESULT STDMETHODCALLTYPE TextService::OnUninitDocumentMgr(ITfDocumentMgr* /*pdim*/) { return S_OK; }
HRESULT STDMETHODCALLTYPE TextService::OnSetFocus(ITfDocumentMgr* pdimFocus, ITfDocumentMgr* pdimPrevFocus) {
    InvalidatePasswordScopeCache();
    if (pdimPrevFocus && composition_) {
        ITfContext* prevCtx = nullptr;
        if (SUCCEEDED(pdimPrevFocus->GetTop(&prevCtx)) && prevCtx) {
            RequestEndComposition(prevCtx);
            prevCtx->Release();
        }
    } else if (pdimFocus != pdimPrevFocus) {
        engine_.Reset();
    }
    if (pdimFocus && sharedState_.IsOpen()) {
        sharedState_.UpdateTsfHeartbeat(GetCurrentProcessId());
    }
    return S_OK;
}
HRESULT STDMETHODCALLTYPE TextService::OnPushContext(ITfContext* /*pic*/) {
    InvalidatePasswordScopeCache();
    return S_OK;
}
HRESULT STDMETHODCALLTYPE TextService::OnPopContext(ITfContext* /*pic*/) {
    InvalidatePasswordScopeCache();
    return S_OK;
}

// ITfKeyEventSink
HRESULT STDMETHODCALLTYPE TextService::OnSetFocus(BOOL fForeground) {
    InvalidatePasswordScopeCache();
    if (!fForeground) {
        engine_.Reset();
    } else {
        SyncFromSharedState();
        if (sharedState_.IsOpen()) {
            sharedState_.UpdateTsfHeartbeat(GetCurrentProcessId());
        }
    }
    return S_OK;
}

bool TextService::IsKeyEaten(WPARAM vk, LPARAM lParam, bool& outIsToggle) const {
    outIsToggle = false;
    if (secureMode_) {
        return false;
    }
    const bool ctrl = IsModifierDown(VK_CONTROL);
    const bool alt  = IsModifierDown(VK_MENU);
    const bool win  = IsModifierDown(VK_LWIN) || IsModifierDown(VK_RWIN);

    // Alt+Z quick toggle inside TSF
    if (alt && !ctrl && !win && vk == 'Z') {
        outIsToggle = true;
        return true;
    }
    if (!vietnameseEnabled_) {
        return false;
    }
    if (ctrl || alt || win) {
        return false;
    }
    if (IsHardResetKey(vk)) {
        return false;
    }
    if (vk == VK_BACK || vk == VK_SPACE || vk == VK_RETURN || vk == VK_TAB) {
        return composing_;
    }
    const bool shift = IsModifierDown(VK_SHIFT);
    const bool caps = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
    const char32_t ch = TranslateVk(static_cast<UINT>(vk), lParam, shift, caps);
    if (ch == 0) {
        return false;
    }
    // Eat printable keys whenever composing or when starting a new letter syllable
    return composing_ || IsAsciiLetter(ch);
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    if (!pic) return S_OK;

    SyncFromSharedState();
    if (sharedState_.IsOpen()) {
        sharedState_.UpdateTsfHeartbeat(GetCurrentProcessId());
    }
    if (IsContextPasswordProtected(pic)) {
        return S_OK;
    }

    bool isToggle = false;
    *pfEaten = IsKeyEaten(wParam, lParam, isToggle) ? TRUE : FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnTestKeyUp(ITfContext* /*pic*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyDown(ITfContext* pic, WPARAM wParam, LPARAM lParam, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    if (!pic || secureMode_) return S_OK;

    SyncFromSharedState();
    if (sharedState_.IsOpen()) {
        sharedState_.UpdateTsfHeartbeat(GetCurrentProcessId());
    }
    if (IsContextPasswordProtected(pic)) {
        RequestEndComposition(pic);
        return S_OK;
    }

    bool isToggle = false;
    if (!IsKeyEaten(wParam, lParam, isToggle)) {
        if (IsHardResetKey(wParam) || IsModifierDown(VK_CONTROL) || IsModifierDown(VK_MENU)) {
            RequestEndComposition(pic);
        }
        return S_OK;
    }

    if (isToggle) {
        RequestEndComposition(pic);
        ToggleVietnamese();
        *pfEaten = TRUE;
        return S_OK;
    }

    const bool shift = IsModifierDown(VK_SHIFT);
    const bool caps = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;

    KeyEvent ev{};
    ev.isShift = shift;
    ev.isCapsLock = caps;
    char32_t sepChar = 0;

    if (wParam == VK_BACK) {
        ev.isBackspace = true;
    } else if (wParam == VK_SPACE) {
        ev.isSpace = true;
        sepChar = U' ';
    } else if (wParam == VK_RETURN) {
        ev.isEnter = true;
        sepChar = U'\n';
    } else if (wParam == VK_TAB) {
        ev.isTab = true;
        sepChar = U'\t';
    } else {
        ev.codePoint = TranslateVk(static_cast<UINT>(wParam), lParam, shift, caps);
        if (ev.codePoint == 0) {
            return S_OK;
        }
    }

    const EngineAction act = engine_.ProcessKey(ev);

    // Composition updates directly via ITfContextComposition — ZERO Backspace ever sent!
    std::u16string compText = engine_.CurrentCompositionUtf16();
    if (act.kind == ActionKind::Commit) {
        // If word finalized with replacement (macro/auto-restore), reconstruct full committed text + sep
        if (!act.replacementUtf16.empty() || act.backspaceCount > 0) {
            compText = Utf32ToUtf16(engine_.LastCommittedNfc());
            if (sepChar != 0 && sepChar != U'\n' && sepChar != U'\t') {
                compText.push_back(static_cast<char16_t>(sepChar));
            }
            auto* session = new (std::nothrow) UpdateCompositionSession(this, pic, std::move(compText), true);
            if (session) {
                HRESULT hrSession = E_FAIL;
                pic->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
                session->Release();
            }
            // Let Enter/Tab pass through naturally so host app handles submit/focus change cleanly
            *pfEaten = (sepChar == U'\n' || sepChar == U'\t') ? FALSE : TRUE;
        } else {
            // Simple commit: remove underline and let separator pass through natively
            RequestEndComposition(pic);
            *pfEaten = FALSE;
        }
        return S_OK;
    }

    if (act.kind == ActionKind::PassThrough && !composing_) {
        return S_OK;
    }

    if (ev.isBackspace && compText.empty()) {
        auto* session = new (std::nothrow) UpdateCompositionSession(this, pic, u"", true);
        if (session) {
            HRESULT hrSession = E_FAIL;
            pic->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
            session->Release();
        }
        *pfEaten = TRUE;
        return S_OK;
    }

    auto* session = new (std::nothrow) UpdateCompositionSession(this, pic, std::move(compText), false);
    if (session) {
        HRESULT hrSession = E_FAIL;
        pic->RequestEditSession(clientId_, session, TF_ES_SYNC | TF_ES_READWRITE, &hrSession);
        session->Release();
        *pfEaten = TRUE;
    }
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnKeyUp(ITfContext* /*pic*/, WPARAM /*wParam*/, LPARAM /*lParam*/, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::OnPreservedKey(ITfContext* pic, REFGUID rguid, BOOL* pfEaten) {
    if (!pfEaten) return E_INVALIDARG;
    *pfEaten = FALSE;
    if (IsEqualGUID(rguid, GUID_VUnikeyPreservedToggle)) {
        RequestEndComposition(pic);
        ToggleVietnamese();
        *pfEaten = TRUE;
    }
    return S_OK;
}

// ITfCompositionSink
HRESULT STDMETHODCALLTYPE TextService::OnCompositionTerminated(TfEditCookie /*ecWrite*/, ITfComposition* /*pComposition*/) {
    OnCompositionEndedInternal();
    return S_OK;
}

// ITfDisplayAttributeProvider
HRESULT STDMETHODCALLTYPE TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) {
    if (!ppEnum) return E_INVALIDARG;
    auto* en = new (std::nothrow) vunikey::tsf::EnumDisplayAttributeInfo();
    if (!en) {
        *ppEnum = nullptr;
        return E_OUTOFMEMORY;
    }
    *ppEnum = en;
    return S_OK;
}

HRESULT STDMETHODCALLTYPE TextService::GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) {
    if (!ppInfo) return E_INVALIDARG;
    *ppInfo = nullptr;
    if (!IsEqualGUID(guid, GUID_VUnikeyDisplayAttr)) {
        return E_INVALIDARG;
    }
    auto* info = new (std::nothrow) DisplayAttributeInfo();
    if (!info) {
        return E_OUTOFMEMORY;
    }
    *ppInfo = info;
    return S_OK;
}

} // namespace vunikey::tsf
