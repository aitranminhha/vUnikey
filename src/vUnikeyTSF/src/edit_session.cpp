#include "vunikey/tsf/edit_session.hpp"
#include "vunikey/tsf/text_service.hpp"

#include <oleauto.h>

extern void DllAddRef() noexcept;
extern void DllRelease() noexcept;

namespace vunikey::tsf {

namespace {

void ApplyDisplayAttribute(
    TfEditCookie ec,
    ITfContext* context,
    ITfRange* range,
    TfGuidAtom atom) {
    if (!context || !range || atom == TF_INVALID_GUIDATOM) {
        return;
    }
    ITfProperty* prop = nullptr;
    if (SUCCEEDED(context->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) && prop) {
        VARIANT var{};
        VariantInit(&var);
        var.vt = VT_I4;
        var.lVal = static_cast<LONG>(atom);
        prop->SetValue(ec, range, &var);
        prop->Release();
    }
}

void ClearDisplayAttribute(TfEditCookie ec, ITfContext* context, ITfRange* range) {
    if (!context || !range) {
        return;
    }
    ITfProperty* prop = nullptr;
    if (SUCCEEDED(context->GetProperty(GUID_PROP_ATTRIBUTE, &prop)) && prop) {
        prop->Clear(ec, range);
        prop->Release();
    }
}

void MoveSelectionToEnd(TfEditCookie ec, ITfContext* context, ITfRange* range) {
    if (!context || !range) {
        return;
    }
    ITfRange* endRange = nullptr;
    if (SUCCEEDED(range->Clone(&endRange)) && endRange) {
        endRange->Collapse(ec, TF_ANCHOR_END);
        TF_SELECTION sel{};
        sel.range = endRange;
        sel.style.ase = TF_AE_NONE;
        sel.style.fInterimChar = FALSE;
        context->SetSelection(ec, 1, &sel);
        endRange->Release();
    }
}

} // namespace

EditSessionBase::EditSessionBase(TextService* service, ITfContext* context)
    : service_(service), context_(context) {
    DllAddRef();
    if (service_) service_->AddRef();
    if (context_) context_->AddRef();
}

EditSessionBase::~EditSessionBase() {
    if (context_) context_->Release();
    if (service_) service_->Release();
    DllRelease();
}

HRESULT STDMETHODCALLTYPE EditSessionBase::QueryInterface(REFIID riid, void** ppvObj) {
    if (!ppvObj) return E_INVALIDARG;
    *ppvObj = nullptr;
    if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_ITfEditSession)) {
        *ppvObj = static_cast<ITfEditSession*>(this);
        AddRef();
        return S_OK;
    }
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE EditSessionBase::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&refCount_));
}

ULONG STDMETHODCALLTYPE EditSessionBase::Release() {
    const LONG c = InterlockedDecrement(&refCount_);
    if (c == 0) {
        delete this;
    }
    return static_cast<ULONG>(c);
}

// -----------------------------------------------------------------------------

UpdateCompositionSession::UpdateCompositionSession(
    TextService* service,
    ITfContext* context,
    std::u16string text,
    bool commitNow)
    : EditSessionBase(service, context)
    , text_(std::move(text))
    , commitNow_(commitNow) {}

