#pragma once

#include "vunikey/tsf/tsf_compat.hpp"

#include <string>

namespace vunikey::tsf {

class TextService;

// Base ITfEditSession wrapper that properly manages COM reference count.
class EditSessionBase : public ITfEditSession {
public:
    EditSessionBase(TextService* service, ITfContext* context);
    virtual ~EditSessionBase();

    // IUnknown
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObj) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;

protected:
    TextService* service_ = nullptr;
    ITfContext* context_ = nullptr;

private:
    LONG refCount_ = 1;
};

// Starts or updates the underlined composition string directly — ZERO Backspace sent!
class UpdateCompositionSession final : public EditSessionBase {
public:
    UpdateCompositionSession(
        TextService* service,
        ITfContext* context,
        std::u16string text,
        bool commitNow);

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;

private:
    std::u16string text_;
    bool commitNow_ = false;
};

// Cleanly commits and ends any active composition (focus loss, mode switch, Esc/Enter).
class EndCompositionSession final : public EditSessionBase {
public:
    EndCompositionSession(TextService* service, ITfContext* context);

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;
};

// Queries exact screen rectangle of the active composition/caret via ITfContextView::GetTextExt (P7-02).
class QueryCaretRectSession final : public EditSessionBase {
public:
    QueryCaretRectSession(TextService* service, ITfContext* context, RECT* outRect, bool* outOk);

    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;

private:
    RECT* outRect_ = nullptr;
    bool* outOk_ = nullptr;
};

} // namespace vunikey::tsf
