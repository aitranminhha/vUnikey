# Đặc Tả Quy Tắc Gõ Tiếng Việt & Chuyển Đổi Bảng Mã (v1.0)

## 1. Kiểu Gõ Hỗ Trợ

### 1.1 Telex (Hỗ trợ bỏ dấu tự do)
| Thao tác | Phím | Kết quả | Gõ lặp (thoát quy tắc) |
| :--- | :--- | :--- | :--- |
| Dấu sắc | `s` | `á, ắ, ấ, é, ế, í, ó, ố, ớ, ú, ứ, ý` | `ass` → `as` |
| Dấu huyền | `f` | `à, ằ, ầ...` | `aff` → `af` |
| Dấu hỏi | `r` | `ả, ẳ, ẩ...` | `arr` → `ar` |
| Dấu ngã | `x` | `ã, ẵ, ẫ...` | `axx` → `ax` |
| Dấu nặng | `j` | `ạ, ặ, ậ...` | `ajj` → `aj` |
| Xóa dấu thanh | `z` | Bỏ dấu thanh hiện tại | `azz` → `az` |
| Mũ `â, ê, ô` | `aa, ee, oo` | `â, ê, ô` | `aaa` → `aa` |
| Trăng `ă` | `aw` | `ă` | `aww` → `aw` |
| Móc `ơ, ư` | `ow, uw` (hoặc `w` đứng đầu/riêng) | `ơ, ư` | `oww` → `ow`, `ww` → `w` |
| Chữ `đ` | `dd` | `đ` | `ddd` → `dd` |

**Lưu ý đặc biệt Telex:**
- Cụm `uo` + `w` → `ươ` (ví dụ: `duowcs` → `được`, `nguwowi` → `người`).
- `w` đứng đầu từ hoặc không đi sau `a/o/u` → tùy chọn Telex mở rộng chuyển thành `ư` (tắt được nếu gây phiền khi gõ tiếng Anh).

### 1.2 VNI
| Thao tác | Phím | Kết quả |
| :--- | :--- | :--- |
| Dấu thanh | `1` sắc, `2` huyền, `3` hỏi, `4` ngã, `5` nặng, `0` xóa dấu | Áp dụng vào nguyên âm chính theo quy tắc dấu cũ/mới |
| Mũ `â, ê, ô` | `6` | `a6`→`â`, `e6`→`ê`, `o6`→`ô` |
| Móc `ơ, ư` | `7` | `o7`→`ơ`, `u7`→`ư`, `uo7`→`ươ` |
| Trăng `ă` | `8` | `a8`→`ă` |
| Chữ `đ` | `9` | `d9`→`đ` |

### 1.3 VIQR (Hỗ trợ ngay từ v1.0)
| Thao tác | Phím | Kết quả |
| :--- | :--- | :--- |
| Dấu sắc | `'` | `a'` → `á` |
| Dấu huyền | `` ` `` | ``a` `` → `à` |
| Dấu hỏi | `?` | `a?` → `ả` |
| Dấu ngã | `~` | `a~` → `ã` |
| Dấu nặng | `.` | `a.` → `ạ` |
| Mũ `â, ê, ô` | `^` | `a^` → `â` |
| Trăng `ă` | `(` | `a(` → `ă` |
| Móc `ơ, ư` | `+` hoặc `*` | `o+` → `ơ`, `u+` → `ư` |
| Chữ `đ` | `dd` | `dd` → `đ` |
| Ký tự thoát | `\` | `a\'` → `a'` (không bỏ dấu) |

> [!NOTE]
> Trong VIQR, dấu câu (`.`, `?`, `'`) có thể mang hai nghĩa: bỏ dấu hoặc kết thúc câu/từ. Cần xét ngữ cảnh nguyên âm đứng trước và hỗ trợ ký tự thoát `\`, cũng như không biến đổi sau khoảng trắng hoặc ký tự không phải nguyên âm.

## 2. Quy Tắc Đặt Dấu Thanh (Cũ vs Mới)

- **Kiểu cũ (truyền thống):** `òa, óa, ỏa, õa, ọa`, `òe, óe, ỏe, õe, ọe`, `ùy, úy, ủy, ũy, ụy` (đặt trên `o`, `u` khi âm tiết mở 2 nguyên âm cuối).
- **Kiểu mới (Bộ GD&ĐT):** `oà, oá, oả, oã, oạ`, `oè, oé, oẻ, oẽ, oẹ`, `uỳ, uý, uỷ, uỹ, uỵ` (đặt trên `a`, `e`, `y`).
- **Trường hợp bất biến:**
  - Nếu có nguyên âm mang dấu mũ/móc/trăng (`â, ă, ê, ô, ơ, ư`) → ưu tiên đặt dấu lên nguyên âm có dấu phụ (riêng `ươ` thì đặt lên `ơ`).
  - Cụm phụ âm đầu `gi` + nguyên âm → `g`+`i` là phụ âm đầu (`già`, `giá`, `giữa`), trừ từ không có nguyên âm sau (`gì`, `gìn`).
  - Cụm phụ âm đầu `qu` + nguyên âm → `qu` là phụ âm đầu (`quà`, `quá`, `quỷ`).

