#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <guiddef.h>

namespace vunikey::tsf {

// Brand-new unique GUIDs generated exclusively for vUnikey (never copied from Microsoft samples).
// CLSID_VUnikeyTextService: {05846c72-a00b-4c40-a2d1-c02d9880f09c}
extern "C" const GUID CLSID_VUnikeyTextService;

// GUID_VUnikeyProfile: {b8da8bb7-2c59-4b43-85ac-1bb39667c759}
extern "C" const GUID GUID_VUnikeyProfile;

// GUID_VUnikeyDisplayAttr (underline composition string): {ce8f82a7-1499-4069-95b5-52da3d3a1b23}
extern "C" const GUID GUID_VUnikeyDisplayAttr;

// GUID_VUnikeyLangBarItem (V/E indicator button): {14a3c1f2-4205-484d-95c6-69391ae29f3e}
extern "C" const GUID GUID_VUnikeyLangBarItem;

// GUID_VUnikeyPreservedToggle (Ctrl+Shift / Alt+Z preserved key): {3273cf77-0dc5-4104-ac04-60c82a3c0ffc}
extern "C" const GUID GUID_VUnikeyPreservedToggle;

// Vietnamese (Vietnam) LANGID = 0x042A
inline constexpr LANGID kVietnameseLangId = MAKELANGID(LANG_VIETNAMESE, SUBLANG_DEFAULT);

inline constexpr const wchar_t* kTextServiceDesc   = L"vUnikey - Bo go tieng Viet (TSF)";
inline constexpr const wchar_t* kLangBarTooltipV   = L"vUnikey (TSF): Tiếng Việt (Bấm để đổi sang E)";
inline constexpr const wchar_t* kLangBarTooltipE   = L"vUnikey (TSF): Tiếng Anh (Bấm để đổi sang V)";
inline constexpr const wchar_t* kDisplayAttrDesc   = L"vUnikey Composition Underline";

// Official Microsoft TSF category GUIDs (guarded for MinGW-w64 compatibility)
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_SECUREMODE;
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_UIELEMENTENABLED;
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_INPUTMODECOMPARTMENT;
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_COMLESS;
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_IMMERSIVESUPPORT;
extern "C" const GUID VUNIKEY_TFCAT_TIPCAP_SYSTRAYSUPPORT;

} // namespace vunikey::tsf
