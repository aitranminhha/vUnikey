# Ma Trận Kiểm Thử Tương Thích & Checklist QA

## 1. Môi Trường Kiểm Thử Bắt Buộc
- Windows 10 22H2 (x64)
- Windows 11 23H2 / 24H2 (x64)
- Tối thiểu 2 mức tỷ lệ DPI: `100%` và `150%` (hoặc `200%`), chế độ Sáng & Tối (Light/Dark Taskbar).
- Ứng dụng 32-bit (kiểm tra `vUnikeyTSF32.dll` qua WOW64) và 64-bit (`vUnikeyTSF64.dll`).

## 2. Kịch Bản Kiểm Thử Chính Theo Nhóm Ứng Dụng

| Nhóm | Ứng dụng | Kịch bản kiểm thử trọng tâm | Kết quả kỳ vọng |
| :--- | :--- | :--- | :--- |
| Trình duyệt | Chrome / Edge / Brave / Cốc Cốc | Thanh địa chỉ (autocomplete URL), Google Search, Google Docs | Không xóa nhầm URL gợi ý, không nhảy/lặp chữ |
| Trình duyệt | Firefox | Thanh địa chỉ, ô chat web, Gmail | Đầy đủ dấu, bỏ dấu tự do mượt |
| Văn phòng | Microsoft Word | Gõ nhanh 80–120 WPM, Undo/Redo, đổi font | Không mất dấu, Undo chuẩn |
| Văn phòng | Microsoft Excel | Gõ thẳng vào ô (chưa F2) và sửa ô (F2), thanh công thức | Không mất ký tự đầu tiên có dấu |
| Win11 Hệ thống | Notepad mới / Search / Settings | RichEditD2DPT, UWP sandbox | Không nuốt ký tự, load được `vUnikeyTSF` |
| Lập trình | VS Code / Windows Terminal / CMD / PowerShell | Smart Switch `E`/`V`, `Ctrl+Shift+T`/`Esc` | Không đổi nhầm V/E khi bấm tổ hợp 3 phím |
| Chat / Electron | Zalo PC / Discord / Slack / Teams | Gõ từ cuối có dấu rồi nhấn **Enter** gửi ngay | Từ cuối giữ nguyên dấu, không mất/lặp |
| Đồ họa / Kế toán | Photoshop / Illustrator / AutoCAD / Phần mềm `.VnTime` | Xuất TCVN3 (`.VnTime`/`.VnTimeH`) & VNI Windows | Đúng mã 8-bit/Windows-1252 |
| Quyền Admin | Task Manager / CMD (Admin) / Game | Gõ trong tiến trình High Integrity (`UIAccess`) | Gõ được mượt không cần tắt ứng dụng |
| Bảo mật | Ô mật khẩu Windows / Chrome / App | Focus ô nhập password | Tự tạm tắt tiếng Việt, gửi phím gốc |

## 3. Checklist Kiểm Thử Bộ Máy Tiếng Việt (`vUnikeyCore`)
- [ ] Pass 100% test Telex (chuẩn, tự do, `dd/ddd`, `uow`, `ww`).
- [ ] Pass 100% test VNI (các phím `0..9` và số đứng đầu/sau phụ âm).
- [ ] Pass 100% test VIQR (bao gồm thoát `\`, dấu câu `.` và `?`).
- [ ] Pass cả hai quy tắc dấu Kiểu cũ (`òa, úy`) và Kiểu mới (`oà, uý`).
- [ ] Pass Backspace xóa/sửa giữa từ và tự tính lại vị trí dấu.
- [ ] Pass tự khôi phục ≥ 500 từ tiếng Anh thông dụng (`windows`, `export`, `screen`, `google`, `issue`, `twitter`, `string`...).
- [ ] Pass chuyển đổi 2 chiều **Unicode NFC ↔ Unicode NFD ↔ TCVN3 ↔ VNI Windows** cho toàn bộ 134 ký tự có dấu.
- [ ] Pass Macro/Gõ tắt giữ nguyên kiểu chữ (`ko/Ko/KO`).
