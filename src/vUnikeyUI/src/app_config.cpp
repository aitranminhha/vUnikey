#include "app_config.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shlobj.h>

#include <fstream>
#include <sstream>

namespace vunikey::ui {

namespace {

constexpr const wchar_t* kRunRegPath = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr const wchar_t* kRunValueName = L"vUnikey";

bool IsDirectoryWritable(const std::wstring& dir) {
    const std::wstring probe = dir + L"\\.vunikey_write_test";
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    CloseHandle(h);
    return true;
}

std::wstring GetAppDataConfigDir() {
    wchar_t path[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path))) {
        std::wstring dir = std::wstring(path) + L"\\vUnikey";
        CreateDirectoryW(dir.c_str(), nullptr);
        return dir;
    }
    return GetExeDirectory();
}

int ReadInt(const std::wstring& file, const wchar_t* section, const wchar_t* key, int defaultVal) {
    return static_cast<int>(GetPrivateProfileIntW(section, key, defaultVal, file.c_str()));
}

void WriteInt(const std::wstring& file, const wchar_t* section, const wchar_t* key, int val) {
    const std::wstring s = std::to_wstring(val);
    WritePrivateProfileStringW(section, key, s.c_str(), file.c_str());
}

std::wstring ReadStr(const std::wstring& file, const wchar_t* section, const wchar_t* key, const wchar_t* defVal) {
    wchar_t buf[1024]{};
    GetPrivateProfileStringW(section, key, defVal, buf, static_cast<DWORD>(std::size(buf)), file.c_str());
    return buf;
}

std::string SerializePerApp(const std::unordered_map<std::string, bool>& map) {
    std::string out;
    for (const auto& [exe, mode] : map) {
        if (!out.empty()) {
            out.push_back(';');
        }
        out += exe;
        out.push_back('=');
        out.push_back(mode ? '1' : '0');
    }
    return out;
}

std::unordered_map<std::string, bool> ParsePerApp(const std::string& raw) {
    std::unordered_map<std::string, bool> out;
    std::size_t pos = 0;
    while (pos < raw.size()) {
        const std::size_t semi = raw.find(';', pos);
        const std::string item = raw.substr(pos, semi == std::string::npos ? std::string::npos : semi - pos);
        const std::size_t eq = item.find('=');
        if (eq != std::string::npos && eq > 0 && eq + 1 < item.size()) {
            out[item.substr(0, eq)] = (item[eq + 1] == '1');
        }
        if (semi == std::string::npos) {
            break;
        }
        pos = semi + 1;
    }
    return out;
}

std::string SerializeExcluded(const std::unordered_set<std::string>& set) {
    std::string out;
    for (const auto& exe : set) {
        if (exe.empty()) continue;
        if (!out.empty()) out.push_back(';');
        out += exe;
    }
    return out;
}

std::unordered_set<std::string> ParseExcluded(const std::string& raw) {
    std::unordered_set<std::string> out;
    std::size_t pos = 0;
    while (pos < raw.size()) {
        const std::size_t semi = raw.find(';', pos);
        std::string item = raw.substr(pos, semi == std::string::npos ? std::string::npos : semi - pos);
        if (!item.empty()) {
            out.insert(std::move(item));
        }
        if (semi == std::string::npos) break;
        pos = semi + 1;
    }
    return out;
}

} // namespace

std::wstring Utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) {
        return {};
    }
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), w.data(), n);
    return w;
}

