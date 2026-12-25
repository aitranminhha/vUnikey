# vUnikeyCore Unit Tests

Bộ kiểm thử tự động (GoogleTest hoặc Catch2) cho `vUnikeyCore` sẽ được xây dựng ở **Giai đoạn 1 (`P1-10`)**:
- Telex (chuẩn, bỏ dấu tự do, gõ lặp, `uow`, `ww`)
- VNI (`0..9`)
- VIQR (`'`, `` ` ``, `?`, `~`, `.`, `^`, `(`, `+`, thoát `\`)
- Quy tắc đặt dấu Kiểu cũ (`òa, úy`) vs Kiểu mới (`oà, uý`)
- Kiểm tra chính tả & tự khôi phục ≥ 500 từ tiếng Anh
- Chuyển đổi khứ hồi **Unicode NFC ↔ NFD ↔ TCVN3 ↔ VNI Windows** (134 ký tự tiếng Việt có dấu)
- Macro / Gõ tắt giữ nguyên kiểu chữ (`ko`, `Ko`, `KO`)
- Fuzz test & benchmark hiệu năng (< 0.05 ms / phím)
