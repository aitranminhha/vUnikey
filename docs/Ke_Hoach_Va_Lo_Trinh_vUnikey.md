# Kế Hoạch & Lộ Trình Triển Khai vUnikey (Đã Chốt Kiến Trúc)

> Phiên bản cập nhật ngày **2026-12-23** theo 5 quyết định đã chốt trong `ADR-001-Kien-Truc-vUnikey.md`.
> Bảng theo dõi tiến độ **tự động** nằm tại Google Sheet **`vUnikey_Bang_Theo_Doi_Tien_Do`** trong thư mục `00_Quan_Ly_Du_An/`.

## Tóm Tắt 5 Quyết Định Kiến Trúc
1. **Dual-Backend:** Dùng chung 100% lõi `vUnikeyCore` — GĐ 2 ra nhanh Portable (`WH_KEYBOARD_LL`), GĐ 3 triển khai `vUnikeyTSF` (COM DLL `x64` + `x86`).
2. **Ngôn ngữ lõi:** **C++17/20 thuần** (không `#include <windows.h>` trong `vUnikeyCore`).
3. **Giao diện (`vUnikeyUI`):** **Win32 Dialog thuần** + System Tray `V` đỏ / `E` xanh (Per-Monitor DPI v2).
4. **Phạm vi v1.0:** Kiểu gõ **Telex, VNI, VIQR**; quy tắc dấu Cũ/Mới; bỏ dấu tự do; kiểm tra chính tả & tự khôi phục từ gốc; bảng mã **Unicode NFC, Unicode NFD, TCVN3 (`.VnTime` / `.VnTimeH`), VNI Windows (`VNI-Times`)**.
5. **Phát hành & Ký số:** **Mã nguồn mở (Open Source)** kết hợp **SignPath.io** để ký số hợp lệ, hỗ trợ `uiAccess="true"` và hạn chế báo nhầm từ antivirus.

## 8 Giai Đoạn Triển Khai (55 Hạng Mục)
- **GĐ 0 — Thiết kế & Nền tảng** (`P0-01`..`P0-05`): ADR-001, hợp đồng API C++20, CMake (`x64`/`x86`/Linux CI), GitHub Actions, quy chuẩn bảo mật Zero Keylogging.
- **GĐ 1 — Lõi xử lý tiếng Việt `vUnikeyCore`** (`P1-01`..`P1-11`): Syllable UTF-32, Telex, VNI, **VIQR**, bỏ dấu tự do, dấu cũ/mới, Backspace, kiểm tra chính tả & khôi phục từ, chuyển mã **NFC ↔ NFD ↔ TCVN3 ↔ VNI Windows**, Macro, và > 1.000 Unit Test + Fuzz.
- **GĐ 2 — Bản MVP Portable** (`P2-01`..`P2-08`): `WH_KEYBOARD_LL`, `WH_MOUSE_LL`, `SetWinEventHook`, `SendInput`, phím tắt `Ctrl+Shift`/`Alt+Z`, System Tray V/E, cấu hình INI/Registry, xuất file Portable `.exe` `/MT`.
- **GĐ 3 — Bộ máy TSF hiện đại `vUnikeyTSF`** (`P3-01`..`P3-08`): COM DLL `x64`+`x86`, đăng ký Profile/ACL, `ITfKeyEventSink`, gạch chân composition trực tiếp (0 Backspace), đồng bộ Shared Memory, Language Bar, fallback an toàn, kiểm thử ổn định 48h.
- **GĐ 4 — Tính năng nâng cao & Win32 UI** (`P4-01`..`P4-07`): Win32 Dialog cấu hình, quản lý Macro (import `.txt` UniKey), chuyển mã Clipboard (`Ctrl+Shift+F6`), Smart Switch theo ứng dụng, DPI/Dark Mode, chế độ app đồ họa/kế toán cũ, backup cấu hình.
- **GĐ 5 — Xử lý "bẫy" kỹ thuật & QA** (`P5-01`..`P5-07`): Autocomplete Chrome/Edge, Admin/UIPI (`uiAccess="true"`), bảo vệ ô mật khẩu, Win11 Notepad/Terminal/Electron, Excel, Game/Anti-cheat, thực thi ma trận kiểm thử Win10/Win11.
- **GĐ 6 — Đóng gói, SignPath & Phát hành** (`P6-01`..`P6-06`): Đăng ký SignPath OSS, kiểm tra VirusTotal/Defender False Positive, bộ cài Inno Setup/WiX, bản Portable `.zip` kèm `SHA-256`, Auto-Update opt-in, phát hành Beta → v1.0.0.
- **GĐ 7 — Mở rộng NAHA AI Brains** (`P7-01`..`P7-03`): Kênh IPC bất đồng bộ (Named Pipe), gợi ý ngữ cảnh với tọa độ caret từ TSF `GetTextExt`, chế độ Local-only/Privacy toggle.
