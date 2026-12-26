# Bộ Bài Giới Thiệu Cộng Đồng & Lộ Trình Nộp Lại SignPath Foundation (PA 2)

Tài liệu này phục vụ trực tiếp chiến lược **PA 2**: giới thiệu **vUnikey** một cách minh bạch, tự nhiên đến cộng đồng kỹ thuật và người dùng Việt Nam & quốc tế để xây dựng độ tin cậy công khai (GitHub Stars, phản hồi thực tế, thảo luận độc lập) trước khi nộp lại hồ sơ **SignPath Foundation** miễn phí cho bản chính thức `v1.0.0`.

---

## 1. Bài đăng Tiếng Việt (Tinh Tế / VOZ / Nhóm Lập Trình Facebook)

**Tiêu đề gợi ý:**
> **[Mã nguồn mở] Chia sẻ vUnikey — Bộ gõ tiếng Việt C++20 hiện đại cho Windows 10/11 (Dual-Backend Portable + TSF không nhảy chữ, Macro trực quan, Smart Switch)**

**Nội dung:**
> Chào anh em,
>
> Mình mới phát triển xong phiên bản thử nghiệm hoàn thiện tính năng (**`v0.6.1-rc3`**) của **vUnikey** — một bộ gõ tiếng Việt **mã nguồn mở 100% (giấy phép MIT)** viết bằng **C++20 thuần** dành cho Windows 10/11.
>
> **Vì sao mình làm vUnikey?**
> UniKey truyền thống rất nhẹ và bền bỉ, nhưng trên Windows 11 (Notepad mới, Chrome/Edge gợi ý URL, nhiều màn hình DPI khác nhau...) thỉnh thoảng vẫn gặp lỗi lặp/nhảy chữ hoặc thiếu quản lý Smart Switch, bảo vệ mật khẩu UIA. Mình muốn giữ trọn sự gọn nhẹ của Win32 thuần, nhưng tách lõi C++20 sạch sẽ và hỗ trợ song song cả **TSF hiện đại** lẫn **Portable 1 file `.exe`**.
>
> **Điểm nổi bật của vUnikey:**
> - **Kiến trúc Dual-Backend dùng chung 100% lõi `vUnikeyCore` (C++20 thuần):**
>   - **Bản Portable:** 1 file `.exe` duy nhất (< 1 MB nén), giải nén chạy ngay, không cần cài VC++ Redist.
>   - **Bản Cài đặt (TSF COM DLL `x64`/`x86`):** Gạch chân chuỗi đang gõ và thay thế trực tiếp (**0 Backspace**), trị tận gốc lỗi nhảy chữ trên Chrome/Edge/Word.
> - **Đủ kiểu gõ & bảng mã:** Telex (bỏ dấu tự do, `w → ư`, thoát dấu lặp), VNI, VIQR; Unicode NFC, NFD, **TCVN3 (`.VnTime`/`.VnTimeH`)**, **VNI Windows** (có chế độ riêng cho Photoshop/AutoCAD font cũ).
> - **Tiện ích đầy đủ:**
>   - Quản lý Gõ tắt (Macro) trực quan, nhập thẳng file `.txt` của UniKey cũ, tự giữ kiểu chữ (`ko/Ko/KO`) và bảo vệ tên miền (`www.vunikey.naha.com.vn` không bị bung `.vn`).
>   - Smart Switch nhớ V/E theo từng app + Danh sách loại trừ + Tự nhả phím cho Game Direct3D toàn màn hình.
>   - Bảo vệ ô mật khẩu tự động (Win32 + Windows UI Automation + TSF `IS_PASSWORD`).
>   - Chuyển mã nhanh Clipboard (`Ctrl+Shift+F6`) & Sao lưu/Khôi phục cấu hình 1 file `.ini`.
>   - Giao diện song ngữ Việt / Anh, chuẩn DPI v2, hỗ trợ cầu nối **NAHA AI Brains** cục bộ (Opt-in, mặc định tắt).
> - **Cam kết bảo mật:** 100% mã nguồn công khai, biên dịch công khai trên GitHub Actions, **Zero Keylogging** (tuyệt đối không ghi phím ra đĩa, không tự kết nối mạng ngầm).
>
> **Link dự án & tải bản thử nghiệm:**
> - Trang chủ: https://www.vunikey.naha.com.vn
> - Mã nguồn GitHub: https://github.com/aitranminhha/vUnikey
> - Tải bản mới nhất (kèm `SHA256SUMS.txt`): https://github.com/aitranminhha/vUnikey/releases
>
> *(Lưu ý nhỏ: Bản RC hiện chưa có chữ ký số thương mại nên Windows SmartScreen có thể báo "More info → Run anyway", và máy Windows 11 đang bật Smart App Control ở mức On sẽ cần đợi bản chính thức `v1.0.0` sau khi dự án được duyệt ký số mã nguồn mở SignPath Foundation. Rất mong anh em góp ý, báo lỗi trên GitHub Issues và tặng 1 Star ủng hộ dự án Việt nhé!)*

---

