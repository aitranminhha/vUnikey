#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <ole2.h>
#include <msctf.h>
#include <ctfutb.h>
#include <olectl.h>
#include <textstor.h>

// Safe compatibility definitions for MinGW-w64 headers missing newer Win7/Win8 TSF interfaces.
// On MSVC / Windows SDK these guards skip automatically because msctf.h defines them natively.

#ifndef __ITfTextInputProcessorEx_INTERFACE_DEFINED__
#define __ITfTextInputProcessorEx_INTERFACE_DEFINED__
// {6e4e2102-f9cd-433d-b496-303ce03a6507}
EXTERN_C const IID IID_ITfTextInputProcessorEx;
struct ITfTextInputProcessorEx : public ITfTextInputProcessor {
    virtual HRESULT STDMETHODCALLTYPE ActivateEx(ITfThreadMgr* ptim, TfClientId tid, DWORD dwFlags) = 0;
};
#endif

#ifndef __ITfDisplayAttributeProvider_INTERFACE_DEFINED__
#define __ITfDisplayAttributeProvider_INTERFACE_DEFINED__
// {fee47777-163c-4769-996a-6e9c50ad8f54}
EXTERN_C const IID IID_ITfDisplayAttributeProvider;
struct ITfDisplayAttributeProvider : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** ppEnum) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDisplayAttributeInfo(REFGUID guid, ITfDisplayAttributeInfo** ppInfo) = 0;
};
#endif

#ifndef __ITfLangBarItemButton_INTERFACE_DEFINED__
#define __ITfLangBarItemButton_INTERFACE_DEFINED__
// {28c7f1d0-de25-11d2-afdd-00105a2799b5}
EXTERN_C const IID IID_ITfLangBarItemButton;
enum TfLBIClick {
    TF_LBI_CLK_RIGHT = 1,
    TF_LBI_CLK_LEFT  = 2
};
struct ITfMenu;
struct ITfLangBarItemButton : public ITfLangBarItem {
    virtual HRESULT STDMETHODCALLTYPE OnClick(TfLBIClick click, POINT pt, const RECT* prcArea) = 0;
    virtual HRESULT STDMETHODCALLTYPE InitMenu(ITfMenu* pMenu) = 0;
    virtual HRESULT STDMETHODCALLTYPE OnMenuSelect(UINT wID) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetIcon(HICON* phIcon) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetText(BSTR* pbstrText) = 0;
};
#endif

#ifndef TF_INVALID_GUIDATOM
#define TF_INVALID_GUIDATOM static_cast<TfGuidAtom>(0)
#endif

#ifndef TF_LBI_DESC_MAXLEN
#define TF_LBI_DESC_MAXLEN 32
#endif

#ifndef TF_LBI_STYLE_BTN_BUTTON
#define TF_LBI_STYLE_BTN_BUTTON 0x00000002
#endif

#ifndef TF_LBI_STYLE_SHOWNINTRAY
#define TF_LBI_STYLE_SHOWNINTRAY 0x00000001
#endif

#ifndef TF_LBI_TEXT
#define TF_LBI_TEXT 0x00000001
#endif

#ifndef TF_LBI_ICON
#define TF_LBI_ICON 0x00000002
#endif

#ifndef TF_LBI_TOOLTIP
#define TF_LBI_TOOLTIP 0x00000004
#endif

#ifndef TF_ES_ASYNCDONTCARE
#define TF_ES_ASYNCDONTCARE 0x0
#endif

#ifndef TF_ES_SYNC
#define TF_ES_SYNC 0x1
#endif

#ifndef TF_ES_READWRITE
#define TF_ES_READWRITE 0x6
#endif

#ifndef TF_ES_READ
#define TF_ES_READ 0x2
#endif

#ifndef TF_INVALID_COOKIE
#define TF_INVALID_COOKIE static_cast<DWORD>(-1)
#endif

#ifndef TF_INVALID_EDIT_COOKIE
#define TF_INVALID_EDIT_COOKIE 0
#endif

#ifndef TF_CLIENTID_NULL
#define TF_CLIENTID_NULL 0
#endif

#ifndef TF_PROFILETYPE_INPUTPROCESSOR
#define TF_PROFILETYPE_INPUTPROCESSOR 0x00000001
#endif

#ifndef TF_LBI_CLK_LEFT
#define TF_LBI_CLK_LEFT 2
#endif

#ifndef TF_LBI_CLK_RIGHT
#define TF_LBI_CLK_RIGHT 1
#endif