## 3. Bảng Mã Ký Tự Hỗ Trợ (v1.0)

| Bảng mã | Mã enum | Đặc điểm kỹ thuật |
| :--- | :--- | :--- |
| **Unicode dựng sẵn (NFC)** | `Encoding::UnicodeNFC` | Mỗi chữ cái có dấu là 1 code point (chuẩn web, Office, Windows hiện đại). |
| **Unicode tổ hợp (NFD)** | `Encoding::UnicodeNFD` | Ký tự gốc + dấu tổ hợp (`U+0300`, `U+0301`, `U+0303`, `U+0309`, `U+0323`, `U+0302`, `U+0306`, `U+031B`). Quan trọng khi xử lý file từ macOS/một số PDF cũ. |
| **TCVN3 (ABC / `.VnTime`)** | `Encoding::TCVN3` | Bảng mã 8-bit cũ dùng nhiều trong văn bản/in ấn/kế toán. **Lưu ý quan trọng:** Các ký tự **chữ HOA có dấu** trong TCVN3 không nằm chung bảng `.VnTime` mà phải sử dụng font chữ hoa riêng (ví dụ **`.VnTimeH`**) và trả về mã tương ứng. Khi chuyển mã Clipboard cần có ghi chú/cảnh báo rõ cho người dùng. |
| **VNI Windows (`VNI-Times`)** | `Encoding::VNIWindows` | Bảng mã 1–2 byte (ký tự Latin gốc + byte dấu đi kèm). Phổ biến trong đồ họa/Corel/AutoCAD/in ấn cũ. |

**Yêu cầu chất lượng chuyển mã:** Chuyển đổi khứ hồi chính xác **134 ký tự tiếng Việt có dấu** (67 chữ thường + 67 chữ hoa) giữa 4 bảng mã trên (riêng TCVN3 chữ hoa kèm quy tắc mapping font `.VnTimeH`).

## 4. Kiểm Tra Chính Tả & Tự Khôi Phục Từ Gốc

- Bảng phụ âm đầu hợp lệ: `b, c, ch, d, đ, g, gh, gi, h, k, kh, l, m, n, ng, ngh, nh, p, ph, qu, r, s, t, th, tr, v, x`.
- Bảng phụ âm cuối hợp lệ: `c, ch, m, n, ng, nh, p, t` (chỉ có dấu sắc/nặng đi với `c, ch, p, t`).
- Các quy tắc loại trừ ngoại lai:
  - Ký tự đầu/trong từ không có trong tiếng Việt: `f, j, w, z` (khi không đóng vai trò phím điều khiển Telex).
  - Cụm phụ âm tiếng Anh (`bl, br, cl, cr, fl, fr, gl, gr, pl, pr, sc, sk, sl, sm, sn, sp, st, str, sw...`).
  - Sai quy tắc chính tả Việt (`k` trước `a/o/u`, `c` trước `e/i`, `g` trước `e/i`, `ngh` trước `a/o/u`...).
- **Cơ chế khôi phục:** Lưu song song `rawKeys` (các phím gốc người dùng đã bấm). Khi kết thúc từ (Space/Enter/Tab/dấu câu) hoặc khi phát hiện âm tiết sai quy tắc → tự động xuất lại `rawKeys` nguyên bản (ví dụ: `windows` → `windows`, `export` → `export`, `google` → `google`).

## 5. Mô Hình Dữ Liệu Lõi (`Syllable`)

Sử dụng đại diện nội bộ `UTF-32` (`char32_t`) và tách thành cấu trúc:
- `initial` (Âm đầu)
- `medial` (Âm đệm: `o` / `u`)
- `nucleus` (Nguyên âm chính + dấu phụ `^`, `(`, `+`)
- `coda` (Âm cuối)
- `tone` (Thanh điệu: Ngang / Sắc / Huyền / Hỏi / Ngã / Nặng)
- `caseMask` (Ghi nhớ vị trí chữ hoa/thường để hỗ trợ `TiẾnG` / `VIỆT` / `Việt`)
- `rawKeys` (Chuỗi phím gốc để hoàn nguyên Backspace / tự khôi phục từ sai quy tắc)
