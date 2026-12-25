# 04_Dong_Goi_Phat_Hanh

Thư mục lưu trữ tài liệu, cấu hình bộ cài và bản phát hành chính thức của **vUnikey**:
- **Bản cài đặt chuẩn (TSF + UI):** Inno Setup / WiX (đóng gói `vUnikey.exe` + `vUnikeyTSF64.dll` + `vUnikeyTSF32.dll`, cấp quyền `RX` cho `ALL APPLICATION PACKAGES`).
- **Bản Portable (Hook):** File `.zip` chứa 1 file `vUnikey.exe` đã ký số (`/MT`, không cần cài VC++ Redist).
- **Ký số mã nguồn mở:** SignPath.io + file `SHA256SUMS.txt` kèm Release Notes.
- **Xử lý Antivirus:** Nhật ký quét VirusTotal và báo cáo false positive gửi Microsoft Security Intelligence (nếu có).
