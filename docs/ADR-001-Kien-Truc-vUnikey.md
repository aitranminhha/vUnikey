# ADR-001: Quyết Định Kiến Trúc Cốt Lõi Dự Án vUnikey

- **Ngày quyết định:** 2026-12-23
- **Trạng thái:** Đã chốt (Accepted)
- **Phạm vi:** Phiên bản v1.0 → v1.x

## 1. Bối cảnh

Dự án **vUnikey** hướng tới xây dựng bộ gõ tiếng Việt chạy trên Windows 10/11 với yêu cầu:
- Tốc độ nhanh, gọn nhẹ, thân thiện với thói quen người dùng UniKey/VietKey.
- Hỗ trợ đa bảng mã (Unicode dựng sẵn, Unicode tổ hợp, TCVN3, VNI Windows) và đa kiểu gõ (Telex, VNI, VIQR).
- Giải quyết triệt để lỗi nhảy chữ trên trình duyệt (Chrome/Edge) bằng công nghệ hiện đại TSF.
- Sẵn sàng mở rộng sang gợi ý thông minh bằng AI (NAHA AI Brains) mà không ảnh hưởng độ trễ gõ phím.

## 2. Các Quyết Định Đã Chốt

### QĐ-1: Kiến trúc Dual-Backend (`WH_KEYBOARD_LL` + `TSF`) dùng chung `vUnikeyCore`
- **Vấn đề:** TSF yêu cầu COM DLL (`x64` và `x86`) đăng ký vào Registry và đặt trong thư mục có quyền `ALL APPLICATION PACKAGES`, không thể chạy thuần kiểu 1 file `.exe` Portable.
- **Quyết định:** Thiết kế lớp trừu tượng giữa `vUnikeyCore` và Windows:
  - **Giai đoạn 2 (MVP Portable):** Triển khai `vUnikeyHook` (`WH_KEYBOARD_LL` + `SendInput` + `SetWinEventHook`) để phát hành nhanh 1 file `.exe` duy nhất, thu thập phản hồi thực tế.
  - **Giai đoạn 3 (Standard/TSF):** Triển khai `vUnikeyTSF` (`ITfTextInputProcessorEx` COM DLL `x64`/`x86`) dùng chung 100% lõi `vUnikeyCore`, gạch chân chuỗi composition trực tiếp, loại bỏ lỗi nhảy chữ trên Chrome/Edge/Office.
- **Ràng buộc:** Không bao giờ cho phép `vUnikeyHook` và `vUnikeyTSF` cùng xử lý đồng thời một phím bấm (tránh lặp đôi ký tự).

### QĐ-2: Ngôn ngữ lõi `vUnikeyCore` — C++17 / C++20 thuần
- **Quyết định:** Sử dụng C++17/20, tuyệt đối **không** `#include <windows.h>` trong `vUnikeyCore`.
- **Lý do:**
  - Tích hợp thẳng với COM/TSF (`vUnikeyTSF`) và Win32 (`vUnikeyHook`, `vUnikeyUI`) mà không phát sinh chi phí cầu nối FFI.
  - Dễ biên dịch và chạy Unit Test tự động trên mọi nền tảng (Windows, Linux CI).

### QĐ-3: Giao diện `vUnikeyUI` — Win32 Dialog thuần
- **Quyết định:** Sử dụng Win32 API Dialog thuần + System Tray icon hỗ trợ Per-Monitor DPI v2.
- **Lý do:** Dung lượng nhỏ (< 2 MB khi static link `/MT`), mở tức thì, tiêu thụ RAM tối thiểu, không kéo theo runtime lớn như WinUI 3 / Electron.

### QĐ-4: Phạm vi kiểu gõ & bảng mã ngay từ v1.0
- **Kiểu gõ:** Telex (chuẩn & tự do), VNI, VIQR.
- **Quy tắc đặt dấu:** Cho phép chọn Kiểu cũ (`òa, óa, úy`) hoặc Kiểu mới (`oà, oá, uý`).
- **Bảng mã:** Unicode dựng sẵn (NFC), Unicode tổ hợp (NFD), TCVN3 (ABC / `.VnTime` + lưu ý chữ hoa `.VnTimeH`), VNI Windows (`VNI-Times`).
- **Chính tả & khôi phục từ:** Tùy chọn bật/tắt kiểm tra chính tả thông minh và tự động trả về từ gốc nếu không hợp lệ tiếng Việt (ví dụ: `windows`).

### QĐ-5: Mô hình phát hành & Code Signing — Mã nguồn mở (SignPath)
- **Quyết định:** Phát triển dưới dạng mã nguồn mở (Open Source) và thiết lập quy trình ký số tự động thông qua SignPath.io (kết hợp GitHub Actions build tái lập).
- **Lợi ích:** Ký số hợp lệ cho cả `vUnikey.exe` lẫn `vUnikeyTSF64.dll`/`vUnikeyTSF32.dll`, đáp ứng điều kiện bật `uiAccess="true"` (gõ vào ứng dụng Admin) và giảm thiểu cảnh báo giả từ Windows Defender / SmartScreen.

## 3. Hệ Quả & Việc Cần Theo Dõi
- Mọi module phải giữ biên dịch sạch cho cả **x64** và **x86** (đặc biệt `vUnikeyCore` và `vUnikeyTSF`).
- Bộ cài đặt ở GĐ 6 cần hỗ trợ cả gói cài đặt TSF (Inno Setup/WiX) lẫn gói Portable `.zip`.