HRESULT STDMETHODCALLTYPE UpdateCompositionSession::DoEditSession(TfEditCookie ec) {
    if (!service_ || !context_) {
        return E_FAIL;
    }

    ITfComposition* comp = service_->GetComposition();
    ITfRange* range = nullptr;

    if (!comp) {
        // Start a fresh composition at the current selection (zero Backspace!)
        ITfInsertAtSelection* insertAtSel = nullptr;
        if (FAILED(context_->QueryInterface(IID_ITfInsertAtSelection, reinterpret_cast<void**>(&insertAtSel))) ||
            !insertAtSel) {
            return E_FAIL;
        }
        HRESULT hr = insertAtSel->InsertTextAtSelection(
            ec, TF_IAS_QUERYONLY, nullptr, 0, &range);
        insertAtSel->Release();
        if (FAILED(hr) || !range) {
            return FAILED(hr) ? hr : E_FAIL;
        }

        ITfContextComposition* ctxComp = nullptr;
        if (FAILED(context_->QueryInterface(IID_ITfContextComposition, reinterpret_cast<void**>(&ctxComp))) ||
            !ctxComp) {
            range->Release();
            return E_FAIL;
        }

        hr = ctxComp->StartComposition(
            ec, range, static_cast<ITfCompositionSink*>(service_), &comp);
        ctxComp->Release();
        range->Release();
        range = nullptr;

        if (FAILED(hr) || !comp) {
            return FAILED(hr) ? hr : E_FAIL;
        }
        service_->SetComposition(comp);
        comp->Release(); // SetComposition AddRef'd it
        comp = service_->GetComposition();
    }

    if (FAILED(comp->GetRange(&range)) || !range) {
        return E_FAIL;
    }

    const HRESULT hrSet = range->SetText(
        ec, 0, reinterpret_cast<const WCHAR*>(text_.data()), static_cast<LONG>(text_.size()));
    if (SUCCEEDED(hrSet)) {
        if (commitNow_ || text_.empty()) {
            ClearDisplayAttribute(ec, context_, range);
            MoveSelectionToEnd(ec, context_, range);
            comp->EndComposition(ec);
            service_->OnCompositionEndedInternal();
        } else {
            ApplyDisplayAttribute(ec, context_, range, service_->GetDisplayAttrAtom());
            MoveSelectionToEnd(ec, context_, range);
        }
    }

    range->Release();
    return hrSet;
}

// -----------------------------------------------------------------------------

EndCompositionSession::EndCompositionSession(TextService* service, ITfContext* context)
    : EditSessionBase(service, context) {}

HRESULT STDMETHODCALLTYPE EndCompositionSession::DoEditSession(TfEditCookie ec) {
    if (!service_ || !context_) {
        return S_OK;
    }
    ITfComposition* comp = service_->GetComposition();
    if (!comp) {
        service_->OnCompositionEndedInternal();
        return S_OK;
    }

    ITfRange* range = nullptr;
    if (SUCCEEDED(comp->GetRange(&range)) && range) {
        ClearDisplayAttribute(ec, context_, range);
        MoveSelectionToEnd(ec, context_, range);
        range->Release();
    }

    comp->EndComposition(ec);
    service_->OnCompositionEndedInternal();
    return S_OK;
}

// -----------------------------------------------------------------------------

QueryCaretRectSession::QueryCaretRectSession(
    TextService* service, ITfContext* context, RECT* outRect, bool* outOk)
    : EditSessionBase(service, context), outRect_(outRect), outOk_(outOk) {}

HRESULT STDMETHODCALLTYPE QueryCaretRectSession::DoEditSession(TfEditCookie ec) {
    if (outOk_) *outOk_ = false;
    if (!context_ || !outRect_) {
        return S_OK;
    }

    ITfContextView* view = nullptr;
    if (FAILED(context_->GetActiveView(&view)) || !view) {
        return S_OK;
    }

    ITfRange* range = nullptr;
    if (service_ && service_->GetComposition()) {
        service_->GetComposition()->GetRange(&range);
    }
    if (!range) {
        TF_SELECTION sel{};
        ULONG fetched = 0;
        if (SUCCEEDED(context_->GetSelection(ec, TF_DEFAULT_SELECTION, 1, &sel, &fetched)) && fetched > 0) {
            range = sel.range;
        }
    }

    if (range) {
        RECT rc{};
        BOOL clipped = FALSE;
        if (SUCCEEDED(view->GetTextExt(ec, range, &rc, &clipped))) {
            *outRect_ = rc;
            if (outOk_) *outOk_ = true;
        }
        range->Release();
    }

    view->Release();
    return S_OK;
}

} // namespace vunikey::tsf