std::string WideToUtf8(const std::wstring& wide) {
    if (wide.empty()) {
        return {};
    }
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (n <= 0) {
        return {};
    }
    std::string s(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring GetExeDirectory() {
    wchar_t buf[MAX_PATH * 2]{};
    const DWORD len = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (len == 0) {
        return L".";
    }
    std::wstring path(buf, len);
    const std::size_t slash = path.find_last_of(L"\\/");
    return (slash == std::wstring::npos) ? L"." : path.substr(0, slash);
}

std::wstring GetConfigFilePath() {
    const std::wstring exeDir = GetExeDirectory();
    if (IsDirectoryWritable(exeDir)) {
        return exeDir + L"\\vUnikey.ini";
    }
    return GetAppDataConfigDir() + L"\\vUnikey.ini";
}

std::string GetDefaultMacroFilePathUtf8() {
    const std::wstring iniPath = GetConfigFilePath();
    const std::size_t slash = iniPath.find_last_of(L"\\/");
    const std::wstring dir = (slash == std::wstring::npos) ? L"." : iniPath.substr(0, slash);
    return WideToUtf8(dir + L"\\macros.txt");
}

void EnsureDefaultMacroFileExists(const std::string& utf8Path) {
    const std::wstring widePath = Utf8ToWide(utf8Path);
    if (widePath.empty()) {
        return;
    }
    if (GetFileAttributesW(widePath.c_str()) != INVALID_FILE_ATTRIBUTES) {
        return;
    }
    std::ofstream ofs(widePath.c_str(), std::ios::binary);
    if (ofs.is_open()) {
        const char* sample =
            ";vUnikey Macro File (UTF-8, UniKey-compatible)\n"
            ";Cú pháp: tu_tat:tu_day_du (hỗ trợ tự giữ kiểu chữ ko/Ko/KO)\n"
            "ko:không\n"
            "dc:được\n"
            ";vn:Việt Nam\n";
        ofs << sample;
    }
}

vunikey::hook::AppSettings LoadSettingsFromPath(const std::wstring& file) {
    vunikey::hook::AppSettings s{};

    s.vietnameseEnabled         = ReadInt(file, L"General", L"VietnameseEnabled", 1) != 0;
    s.switchHotkey              = (ReadInt(file, L"General", L"SwitchHotkey", 0) == 1)
                                    ? vunikey::hook::SwitchHotkey::AltZ
                                    : vunikey::hook::SwitchHotkey::CtrlShift;
    s.uiLanguage                = (ReadInt(file, L"General", L"UiLanguage", 0) == 1)
                                    ? vunikey::hook::UiLanguage::English
                                    : vunikey::hook::UiLanguage::Vietnamese;
    s.smartSwitchPerApp         = ReadInt(file, L"General", L"SmartSwitchPerApp", 0) != 0;
    s.restoreRawOnShift         = ReadInt(file, L"General", L"RestoreRawOnShift", 0) != 0;
    s.chromeAddressBarFix       = ReadInt(file, L"General", L"ChromeAddressBarFix", 1) != 0;
    s.protectPasswordFields     = ReadInt(file, L"General", L"ProtectPasswordFields", 1) != 0;
    s.autoBypassFullscreenGames = ReadInt(file, L"General", L"AutoBypassFullscreenGames", 1) != 0;
    s.legacyGraphicsCompat      = ReadInt(file, L"General", L"LegacyGraphicsCompat", 0) != 0;
    s.autoStart                 = GetAutoStartEnabled();

    const int im = ReadInt(file, L"Engine", L"InputMethod", 0);
    if (im == 1)      s.engine.inputMethod = vunikey::InputMethod::VNI;
    else if (im == 2) s.engine.inputMethod = vunikey::InputMethod::VIQR;
    else              s.engine.inputMethod = vunikey::InputMethod::Telex;

    const int enc = ReadInt(file, L"Engine", L"Encoding", 0);
    if (enc == 1)      s.engine.encoding = vunikey::Encoding::UnicodeNFD;
    else if (enc == 2) s.engine.encoding = vunikey::Encoding::TCVN3;
    else if (enc == 3) s.engine.encoding = vunikey::Encoding::VNIWindows;
    else               s.engine.encoding = vunikey::Encoding::UnicodeNFC;

    s.engine.toneStyle         = (ReadInt(file, L"Engine", L"ToneStyle", 1) == 0)
                                   ? vunikey::ToneStyle::Old
                                   : vunikey::ToneStyle::New;
    s.engine.freeTonePlacement = ReadInt(file, L"Engine", L"FreeTonePlacement", 1) != 0;
    s.engine.spellCheck        = ReadInt(file, L"Engine", L"SpellCheck", 1) != 0;
    s.engine.autoRestore       = ReadInt(file, L"Engine", L"AutoRestore", 1) != 0;
    s.engine.macroEnabled      = ReadInt(file, L"Engine", L"MacroEnabled", 1) != 0;
    s.engine.extendedTelexW    = ReadInt(file, L"Engine", L"ExtendedTelexW", 1) != 0;

    const std::wstring defaultMacroW = Utf8ToWide(GetDefaultMacroFilePathUtf8());
    s.macroFilePath = WideToUtf8(ReadStr(file, L"Engine", L"MacroFilePath", defaultMacroW.c_str()));
    EnsureDefaultMacroFileExists(s.macroFilePath);

    const std::string perAppRaw = WideToUtf8(ReadStr(file, L"SmartSwitch", L"PerApp", L""));
    s.perAppMode = ParsePerApp(perAppRaw);
    const std::string excludedRaw = WideToUtf8(ReadStr(file, L"SmartSwitch", L"Excluded", L""));
    s.excludedApps = ParseExcluded(excludedRaw);

    // GĐ 7: Cầu nối NAHA AI Brains (mặc định TẮT, Local-only BẬT, Privacy Guard BẬT)
    s.aiBridge.enabled            = ReadInt(file, L"NAHA_AI", L"Enabled", 0) != 0;
    s.aiBridge.localOnly          = ReadInt(file, L"NAHA_AI", L"LocalOnly", 1) != 0;
    s.aiBridge.blockSensitiveApps = ReadInt(file, L"NAHA_AI", L"BlockSensitive", 1) != 0;
    const std::wstring defaultPipeW = Utf8ToWide(vunikey::ai::kDefaultPipeName);
    s.aiBridge.pipeName = WideToUtf8(ReadStr(file, L"NAHA_AI", L"PipeName", defaultPipeW.c_str()));
    if (s.aiBridge.pipeName.empty()) {
        s.aiBridge.pipeName = vunikey::ai::kDefaultPipeName;
    }
    return s;
}

vunikey::hook::AppSettings LoadSettings() {
    return LoadSettingsFromPath(GetConfigFilePath());
}

bool SaveSettingsToPath(const vunikey::hook::AppSettings& s, const std::wstring& file, bool updateAutoStartReg) {
    WriteInt(file, L"General", L"VietnameseEnabled", s.vietnameseEnabled ? 1 : 0);
    WriteInt(file, L"General", L"SwitchHotkey", static_cast<int>(s.switchHotkey));
    WriteInt(file, L"General", L"UiLanguage", static_cast<int>(s.uiLanguage));
    WriteInt(file, L"General", L"SmartSwitchPerApp", s.smartSwitchPerApp ? 1 : 0);
    WriteInt(file, L"General", L"RestoreRawOnShift", s.restoreRawOnShift ? 1 : 0);
    WriteInt(file, L"General", L"ChromeAddressBarFix", s.chromeAddressBarFix ? 1 : 0);
    WriteInt(file, L"General", L"ProtectPasswordFields", s.protectPasswordFields ? 1 : 0);
    WriteInt(file, L"General", L"AutoBypassFullscreenGames", s.autoBypassFullscreenGames ? 1 : 0);
    WriteInt(file, L"General", L"LegacyGraphicsCompat", s.legacyGraphicsCompat ? 1 : 0);

    WriteInt(file, L"Engine", L"InputMethod", static_cast<int>(s.engine.inputMethod));
    WriteInt(file, L"Engine", L"Encoding", static_cast<int>(s.engine.encoding));
    WriteInt(file, L"Engine", L"ToneStyle", s.engine.toneStyle == vunikey::ToneStyle::Old ? 0 : 1);
    WriteInt(file, L"Engine", L"FreeTonePlacement", s.engine.freeTonePlacement ? 1 : 0);
    WriteInt(file, L"Engine", L"SpellCheck", s.engine.spellCheck ? 1 : 0);
    WriteInt(file, L"Engine", L"AutoRestore", s.engine.autoRestore ? 1 : 0);
    WriteInt(file, L"Engine", L"MacroEnabled", s.engine.macroEnabled ? 1 : 0);
    WriteInt(file, L"Engine", L"ExtendedTelexW", s.engine.extendedTelexW ? 1 : 0);

    WritePrivateProfileStringW(L"Engine", L"MacroFilePath", Utf8ToWide(s.macroFilePath).c_str(), file.c_str());
    WritePrivateProfileStringW(L"SmartSwitch", L"PerApp", Utf8ToWide(SerializePerApp(s.perAppMode)).c_str(), file.c_str());
    WritePrivateProfileStringW(L"SmartSwitch", L"Excluded", Utf8ToWide(SerializeExcluded(s.excludedApps)).c_str(), file.c_str());

    WriteInt(file, L"NAHA_AI", L"Enabled", s.aiBridge.enabled ? 1 : 0);
    WriteInt(file, L"NAHA_AI", L"LocalOnly", s.aiBridge.localOnly ? 1 : 0);
    WriteInt(file, L"NAHA_AI", L"BlockSensitive", s.aiBridge.blockSensitiveApps ? 1 : 0);
    WritePrivateProfileStringW(L"NAHA_AI", L"PipeName", Utf8ToWide(s.aiBridge.pipeName).c_str(), file.c_str());

    if (updateAutoStartReg) {
        SetAutoStartEnabled(s.autoStart);
    }
    return true;
}

bool SaveSettings(const vunikey::hook::AppSettings& s) {
    return SaveSettingsToPath(s, GetConfigFilePath(), true);
}

bool GetAutoStartEnabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    wchar_t buf[MAX_PATH * 2]{};
    DWORD size = sizeof(buf);
    DWORD type = 0;
    const LONG res = RegQueryValueExW(key, kRunValueName, nullptr, &type, reinterpret_cast<BYTE*>(buf), &size);
    RegCloseKey(key);
    return res == ERROR_SUCCESS && type == REG_SZ && size > sizeof(wchar_t);
}

bool SetAutoStartEnabled(bool enabled) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegPath, 0, KEY_WRITE, &key) != ERROR_SUCCESS) {
        return false;
    }
    LONG res = ERROR_SUCCESS;
    if (enabled) {
        wchar_t exePath[MAX_PATH * 2]{};
        const DWORD len = GetModuleFileNameW(nullptr, exePath, static_cast<DWORD>(std::size(exePath)));
        if (len > 0) {
            const std::wstring quoted = L"\"" + std::wstring(exePath, len) + L"\"";
            res = RegSetValueExW(
                key, kRunValueName, 0, REG_SZ,
                reinterpret_cast<const BYTE*>(quoted.c_str()),
                static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t)));
        }
    } else {
        res = RegDeleteValueW(key, kRunValueName);
        if (res == ERROR_FILE_NOT_FOUND) {
            res = ERROR_SUCCESS;
        }
    }
    RegCloseKey(key);
    return res == ERROR_SUCCESS;
}

} // namespace vunikey::ui
