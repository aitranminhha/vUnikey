#include "vunikey/tsf/guids.hpp"
#include "vunikey/tsf/tsf_compat.hpp"

#include <cstring>
#include <string>

extern HINSTANCE g_hInst;

namespace vunikey::tsf {

namespace {

constexpr const wchar_t* kInprocPrefix = L"CLSID\\";

std::wstring GuidToString(REFGUID guid) {
    wchar_t buf[64]{};
    StringFromGUID2(guid, buf, 64);
    return buf;
}

std::wstring GetDllPath() {
    wchar_t path[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(g_hInst, path, MAX_PATH);
    return (len > 0) ? std::wstring(path, len) : std::wstring{};
}

bool RegisterComClass() {
    const std::wstring clsidStr = GuidToString(CLSID_VUnikeyTextService);
    const std::wstring dllPath = GetDllPath();
    if (clsidStr.empty() || dllPath.empty()) {
        return false;
    }

    const std::wstring keyPath = std::wstring(kInprocPrefix) + clsidStr;
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(HKEY_CLASSES_ROOT, keyPath.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &hKey, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    RegSetValueExW(hKey, nullptr, 0, REG_SZ,
                   reinterpret_cast<const BYTE*>(kTextServiceDesc),
                   static_cast<DWORD>((std::wcslen(kTextServiceDesc) + 1) * sizeof(wchar_t)));

    HKEY hInproc = nullptr;
    LONG rc = RegCreateKeyExW(hKey, L"InprocServer32", 0, nullptr, 0, KEY_WRITE, nullptr, &hInproc, nullptr);
    if (rc == ERROR_SUCCESS) {
        RegSetValueExW(hInproc, nullptr, 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(dllPath.c_str()),
                       static_cast<DWORD>((dllPath.size() + 1) * sizeof(wchar_t)));
        const wchar_t* model = L"Apartment";
        RegSetValueExW(hInproc, L"ThreadingModel", 0, REG_SZ,
                       reinterpret_cast<const BYTE*>(model),
                       static_cast<DWORD>((std::wcslen(model) + 1) * sizeof(wchar_t)));
        RegCloseKey(hInproc);
    }
    RegCloseKey(hKey);
    return rc == ERROR_SUCCESS;
}

void UnregisterComClass() {
    const std::wstring clsidStr = GuidToString(CLSID_VUnikeyTextService);
    const std::wstring keyPath = std::wstring(kInprocPrefix) + clsidStr;
    RegDeleteKeyW(HKEY_CLASSES_ROOT, (keyPath + L"\\InprocServer32").c_str());
    RegDeleteKeyW(HKEY_CLASSES_ROOT, keyPath.c_str());
}

const GUID* const kRegisteredCategories[] = {
    &GUID_TFCAT_TIP_KEYBOARD,
    &GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,
    &VUNIKEY_TFCAT_TIPCAP_SECUREMODE,
    &VUNIKEY_TFCAT_TIPCAP_UIELEMENTENABLED,
    &VUNIKEY_TFCAT_TIPCAP_INPUTMODECOMPARTMENT,
    &VUNIKEY_TFCAT_TIPCAP_COMLESS,
    &VUNIKEY_TFCAT_TIPCAP_IMMERSIVESUPPORT,
    &VUNIKEY_TFCAT_TIPCAP_SYSTRAYSUPPORT,
};

HRESULT RegisterTsfProfile() {
    ITfInputProcessorProfileMgr* mgr = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&mgr));
    if (FAILED(hr) || !mgr) {
        return FAILED(hr) ? hr : E_FAIL;
    }

    const std::wstring dllPath = GetDllPath();
    hr = mgr->RegisterProfile(
        CLSID_VUnikeyTextService,
        kVietnameseLangId,
        GUID_VUnikeyProfile,
        kTextServiceDesc,
        static_cast<ULONG>(std::wcslen(kTextServiceDesc)),
        dllPath.c_str(),
        static_cast<ULONG>(dllPath.size()),
        0,
        nullptr,
        0,
        TRUE,
        0);
    mgr->Release();
    if (FAILED(hr)) {
        return hr;
    }

    ITfCategoryMgr* catMgr = nullptr;
    hr = CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                          IID_ITfCategoryMgr, reinterpret_cast<void**>(&catMgr));
    if (SUCCEEDED(hr) && catMgr) {
        for (const GUID* cat : kRegisteredCategories) {
            catMgr->RegisterCategory(CLSID_VUnikeyTextService, *cat, CLSID_VUnikeyTextService);
        }
        catMgr->Release();
    }
    return S_OK;
}

void UnregisterTsfProfile() {
    ITfCategoryMgr* catMgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfCategoryMgr, reinterpret_cast<void**>(&catMgr))) && catMgr) {
        for (const GUID* cat : kRegisteredCategories) {
            catMgr->UnregisterCategory(CLSID_VUnikeyTextService, *cat, CLSID_VUnikeyTextService);
        }
        catMgr->Release();
    }

    ITfInputProcessorProfileMgr* mgr = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_TF_InputProcessorProfiles, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_ITfInputProcessorProfileMgr, reinterpret_cast<void**>(&mgr))) && mgr) {
        mgr->UnregisterProfile(CLSID_VUnikeyTextService, kVietnameseLangId, GUID_VUnikeyProfile, 0);
        mgr->Release();
    }
}

void NotifyWindowsInputList(bool install) {
    // Enable/disable profile immediately in Windows 10/11 Win+Space switcher via input.dll
    HMODULE hInput = LoadLibraryW(L"input.dll");
    if (!hInput) {
        return;
    }
    using InstallLayoutOrTipFn = BOOL(WINAPI*)(LPCWSTR psz, DWORD dwFlags);
    auto fn = reinterpret_cast<InstallLayoutOrTipFn>(
        reinterpret_cast<void*>(GetProcAddress(hInput, "InstallLayoutOrTip")));
    if (fn) {
        // Format: "<LANGID_HEX>:<CLSID><GUID_PROFILE>"
        // 042A:{05846c72-a00b-4c40-a2d1-c02d9880f09c}{b8da8bb7-2c59-4b43-85ac-1bb39667c759}
        const std::wstring tipId = L"042a:" + GuidToString(CLSID_VUnikeyTextService) + GuidToString(GUID_VUnikeyProfile);
        constexpr DWORD kIlotUninstall = 0x00000001;
        fn(tipId.c_str(), install ? 0 : kIlotUninstall);
    }
    FreeLibrary(hInput);
}

} // namespace

} // namespace vunikey::tsf

STDAPI DllRegisterServer() {
    if (!vunikey::tsf::RegisterComClass()) {
        return E_FAIL;
    }
    const HRESULT hr = vunikey::tsf::RegisterTsfProfile();
    if (FAILED(hr)) {
        vunikey::tsf::UnregisterComClass();
        return hr;
    }
    vunikey::tsf::NotifyWindowsInputList(true);
    return S_OK;
}

STDAPI DllUnregisterServer() {
    vunikey::tsf::NotifyWindowsInputList(false);
    vunikey::tsf::UnregisterTsfProfile();
    vunikey::tsf::UnregisterComClass();
    return S_OK;
}
