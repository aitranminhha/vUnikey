# Hướng Dẫn Sử Dụng **vUnikey**

**vUnikey** là bộ gõ tiếng Việt mã nguồn mở hiện đại cho Windows 10 & Windows 11 — kết hợp sự gọn nhẹ của UniKey truyền thống với kiến trúc **Dual-Backend (`WH_KEYBOARD_LL` Portable + `vUnikeyTSF` COM DLL)** không lỗi nhảy chữ.

- **Trang chủ:** https://www.vunikey.naha.com.vn
- **Mã nguồn & Tải bản mới nhất:** https://github.com/aitranminhha/vUnikey/releases

---

## 1. Chọn phiên bản phù hợp

| Phiên bản | Tệp tải về | Ưu điểm nổi bật |
| :--- | :--- | :--- |
| **Bản Portable (chạy ngay)** | `vUnikey-Portable-x64-*.zip` (64-bit) hoặc `x86` (32-bit) | 1 file `.exe` duy nhất, không cần cài đặt, chép vào USB chạy ngay ở bất kỳ máy nào. |
| **Bản Cài đặt chuẩn (Khuyên dùng)** | `vUnikey-Setup-v*.exe` | Cài vào `Program Files\vUnikey`, tự động đăng ký bộ gõ hiện đại **TSF (gạch chân, 0 Backspace)** trên cả app 64-bit & 32-bit, cấp quyền cho Chrome/Edge/Win11 Notepad. |

> **Lưu ý quan trọng:** Nếu máy đang chạy **UniKey, EVKey, OpenKey hoặc GoTiengViet**, hãy **tắt bộ gõ cũ trước** để tránh xung đột lặp chữ (vUnikey sẽ tự động hiện thông báo cảnh báo nếu phát hiện bộ gõ khác đang chạy song song).

---

## 2. Bắt đầu nhanh & Phím tắt

- **Biểu tượng khay hệ thống (System Tray):**
  - Chữ **V (nền đỏ):** Đang gõ **Tiếng Việt**.
  - Chữ **E (nền xanh):** Đang gõ **Tiếng Anh**.
- **Click trái** vào biểu tượng V/E để chuyển nhanh Việt ↔ Anh.
- **Click đúp** vào biểu tượng để mở nhanh hộp thoại **Cấu hình vUnikey**.
- **Click phải** vào biểu tượng để mở menu nhanh (Kiểu gõ, Bảng mã, Macro, Smart Switch, NAHA AI Brains, Chạy quyền Admin, Ngôn ngữ Việt/Anh, Kiểm tra cập nhật).

| Phím tắt | Chức năng |
| :--- | :--- |
| `Ctrl + Shift` *(hoặc `Alt + Z`)* | Chuyển nhanh chế độ **Tiếng Việt (V) ↔ Tiếng Anh (E)** |
| `Ctrl + Shift + F6` | Mở hộp thoại / thực hiện nhanh **Chuyển mã Clipboard** |
| `Shift` *(nhấn rồi thả riêng — bật trong Cấu hình)* | Hoàn nguyên từ vừa gõ về phím gốc tiếng Anh |
| `Win + Space` *(khi cài bản TSF)* | Chọn **`vUnikey - Bo go tieng Viet (TSF)`** để gõ gạch chân không cần Backspace |
| `Alt + 1` / `2` / `3` và `Esc` | Chọn nhanh / ẩn gợi ý khi bật **NAHA AI Brains (IPC)** |

---

## 3. Các tính năng nổi bật

### 3.1. Đa kiểu gõ & Đa bảng mã
- **Kiểu gõ:** **Telex** (hỗ trợ bỏ dấu tự do, Telex mở rộng `w → ư`, gõ lặp thoát dấu `dd → đ → dd`), **VNI**, **VIQR**.
- **Bảng mã:**
  - **Unicode dựng sẵn (NFC):** Chuẩn mặc định cho mọi website, Office, Zalo, Windows hiện đại.
  - **Unicode tổ hợp (NFD):** Tương thích tài liệu macOS / PDF cũ.
  - **TCVN3 (ABC / `.VnTime`):** Hỗ trợ đồ họa, kế toán cũ *(chữ HOA có dấu dùng font `.VnTimeH`)*.
  - **VNI Windows (`VNI-Times`):** Dành cho bản vẽ, in ấn dùng bộ font VNI.
- **Tương thích Photoshop / Illustrator / AutoCAD / CorelDRAW:** Bật tùy chọn **App đồ họa/CAD (`.VnTime`/VNI)** trong Cấu hình (vUnikey cũng tự nhận diện tiến trình đồ họa phổ biến) để dán chuẩn byte 8-bit và tự động khôi phục Clipboard cũ.

