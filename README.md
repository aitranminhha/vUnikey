# vUnikey — Bộ Gõ Tiếng Việt Hiện Đại Cho Windows

**vUnikey** là dự án bộ gõ tiếng Việt mã nguồn mở trên Windows, kết hợp sự gọn nhẹ/tốc độ của UniKey với tính đa dạng bảng mã/kiểm tra chính tả của VietKey, và sẵn sàng mở rộng bằng **Text Services Framework (TSF)** cùng giao diện tích hợp **NAHA AI Brains**.

## Quyết Định Kiến Trúc Đã Chốt (v1.0)

| Hạng mục | Quyết định | Ghi chú |
| :--- | :--- | :--- |
| **Mô hình Backend** | **Dual-Backend** dùng chung 100% lõi `vUnikeyCore` | GĐ 2: Portable (`WH_KEYBOARD_LL`); GĐ 3: `vUnikeyTSF` (COM DLL `x64` + `x86`) |
| **Ngôn ngữ lõi** | **C++17 / C++20** | Kết nối trực tiếp Win32/COM/TSF không tốn chi phí FFI |
| **Giao diện (`vUnikeyUI`)** | **Win32 Dialog thuần** | Siêu nhẹ, mở tức thì, đúng tinh thần UniKey |
| **Kiểu gõ v1.0** | **Telex, VNI, VIQR** | Hỗ trợ bỏ dấu tự do & quy tắc đặt dấu cũ/mới |
| **Bảng mã v1.0** | **Unicode NFC (dựng sẵn), Unicode NFD (tổ hợp), TCVN3 (`.VnTime` / `.VnTimeH`), VNI Windows (`VNI-Times`)** | Có chuyển mã nhanh qua Clipboard |
| **Code Signing** | **Mã nguồn mở (SignPath)** | Hỗ trợ ký số CI, `uiAccess="true"` và giảm false positive AV |

## Cấu Trúc Dự Án

```text
vUnikey/
├── CMakeLists.txt
├── CMakePresets.json
├── docs/
│   ├── ADR-001-Kien-Truc-vUnikey.md
│   ├── Dac_Ta_Quy_Tac_Va_Bang_Ma.md
│   ├── Bao_Mat_Va_Code_Signing.md
│   ├── Ma_Tran_Kiem_Thu_QA.md
│   ├── Thiet_Ke_UI_UX.md
│   └── Tich_Hop_NAHA_AI_Brains.md
├── src/
│   ├── vUnikeyCore/      # Thư viện C++17/20 thuần (không #include <windows.h>)
│   ├── vUnikeyHook/      # Backend Portable (WH_KEYBOARD_LL + WH_MOUSE_LL + SetWinEventHook)
│   ├── vUnikeyTSF/       # Backend TSF (COM In-Proc DLL x64 & x86)
│   └── vUnikeyUI/        # System Tray V/E, Hotkey, Win32 Dialog cấu hình, Clipboard converter
└── tests/
    └── core_tests/       # Unit test cho vUnikeyCore (GoogleTest / Catch2)
```

## Hướng Dẫn Build (Windows — MSVC 2022 + CMake)

```powershell
# Cấu hình và build bản x64 (gồm vUnikeyCore + unit tests)
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release

# Cấu hình và build bản x86 (phục vụ vUnikeyTSF32.dll cho ứng dụng 32-bit WOW64)
cmake --preset windows-x86-release
cmake --build --preset windows-x86-release
```

## Nguyên Tắc Bảo Mật & Quyền Riêng Tư

- **Không bao giờ** ghi nội dung phím người dùng gõ ra ổ đĩa hay gửi qua mạng.
- Tự động tạm tắt bỏ dấu trong các ô mật khẩu (`ES_PASSWORD`, UIA `IsPassword`, TSF `IS_PASSWORD`).
- Mọi kết nối AI tương lai (NAHA AI Brains) đều là tùy chọn **opt-in**, bất đồng bộ và tách tiến trình riêng.

## Chính Sách Ký Số & Giấy Phép

- **Trang chủ:** [www.vUnikey.naha.com.vn](https://www.vunikey.naha.com.vn)
- **Giấy phép:** Mã nguồn mở theo giấy phép [MIT License](LICENSE).
- **Code Signing Policy:** Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/). Xem chi tiết tại [SECURITY.md](SECURITY.md).

## Quản Lý Tiến Độ

Xem bảng theo dõi tiến độ tự động **`vUnikey_Bang_Theo_Doi_Tien_Do`** trong thư mục `00_Quan_Ly_Du_An/` trên Google Drive.
