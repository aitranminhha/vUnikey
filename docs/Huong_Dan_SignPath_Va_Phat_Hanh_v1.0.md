# Hướng Dẫn Ký Số SignPath (OSS), Xử Lý SmartScreen & Phát Hành Chính Thức v1.0.0

Tài liệu này giúp thầy đưa **vUnikey** lên bản phát hành chính thức **`v1.0.0`**, **triệt tiêu hoàn toàn cảnh báo Windows SmartScreen (`Unknown publisher`)** và giảm tối đa báo nhầm Windows Defender (đã hứa xử lý triệt để ở GĐ 6).

---

## Bước 1 — Tạo Repository GitHub Công Khai (Mã Nguồn Mở)
SignPath Foundation cấp **chứng chỉ ký số EV/OV miễn phí** cho dự án Open Source với điều kiện:
1. Repository GitHub ở chế độ **Public** (ví dụ: `https://github.com/<tai-khoan>/vUnikey`).
2. Có file giấy phép nguồn mở chuẩn (**MIT** hoặc **GPL-3.0**) và file `README.md` rõ ràng.
3. Build hoàn toàn tự động từ **GitHub Actions** (không ký file build thủ công trên máy cá nhân).

---

## Bước 2 — Đăng Ký SignPath Foundation (Miễn Phí OSS)
1. Truy cập https://signpath.org/ → **Apply for free signing** (SignPath Foundation).
2. Khai báo thông tin:
   - Tên dự án: **vUnikey — Vietnamese Input Method for Windows**
   - Website: `https://www.vunikey.naha.com.vn`
   - Repo GitHub: URL repo public ở Bước 1.
   - Artifact cần ký: `vUnikey-x64.exe`, `vUnikey-x86.exe`, `vUnikeyTSF64.dll`, `vUnikeyTSF32.dll`, `vUnikey-Setup-v1.0.0.exe`.
3. Sau khi SignPath duyệt, cấu hình GitHub Secrets:
   - `SIGNPATH_API_TOKEN`
   - `SIGNPATH_ORGANIZATION_ID`
   - `SIGNPATH_PROJECT_SLUG` = `vunikey`
   - `SIGNPATH_SIGNING_POLICY_SLUG` = `release-signing`

---

## Bước 3 — Bật `uiAccess="true"` Cho Bản Cài Đặt (Gõ Được Trong Admin/Game)
- Bản **Portable** (`.zip`) giữ `uiAccess="false"` để chạy bất kỳ thư mục nào.
- Bản **Cài đặt (`vUnikey-Setup-v1.0.0.exe`)** sau khi được **SignPath ký số** và cài vào `C:\Program Files\vUnikey\`, đổi trong `vUnikey.manifest`:
  ```xml
  <requestedExecutionLevel level="asInvoker" uiAccess="true"/>
  ```
  → Gõ tiếng Việt mượt cả trong Task Manager, CMD (Admin), PowerShell (Admin) và phần mềm kế toán chạy quyền Administrator mà **không cần hiện hộp thoại UAC**!

---

## Bước 4 — Quét VirusTotal & Gửi Microsoft Defender False Positive
Vì bộ gõ dùng `WH_KEYBOARD_LL`, Windows Defender đôi khi cảnh báo nhầm bản mới chưa có uy tín:
1. Tải `vUnikey-x64.exe` và `vUnikey-Setup-v1.0.0.exe` lên https://www.virustotal.com/.
2. Nếu Windows Defender báo nhầm, gửi ngay tại https://www.microsoft.com/en-us/wdsi/filesubmission (chọn *Incorrectly detected as malware/PUA*).
3. Không dùng công cụ nén packer như `UPX` (rất dễ bị diệt virus chặn nhầm).

---

## Bước 5 — Quy Trình Phát Hành Chính Thức (`v1.0.0`)
1. Gắn tag `v1.0.0` trên GitHub → GitHub Actions tự động:
   - Chạy `vunikey_core_tests` (**171/171 test**) trên Linux.
   - Build `vUnikey-x64.exe`, `vUnikey-x86.exe`, `vUnikeyTSF64.dll`, `vUnikeyTSF32.dll` (MSVC `/MT`).
   - Build `vUnikey-Setup-v1.0.0.exe` bằng Inno Setup (`packaging/vUnikey.iss`).
   - Gửi SignPath ký số toàn bộ file thực thi + DLL + bộ cài.
   - Sinh `SHA256SUMS.txt` và tạo GitHub Release.
2. Đăng tải link tải & mã `SHA-256` lên trang chủ **`www.vunikey.naha.com.vn`** (Blogger).
