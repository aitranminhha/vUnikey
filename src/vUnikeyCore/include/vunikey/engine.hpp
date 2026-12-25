#pragma once

#include "vunikey/converter.hpp"
#include "vunikey/macro.hpp"
#include "vunikey/syllable.hpp"
#include "vunikey/types.hpp"

#include <string>

namespace vunikey {

class ISuggestionProvider;

// Giao diện chính của lõi xử lý tiếng Việt thuần C++20 (vUnikeyCore)
// KHÔNG được phép #include <windows.h> trong module này.
class Engine {
public:
    explicit Engine(EngineConfig config = {});

    void SetConfig(const EngineConfig& config);
    [[nodiscard]] const EngineConfig& GetConfig() const noexcept;

    // Truy cập bảng gõ tắt (Macro) để nạp/lưu/chỉnh sửa
    [[nodiscard]] MacroTable& Macros() noexcept { return macros_; }
    [[nodiscard]] const MacroTable& Macros() const noexcept { return macros_; }

    // Xử lý một sự kiện phím và trả về hành động tối ưu cho Hook hoặc TSF
    [[nodiscard]] EngineAction ProcessKey(const KeyEvent& event);

    // Xóa bộ đệm âm tiết hiện tại (gọi khi đổi cửa sổ, click chuột hoặc TSF OnCompositionTerminated)
    void Reset() noexcept;

    // Khôi phục chuỗi phím gốc của từ vừa gõ (ví dụ Shift hoàn nguyên)
    [[nodiscard]] EngineAction RestoreRaw();

    // Lấy chuỗi composition hiện tại dạng UTF-16 (phục vụ TSF gạch chân)
    [[nodiscard]] std::u16string CurrentCompositionUtf16() const;

    // Lấy chuỗi NFC đã chốt gần nhất (phục vụ TSF thay thế macro / auto-restore không cần Backspace)
    [[nodiscard]] const std::u32string& LastCommittedNfc() const noexcept { return lastCommittedNfc_; }

    // Điểm mở rộng tương lai cho NAHA AI Brains (không chặn luồng phím)
    void SetSuggestionProvider(ISuggestionProvider* provider) noexcept;

private:
    EngineConfig config_{};
    Syllable syllable_{};
    MacroTable macros_{};
    std::u32string lastDisplayedNfc_{};   // Chuỗi đang hiển thị trên màn hình (Unicode NFC)
    std::string lastDisplayedEncoded_{};  // Chuỗi byte đang hiển thị (nếu dùng TCVN3/VNI Windows)
    std::u32string lastRawWord_{};        // Chuỗi phím gốc (phục vụ RestoreRaw sau khi chốt)
    std::u32string lastCommittedNfc_{};   // Chuỗi đã chốt gần nhất (phục vụ RestoreRaw sau khi chốt)
    bool precededByDot_ = false;          // true nếu ký tự phân tách ngay trước là '.' (tránh naha.com.vn -> Việt Nam)
    ISuggestionProvider* suggestionProvider_ = nullptr;

    [[nodiscard]] bool IsViqrModifierChar(char32_t ch) const noexcept;
    [[nodiscard]] EngineAction BuildDiffAction(const std::u32string& newNfc, bool finalize, char32_t trailingSep = 0);
    [[nodiscard]] EngineAction FinalizeCurrentWord(char32_t separator);
};

} // namespace vunikey
