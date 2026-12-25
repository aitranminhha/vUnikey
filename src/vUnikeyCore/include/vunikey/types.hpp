#pragma once

#include <cstdint>
#include <string>

namespace vunikey {

// Kiểu gõ hỗ trợ ngay từ v1.0
enum class InputMethod : uint8_t {
    Telex,
    VNI,
    VIQR,
};

// Bảng mã ký tự hỗ trợ ngay từ v1.0
enum class Encoding : uint8_t {
    UnicodeNFC,   // Unicode dựng sẵn
    UnicodeNFD,   // Unicode tổ hợp
    TCVN3,        // ABC (.VnTime / .VnTimeH cho chữ hoa có dấu)
    VNIWindows,   // VNI-Times
};

// Quy tắc đặt dấu thanh
enum class ToneStyle : uint8_t {
    Old,          // Kiểu cũ: òa, óa, ỏa, õa, ọa, úy
    New,          // Kiểu mới: oà, oá, oả, oã, oạ, uý
};

// Cấu hình xử lý lõi vUnikeyCore (thuần C++, không phụ thuộc Win32)
struct EngineConfig {
    InputMethod inputMethod = InputMethod::Telex;
    Encoding encoding = Encoding::UnicodeNFC;
    ToneStyle toneStyle = ToneStyle::New;
    bool freeTonePlacement = true;   // Cho phép bỏ dấu tự do
    bool spellCheck = true;          // Kiểm tra chính tả thông minh
    bool autoRestore = true;         // Tự khôi phục từ ngoại lai (vd: windows)
    bool macroEnabled = true;        // Cho phép gõ tắt (Macro)
    bool extendedTelexW = true;      // Cho phép gõ w -> ư đứng riêng trong Telex
};

// Sự kiện phím đầu vào chuẩn hóa từ vUnikeyHook hoặc vUnikeyTSF
struct KeyEvent {
    char32_t codePoint = 0;          // Ký tự đã phân giải theo keyboard layout hiện tại
    bool isBackspace = false;
    bool isEnter = false;
    bool isTab = false;
    bool isSpace = false;
    bool isShift = false;
    bool isCtrl = false;
    bool isAlt = false;
    bool isWin = false;
    bool isCapsLock = false;
};

// Loại hành động trả về cho backend (Hook hoặc TSF)
enum class ActionKind : uint8_t {
    PassThrough,     // Không can thiệp, để Windows/app xử lý phím gốc
    Replace,         // Thay thế text (Hook gửi backspaceCount + text; TSF sửa composition)
    Commit,          // Chốt từ hiện tại (khi gặp Space/Enter/dấu câu hoặc sau khôi phục/macro)
    Reset,           // Xóa bộ đệm (chuyển cửa sổ / click chuột)
};

// Kết quả trả về của ProcessKey()
// - vUnikeyHook dùng: backspaceCount + replacementUtf16 (hoặc replacementEncodedBytes cho TCVN3/VNI)
// - vUnikeyTSF dùng:  compositionUtf16 + commit flag (không gửi Backspace)
struct EngineAction {
    ActionKind kind = ActionKind::PassThrough;
    uint32_t backspaceCount = 0;
    std::u16string replacementUtf16;
    std::string replacementEncodedBytes;  // Dùng cho bảng mã 8-bit TCVN3 / VNI Windows
    bool finalizeWord = false;
    bool tcvn3RequiresUpperFont = false;   // true nếu có chữ hoa có dấu (cần .VnTimeH)
};

} // namespace vunikey
