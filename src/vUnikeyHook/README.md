# vUnikeyHook (Backend Portable — Giai đoạn 2)

Module giao tiếp hệ điều hành Windows theo mô hình hook bàn phím toàn cục để chạy **1 file `.exe` Portable** không cần cài đặt:
- `WH_KEYBOARD_LL`: Bắt phím tốc độ cao (< 1 ms), gắn tag `dwExtraInfo` để tránh tự bắt phím do chính `vUnikey` phát ra.
- `WH_MOUSE_LL` + `SetWinEventHook`: Phát hiện click chuột / đổi cửa sổ / đổi focus để gọi `Engine::Reset()`.
- `SendInput` (batching + hàng đợi): Phát `VK_BACK` + `KEYEVENTF_UNICODE` (hoặc byte ANSI cho TCVN3/VNI Windows).
- Xử lý đặc thù Chrome/Edge omnibox autocomplete, phím tắt chuyển `V`/`E` (`Ctrl+Shift`, `Alt+Z`), và ô mật khẩu (`ES_PASSWORD` / UIA).
