# Chính sách Bảo mật & Ký số — vUnikey

## Cam kết Zero Keylogging
- **vUnikey** tuyệt đối **không** ghi lại lịch sử gõ phím xuống ổ cứng và **không** gửi nội dung phím qua mạng.
- Bộ đệm âm tiết chỉ tồn tại tạm thời trong RAM cho 1 từ đang gõ và bị xóa ngay khi nhấn phím tách từ (`Space`/`Enter`/dấu câu), chuyển cửa sổ hoặc click chuột.
- Tự động tạm tắt xử lý tiếng Việt khi người dùng nhập liệu vào các ô mật khẩu (`ES_PASSWORD` / `TF_TMAE_SECUREMODE`).

## Chính sách Ký số (Code Signing Policy)
> Dự án mã nguồn mở này sử dụng dịch vụ ký số miễn phí do [SignPath.io](https://signpath.io/) tài trợ, chứng chỉ do [SignPath Foundation](https://signpath.org/) cấp.

- Toàn bộ bản phát hành chính thức (`vUnikey-x64.exe`, `vUnikey-x86.exe`, `vUnikeyTSF64.dll`, `vUnikeyTSF32.dll`, `vUnikey-Setup-*.exe`) đều được biên dịch trực tiếp từ mã nguồn công khai qua **GitHub Actions** và công bố kèm mã băm `SHA256SUMS.txt`.
- Đội ngũ dự án:
  - Maintainer / Approver: `aitranminhha` (https://www.vunikey.naha.com.vn)

## Báo cáo lỗ hổng bảo mật
Nếu phát hiện vấn đề bảo mật hoặc lỗi tương thích nghiêm trọng, vui lòng mở GitHub Issue (hoặc Security Advisory trên repository) kèm phiên bản vUnikey, phiên bản Windows và bước tái hiện.
