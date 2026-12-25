# Thiết Kế Giao Diện & Tài Nguyên UI/UX (`vUnikeyUI`)

## 1. Triết Lý Thiết Kế
- **Win32 Dialog thuần:** Mở tức thì (< 30 ms), tiêu thụ cực ít RAM, dung lượng thực thi nhỏ gọn (< 2 MB khi link tĩnh `/MT`).
- **Thân thiện với người dùng UniKey/VietKey:** Bố cục rõ ràng, có thể thao tác hoàn toàn bằng bàn phím (Tab/Enter/Esc).
- **Hỗ trợ DPI & Dark/Light Mode:** Khai báo `PerMonitorV2` DPI awareness, sắc nét trên màn hình `100%`, `125%`, `150%`, `175%`, `200%`.

## 2. Biểu Tượng Khay Hệ Thống (System Tray)
- **`V` đỏ** — Chế độ gõ tiếng Việt.
- **`E` xanh** — Chế độ gõ tiếng Anh.
- Bộ kích thước icon `.ico` cần chuẩn bị trong thư mục `05_Thiet_Ke_UI_UX/`:
  - `16x16`, `20x20`, `24x24`, `32x32`, `48x48`, `64x64` (bản cho nền tối & nền sáng Taskbar).
- **Thao tác:**
  - Click trái: chuyển nhanh `V` ↔ `E`.
  - Click phải: Menu nhanh (Kiểu gõ Telex/VNI/VIQR, Bảng mã NFC/NFD/TCVN3/VNI Windows, Chuyển mã Clipboard, Mở rộng/Cài đặt, Gõ tắt, Hướng dẫn, Thoát).
  - Xử lý message `TaskbarCreated` để tự hiển thị lại icon nếu `explorer.exe` khởi động lại.

## 3. Các Hộp Thoại Win32 Chính
1. **Bảng điều khiển chính (Main Settings):**
   - Chọn **Bảng mã** (`Unicode dựng sẵn`, `Unicode tổ hợp`, `TCVN3 (ABC)`, `VNI Windows`).
   - Chọn **Kiểu gõ** (`Telex`, `VNI`, `VIQR`).
   - Chọn **Phím chuyển** (`Ctrl + Shift`, `Alt + Z`).
   - Tùy chọn mở rộng: Bỏ dấu kiểu mới (`oà, uý`), Bật kiểm tra chính tả, Tự động khôi phục từ sai, Cho phép gõ tắt, Nhớ trạng thái V/E theo từng ứng dụng (Smart Switch), Khởi động cùng Windows, Chế độ Backend (`TSF` / `Portable Hook`).
2. **Hộp thoại Quản lý Gõ tắt (Macro Editor):**
   - Danh sách cặp `Từ tắt → Từ thay thế`, Thêm/Sửa/Xóa, Import/Export file `.txt` (tương thích định dạng UniKey).
3. **Hộp thoại Công cụ Chuyển mã (Clipboard Converter):**
   - Chọn Nguồn / Đích (`NFC`, `NFD`, `TCVN3`, `VNI Windows`), tùy chọn chuyển HOA/thường, bỏ dấu, nút **Chuyển mã** (phím tắt toàn cục `Ctrl + Shift + F6`).
