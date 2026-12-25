# Bảo Mật, Quyền Riêng Tư, Chống Báo Nhầm Antivirus & SignPath

## 1. Nguyên Tắc Quyền Riêng Tư (Privacy by Design)
- **Không lưu phím gõ (Zero Keylogging):** `vUnikey` chỉ giữ âm tiết *hiện tại* trong RAM và xóa ngay khi nhấn Space/Enter, chuyển cửa sổ hoặc click chuột. Không bao giờ ghi ký tự người dùng gõ ra file log, Registry hay gửi qua mạng.
- **Bảo vệ ô mật khẩu:**
  - Trong `vUnikeyHook`: Kiểm tra window style `ES_PASSWORD` và UI Automation `UIA_IsPasswordPropertyId`.
  - Trong `vUnikeyTSF`: Kiểm tra `GUID_PROP_INPUTSCOPE` có giá trị `IS_PASSWORD` / `IS_PRIVATE`.
  - Khi phát hiện ô mật khẩu → tự động tạm bỏ qua xử lý tiếng Việt và gửi thẳng phím gốc.
- **Log chẩn đoán (Diagnostic Log):** Chỉ ghi tên tiến trình đích (VD: `chrome.exe`), phiên bản Windows, chế độ (`Hook`/`TSF`), mã lỗi nội bộ — **không bao giờ** ghi nội dung văn bản.

## 2. Xử Lý Quyền Quản Trị (Administrator / UIPI)
- Windows User Interface Privilege Isolation (UIPI) chặn `SendInput` từ tiến trình quyền thường (Medium Integrity) vào ứng dụng quyền Admin (High Integrity).
- **Giải pháp cho bản cài đặt (`vUnikeyTSF` / `vUnikeyUI`):**
  1. Khai báo manifest `requestedExecutionLevel level="asInvoker" uiAccess="true"`.
  2. Ký số hợp lệ bằng chứng chỉ được Windows tin cậy (SignPath).
  3. Cài đặt tại thư mục tin cậy (`C:\Program Files\vUnikey\`).
- **Giải pháp cho bản Portable:** Cung cấp tùy chọn "Chạy với quyền Administrator" trong menu chuột phải nếu người dùng cần gõ vào game/CMD Admin.

## 3. Quy Trình Ký Số Mã Nguồn Mở Với SignPath.io
1. Công khai mã nguồn dự án trên GitHub với giấy phép mã nguồn mở hợp lệ (VD: MIT / GPL-3.0).
2. Thiết lập **GitHub Actions** build tái lập (Reproducible Build) cho cả `x64` và `x86`, xuất artifact unsigned kèm checksum `SHA-256`.
3. Đăng ký dự án OSS với **SignPath Foundation**:
   - SignPath ký tự động `vUnikey.exe`, `vUnikeyTSF64.dll`, `vUnikeyTSF32.dll` và bộ cài `.exe`/`.msi` kèm RFC 3161 Timestamp.
4. Công bố release kèm file `SHA256SUMS.txt` để cộng đồng kiểm chứng.

## 4. Quy Trình Xử Lý False Positive (Antivirus / Windows Defender)
Phần mềm bộ gõ dùng `WH_KEYBOARD_LL` + `SendInput` mới phát hành rất dễ bị AI của các phần mềm diệt virus nhận nhầm là *keylogger*.
- Trước mỗi bản release: quét toàn bộ binary qua **VirusTotal**.
- Nếu Windows Defender cảnh báo: gửi mẫu file (kèm link GitHub mã nguồn mở & giải thích chức năng IME) qua cổng **Microsoft Security Intelligence — Submit a file for malware analysis**.
- Tuyệt đối không dùng trình đóng gói nén/mã hóa EXE (như UPX) vì sẽ làm tăng mạnh tỷ lệ báo nhầm!
- Nên bật static link CRT (`/MT`) và xuất thông tin `VERSIONINFO` đầy đủ (ProductName, FileDescription, CompanyName, LegalCopyright).

## 5. Quyền ACL Cho Thư Mục TSF DLL
Khi cài đặt `vUnikeyTSF64.dll` / `vUnikeyTSF32.dll` vào `C:\Program Files\vUnikey\`:
- Bắt buộc đảm bảo nhóm **`ALL APPLICATION PACKAGES` (SID `S-1-15-2-1`)** có quyền **Read & Execute (`RX`)** trên thư mục và hai file DLL, nếu không trình duyệt sandbox (Chrome/Edge renderer) và ứng dụng UWP/Win11 Search sẽ không thể nạp bộ gõ.
