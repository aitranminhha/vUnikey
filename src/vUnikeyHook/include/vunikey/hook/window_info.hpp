#pragma once

#include <string>
#include <string_view>

namespace vunikey::hook {

// Lấy tên file .exe của cửa sổ đang active dạng chữ thường UTF-8 (vd: "chrome.exe")
std::string GetActiveProcessNameLower();

// Lấy tiêu đề cửa sổ đang active dạng UTF-8 để kiểm tra lọc quyền riêng tư AI (ẩn danh / ngân hàng)
std::string GetActiveWindowTitleUtf8();

// Kiểm tra tiến trình có thuộc nhóm trình duyệt có thanh địa chỉ autocomplete không
bool IsBrowserProcess(std::string_view exeNameLower) noexcept;

// Kiểm tra tiến trình Microsoft Excel (xử lý gõ thẳng vào ô chưa F2)
bool IsExcelProcess(std::string_view exeNameLower) noexcept;

// Kiểm tra tiến trình phần mềm đồ họa / CAD cũ hay dùng font .VnTime / VNI-Times
bool IsLegacyGraphicsProcess(std::string_view exeNameLower) noexcept;

// Kiểm tra hệ thống có đang chạy ứng dụng / game Direct3D toàn màn hình hay không (P5-06)
bool IsFullscreenAppActive(std::string_view activeExeLower) noexcept;

// Luồng nền UI Automation cập nhật trạng thái ô mật khẩu trên trình duyệt/Electron/UWP (không chặn hook)
void StartPasswordMonitor() noexcept;
void StopPasswordMonitor() noexcept;
void NotifyFocusChangedForPasswordCheck() noexcept;

// Kiểm tra control đang focus có phải ô mật khẩu không (ES_PASSWORD + UI Automation IsPassword)
bool IsFocusedControlPassword() noexcept;

} // namespace vunikey::hook
