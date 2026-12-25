# Đặc tả Giao thức IPC: vUnikey ↔ NAHA AI Brains (Giai đoạn 7)

Tài liệu này mô tả giao thức kết nối bất đồng bộ giữa **vUnikey** và tiến trình **NAHA AI Brains** chạy độc lập trên máy cục bộ.

## 1. Nguyên tắc thiết kế & Quyền riêng tư
1. **Không bao giờ chặn luồng gõ phím (`< 1 ms`):** Mọi giao tiếp Named Pipe chạy trên worker thread riêng (`NamedPipeSuggestionProvider`) với cơ chế debounce `65 ms` và tự hủy yêu cầu cũ nếu người dùng đã gõ thêm phím.
2. **Mặc định TẮT (100% Opt-in):** Người dùng phải chủ động bật trong menu **System Tray → NAHA AI Brains (IPC)...** (`[NAHA_AI] Enabled=1` trong `vUnikey.ini`).
3. **Chế độ Local-only:** Mặc định chỉ chấp nhận Named Pipe cục bộ bắt đầu bằng `\\.\pipe\` (từ chối mọi pipe mạng UNC `\\host\pipe\...`).
4. **Bộ lọc quyền riêng tư (`P7-03`):** Tự động chặn gửi ngữ cảnh sang AI ở:
   - Mọi ô mật khẩu (`ES_PASSWORD`, UI Automation `IsPassword`, TSF `IS_PASSWORD` / `TF_TMAE_SECUREMODE`).
   - Trình quản lý mật khẩu & truy cập từ xa (`KeePass`, `KeePassXC`, `1Password`, `Bitwarden`, `LastPass`, `mstsc.exe`, `PuTTY`).
   - Cửa sổ trình duyệt ẩn danh (`Incognito`, `InPrivate`, `Ẩn danh`) và trang ngân hàng / đăng nhập / OTP.

## 2. Giao thức dây (Named Pipe — JSON-Lines UTF-8)

- **Tên Pipe mặc định:** `\\.\pipe\NahaAiBrains_vUnikey_v1`
- **Định dạng:** Mỗi yêu cầu và phản hồi là **1 dòng UTF-8 kết thúc bằng `\n`**.

### Yêu cầu từ vUnikey → NAHA AI Brains
```json
{"v":1,"req_id":42,"local_only":true,"word":"tiếng","preceding":""}
```

### Phản hồi từ NAHA AI Brains → vUnikey
```json
{"v":1,"req_id":42,"suggestions":[{"text":"tiếng Việt","reason":"ngữ cảnh","score":0.96},{"text":"tiếng Anh","reason":"gợi ý","score":0.72}]}
```
- Tối đa hiển thị **3 gợi ý** đầu tiên trên popup nổi không cướp focus ngay dưới con trỏ nhập liệu (`SuggestionPopup`).
- Phím tắt khi popup đang hiện: **`Alt + 1` / `Alt + 2` / `Alt + 3`** (hoặc click chuột) để chọn, **`Esc`** để ẩn.

## 3. Ví dụ Server mẫu (Python — chạy trên Windows để kiểm thử ngay)

```python
import json
import win32file
import win32pipe

PIPE_NAME = r'\\.\pipe\NahaAiBrains_vUnikey_v1'
DICT = {
    "tiếng": [{"text": "tiếng Việt", "reason": "NAHA AI", "score": 0.95}],
    "vunikey": [{"text": "vUnikey — Bộ gõ tiếng Việt", "reason": "NAHA AI", "score": 0.99}],
}

while True:
    pipe = win32pipe.CreateNamedPipe(
        PIPE_NAME,
        win32pipe.PIPE_ACCESS_DUPLEX,
        win32pipe.PIPE_TYPE_BYTE | win32pipe.PIPE_WAIT,
        1, 4096, 4096, 0, None,
    )
    win32pipe.ConnectNamedPipe(pipe, None)
    try:
        _, raw = win32file.ReadFile(pipe, 4096)
        req = json.loads(raw.decode("utf-8").strip())
        word = req.get("word", "").lower()
        resp = {"v": 1, "req_id": req.get("req_id", 0), "suggestions": DICT.get(word, [])}
        win32file.WriteFile(pipe, (json.dumps(resp, ensure_ascii=False) + "\n").encode("utf-8"))
    finally:
        win32file.CloseHandle(pipe)
```
