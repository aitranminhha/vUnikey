# vUnikeyUI (Giao Diện Win32 Dialog & System Tray — Giai đoạn 2 & 4)

Xây dựng bằng **Win32 API Dialog thuần** (siêu nhẹ, mở tức thì, đúng tinh thần UniKey):
- Biểu tượng System Tray `V` đỏ / `E` xanh hỗ trợ **Per-Monitor DPI v2** và Light/Dark Taskbar.
- Single-Instance Mutex + xử lý message `TaskbarCreated`.
- Hộp thoại cấu hình chính, Quản lý Gõ tắt (Macro, tương thích import `.txt` từ UniKey), và Chuyển mã Clipboard (`Unicode NFC <-> NFD <-> TCVN3 <-> VNI Windows`).
- Đồng bộ cấu hình & trạng thái V/E với `vUnikeyHook` và `vUnikeyTSF` qua Shared Memory / IPC.
