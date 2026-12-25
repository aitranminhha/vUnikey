#pragma once

#include "vunikey/hook/app_settings.hpp"

#include <string>

namespace vunikey::ui {

// Lấy đường dẫn thư mục chứa vUnikey.exe (UTF-16)
std::wstring GetExeDirectory();

// Xác định đường dẫn vUnikey.ini (ưu tiên cạnh .exe cho chế độ Portable; fallback %APPDATA%\vUnikey\)
std::wstring GetConfigFilePath();

// Xác định đường dẫn mặc định cho macros.txt (UTF-8)
std::string GetDefaultMacroFilePathUtf8();

// Đảm bảo file macros.txt mẫu tồn tại nếu chưa có
void EnsureDefaultMacroFileExists(const std::string& utf8Path);

// Nạp / lưu toàn bộ cấu hình (vUnikey.ini hoặc file sao lưu riêng)
vunikey::hook::AppSettings LoadSettings();
vunikey::hook::AppSettings LoadSettingsFromPath(const std::wstring& filePath);
bool SaveSettings(const vunikey::hook::AppSettings& settings);
bool SaveSettingsToPath(const vunikey::hook::AppSettings& settings, const std::wstring& filePath, bool updateAutoStartReg);

// Quản lý khởi động cùng Windows (HKCU\Software\Microsoft\Windows\CurrentVersion\Run)
bool GetAutoStartEnabled();
bool SetAutoStartEnabled(bool enabled);

// Chuyển đổi UTF-8 <-> UTF-16 std::wstring cho Win32 API
std::wstring Utf8ToWide(const std::string& utf8);
std::string WideToUtf8(const std::wstring& wide);

} // namespace vunikey::ui
