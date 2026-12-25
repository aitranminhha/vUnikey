# Kiến Trúc Tích Hợp NAHA AI Brains (Giai Đoạn 7)

## 1. Nguyên Tắc Bất Biến: Không Bao Giờ Chặn Phím Bấm
- Callback `WH_KEYBOARD_LL` hoặc `ITfKeyEventSink` phải phản hồi trong vài mili-giây (`< 1 ms` đối với xử lý lõi).
- Toàn bộ kết nối tới **NAHA AI Brains** chạy ở **tiến trình riêng (Out-of-process worker)** qua **Named Pipe IPC bất đồng bộ**. Nếu AI tắt, lỗi hoặc phản hồi chậm, người dùng vẫn gõ tiếng Việt bình thường không gián đoạn.

## 2. Giao Diện Trừu Tượng Trong `vUnikeyCore`
Sử dụng interface `vunikey::ISuggestionProvider` (đã đặt sẵn tại `src/vUnikeyCore/include/vunikey/suggestion_if.hpp`):
- `RequestSuggestions(context, callback)` — gửi ngữ cảnh bất đồng bộ khi người dùng kích hoạt (opt-in) hoặc gõ tổ hợp lệnh.
- `CancelPending()` — hủy yêu cầu cũ khi người dùng gõ phím mới.

## 3. Khả Năng Mở Rộng Nhờ TSF
- Với `vUnikeyTSF`, API `ITfContextView::GetTextExt()` trả về tọa độ màn hình chính xác của con trỏ văn bản (caret), giúp hiển thị cửa sổ gợi ý chính tả/hoàn thành câu ngay dưới từ đang gõ mà không phụ thuộc heuristic hacky.

## 4. Kiểm Soát Quyền Riêng Tư
- **Mặc định TẮT** tính năng gửi ngữ cảnh ra ngoài.
- Hỗ trợ chế độ **Local-only** và danh sách ứng dụng cấm gửi (ngân hàng, mật khẩu, cửa sổ ẩn danh).
