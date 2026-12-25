#pragma once

#include <string>
#include <string_view>

namespace vunikey::hook {

// Lấy tên file .exe của cửa sổ đang active dạng chữ thường UTF-8 (vd: "chrome.exe")
std::string GetActiveProcessNameLower();

// Kiểm tra tiến trình có thuộc nhóm trình duyệt có thanh địa chỉ autocomplete không
bool IsBrowserProcess(std::string_view exeNameLower) noexcept;

// Kiểm tra control đang focus có mang cờ ES_PASSWORD hay không (cực nhanh, không block hook)
bool IsFocusedControlPassword() noexcept;

} // namespace vunikey::hook
