# vUnikeyTSF (Backend Hiện Đại TSF — Giai đoạn 3)

Module **Text Services Framework (TSF)** đóng gói dạng **COM In-Proc Server DLL** cho cả:
- `vUnikeyTSF64.dll` (ứng dụng 64-bit)
- `vUnikeyTSF32.dll` (ứng dụng 32-bit chạy trên WOW64)

Dùng chung **100%** lõi `vUnikeyCore`. Quản lý trực tiếp chuỗi composition gạch chân qua `ITfEditSession` và `ITfContextComposition` — không cần gửi phím `Backspace`, giải quyết triệt để lỗi nhảy chữ trên Chrome/Edge/Office.

**Lưu ý khi triển khai:**
- Đặt trong `C:\Program Files\vUnikey\` và cấp quyền `RX` cho `ALL APPLICATION PACKAGES`.
- Ký số qua SignPath để hỗ trợ UWP / Sandbox / `UIAccess`.