## 2. Bài đăng Tiếng Anh (Reddit `r/opensource`, `r/windows`, `r/vietnam` / GitHub Discussions)

**Title:**
> **vUnikey — Open-source C++20 Vietnamese IME for Windows 10/11 (Dual-Backend: Portable Hook + Modern TSF COM DLL, Zero Telemetry)**

**Body:**
> Hi everyone!
>
> I've been building **vUnikey**, a lightweight, MIT-licensed Vietnamese Input Method Editor (IME) for Windows 10/11 written in **modern C++20** and pure Win32 (no Electron, no heavy runtime, zero telemetry).
>
> **Key Architecture & Features:**
> - **Pure C++20 Core (`vUnikeyCore`):** Zero `#include <windows.h>` dependencies, 194 automated unit tests passing on Linux GCC & Windows MSVC (`~0.0001 ms/keystroke`). Supports **Telex, VNI, VIQR**, free tone placement, Old/New tone rules, smart spellcheck/auto-restore, and **Unicode NFC / NFD / TCVN3 / VNI Windows** conversion.
> - **Dual-Backend Design:**
>   1. **Portable single-EXE (`WH_KEYBOARD_LL`):** Drop-in portable executable with Chrome/Edge omnibox fix, Win11 Notepad (`RichEditD2DPT`) handling, Excel cell-entry fix, D3D fullscreen game auto-bypass, and async UI Automation password field guard.
>   2. **Modern TSF (`ITfTextInputProcessorEx` COM DLL x64 & x86):** Underlined in-place composition with **0 Backspaces**, Language Bar button, and `ITfInputScope` (`IS_PASSWORD`) protection.
> - **Built-in Tools:** Visual Macro Manager (UniKey `.txt` compatible), Clipboard Encoding Converter (`Ctrl+Shift+F6`), Per-App Smart Switch & Excluded Apps, 1-file `.ini` config backup/restore, Bilingual VI/EN UI, opt-in WinHTTP update check, and an opt-in local-only Named Pipe IPC bridge for contextual AI suggestions.
>
> **Links:**
> - Repository (MIT): https://github.com/aitranminhha/vUnikey
> - Releases (with CI-built artifacts & SHA-256): https://github.com/aitranminhha/vUnikey/releases
> - Website: https://www.vunikey.naha.com.vn
>
> Feedback, bug reports, PRs, and compatibility reports on Windows 10/11 are very welcome!

---

## 3. Kịch bản Video Demo YouTube ngắn (2 phút)

1. **0:00 – 0:20:** Mở màn trên Windows — giới thiệu `vUnikey` gọn nhẹ, icon chữ **V đỏ / E xanh** sắc nét, mở hộp thoại Cấu hình song ngữ Việt/Anh tức thì.
2. **0:20 – 0:55:** Demo gõ thực tế trên **Notepad Win11, Word, thanh địa chỉ Chrome/Edge**: gõ nhanh tiếng Việt + xen kẽ từ tiếng Anh (`Microsoft`, `Windows`, `Excel`, `www.vUnikey.naha.com.vn`) tự khôi phục sạch không nhảy/lặp chữ.
3. **0:55 – 1:30:** Mở nhanh **Quản lý Gõ tắt trực quan (Macro)**, **Smart Switch (VS Code tự E, Word tự V)**, **Chuyển mã Clipboard (`Ctrl+Shift+F6`)** và **Xuất cấu hình 1 file `.ini`**.
4. **1:30 – 2:00:** Giới thiệu mã nguồn mở 100% trên GitHub (`194/194` Unit Tests xanh, CI minh bạch, Zero Keylogging) & mời cộng đồng trải nghiệm tại `www.vunikey.naha.com.vn`.

---

## 4. Checklist trước khi nộp lại đơn **SignPath Foundation**

Chỉ nộp lại đơn SignPath Foundation khi đạt hầu hết các tín hiệu tự nhiên dưới đây (đúng theo thư phản hồi ngày 25/12/2026 từ Phillip Deng):
- [ ] Repo công khai `aitranminhha/vUnikey` có hoạt động đều đặn theo thời gian (commit, release, phản hồi Issues).
- [ ] Đạt tín hiệu cộng đồng tự nhiên (mục tiêu khuyến nghị: **30–100+ GitHub Stars**, có người dùng mở Issue/Discussion phản hồi thực tế).
- [ ] Có ít nhất **2–3 liên kết bên ngoài độc lập** để điền vào mẫu đơn SignPath: website chính thức (`www.vunikey.naha.com.vn`), bài viết thảo luận trên Tinh Tế / VOZ / Reddit và video demo YouTube.
- [ ] Khi SignPath duyệt → thêm 4 Secrets (`SIGNPATH_API_TOKEN`, `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_SIGNING_POLICY_SLUG`) + bật biến Repository Variable `ENABLE_SIGNPATH = true` trên GitHub → gắn tag **`v1.0.0`** → GitHub Actions sẽ tự động build bản **`uiAccess="true"`**, ký số toàn bộ và phát hành thẳng lên GitHub Releases!