### 3.2. Quản lý Gõ tắt trực quan (Macro Manager)
- Mở qua **Cấu hình → Quản lý Gõ tắt...** hoặc **Menu Tray → Quản lý Gõ tắt (Macro)...**.
- Thêm / Sửa / Xóa trực tiếp trên bảng, **Nhập `.txt` tương thích 100% file macro UniKey cũ**, Xuất `.txt`, và **Lưu & Áp dụng ngay** không cần khởi động lại.
- Tự động giữ kiểu chữ: nhập `ko → không`, khi gõ `Ko` tự ra `Không`, gõ `KO` tự ra `KHÔNG`.
- Bảo vệ tên miền tự động: gõ `www.vUnikey.naha.com.vn` không bao giờ bị bung nhầm macro `.vn`.

### 3.3. Chuyển mã Clipboard (`Ctrl + Shift + F6`)
1. Bôi đen đoạn văn bản cần chuyển mã và bấm **`Ctrl + C`**.
2. Bấm **`Ctrl + Shift + F6`** (hoặc mở từ menu Tray) → chọn **Bảng mã nguồn** và **Bảng mã đích** (hỗ trợ thêm đổi HOA/thường, xóa dấu tiếng Việt).
3. Bấm **Chuyển mã Clipboard**, quay lại văn bản và bấm **`Ctrl + V`**.

### 3.4. Smart Switch, Danh sách loại trừ & Sao lưu 1 file `.ini`
- Mở **Smart Switch & Sao lưu...** để:
  - Gán mặc định **Tiếng Anh (E)** cho ứng dụng lập trình (`Code.exe`, `WindowsTerminal.exe`, `cmd.exe`, `powershell.exe`) và **Tiếng Việt (V)** cho `WINWORD.EXE`, `Zalo.exe` (có sẵn nút **Gợi ý Dev / Văn phòng**).
  - Thêm ứng dụng/game vào **Bỏ qua (Loại trừ)** để vUnikey không can thiệp bất kỳ phím nào.
  - **Xuất cấu hình (`.ini`) / Nhập cấu hình (`.ini`):** Mang toàn bộ thiết lập sang máy mới chỉ với 1 file duy nhất (cam kết **Zero Keylogging** — không bao giờ lưu lịch sử gõ).

### 3.5. Bảo vệ ô mật khẩu & Game toàn màn hình
- **Ô mật khẩu:** Tự động tắt bỏ dấu khi con trỏ nằm trong ô nhập mật khẩu trên Win32, Chrome, Edge, Firefox, Electron (Zalo/Discord) và Windows 11 Settings (UI Automation + TSF `IS_PASSWORD`).
- **Game Direct3D toàn màn hình:** Tự động nhả phím khi chơi game toàn màn hình để chống xung đột anti-cheat.

### 3.6. Cầu nối NAHA AI Brains (Tùy chọn — Mặc định TẮT)
- Mở **Menu Tray → NAHA AI Brains (IPC)...** nếu muốn kết nối bộ trợ lý ngữ cảnh cục bộ chạy trên Named Pipe `\\.\pipe\NahaAiBrains_vUnikey_v1`.
- Luôn tuân thủ **Local-only** và tự động chặn ở trình quản lý mật khẩu (`KeePass`, `1Password`, `Bitwarden`), cửa sổ ẩn danh (`Incognito`/`InPrivate`) và trang ngân hàng. Xem chi tiết kỹ thuật tại `docs/NAHA_AI_Brains_IPC_Protocol.md`.

---

## 4. Xử lý sự cố thường gặp

1. **Không gõ được tiếng Việt trong Task Manager, CMD (Admin) hoặc Game chạy quyền Admin:**
   - Với bản Portable: click phải biểu tượng V/E → chọn **Khởi động lại quyền Admin (gõ app Admin)**.
   - Với bản Cài đặt đã ký số: tính năng `uiAccess="true"` sẽ tự động hỗ trợ mà không cần chạy Admin.
2. **Windows SmartScreen hiện cảnh báo *"Windows protected your PC"* trên bản thử nghiệm (RC):**
   - Trong giai đoạn Release Candidate (chưa ký số thương mại), bấm **More info → Run anyway** (hoặc kiểm tra khớp mã `SHA256SUMS.txt` trên GitHub Releases).
   - Nếu Windows 11 đang bật **Smart App Control** ở chế độ *On*, các tệp chưa ký số sẽ bị chặn cho tới khi bản chính thức `v1.0.0` được ký số.
3. **Chuyển ngôn ngữ giao diện Tiếng Việt ↔ English:**
   - Đổi trực tiếp trong **Cấu hình → Ngôn ngữ** hoặc **Menu Tray → Switch UI to English**.
