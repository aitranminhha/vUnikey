#pragma once

#include "vunikey/types.hpp"
#include "vunikey/utf.hpp"

#include <string>
#include <vector>

namespace vunikey {

struct SyllableChar {
    char32_t baseLower = 0;       // 'a'..'z' (chữ thường ASCII gốc)
    VowelMark mark = VowelMark::None;
    bool isDStroke = false;       // true nếu là đ / Đ
    bool isUpper = false;
};

// Mô hình âm tiết tiếng Việt tách rời cấu trúc + dấu thanh + chuỗi phím gốc
class Syllable {
public:
    void Clear() noexcept;
    [[nodiscard]] bool Empty() const noexcept { return chars_.empty(); }
    [[nodiscard]] bool WasModified() const noexcept { return modified_; }
    [[nodiscard]] const std::u32string& RawKeys() const noexcept { return rawKeys_; }
    [[nodiscard]] Tone GetTone() const noexcept { return tone_; }
    [[nodiscard]] bool IsEscaped() const noexcept { return escaped_; }
    [[nodiscard]] bool IsAdjacentEscaped() const noexcept { return adjacentEscaped_; }
    [[nodiscard]] bool HasCharsAfterEscape() const noexcept { return escaped_ && chars_.size() > escapedAtLen_; }

    // Trả về chuỗi Unicode NFC đã ghép dấu thanh đúng vị trí theo ToneStyle (Old / New)
    [[nodiscard]] std::u32string RenderNfc(ToneStyle style) const;

    // Thêm một ký tự mới theo cấu hình kiểu gõ (Telex / VNI / VIQR)
    // Trả về true nếu chuỗi hiển thị cần cập nhật; false nếu không thuộc âm tiết
    bool PushKey(char32_t ch, const EngineConfig& cfg);

    // Xóa 1 ký tự cuối cùng (phục vụ phím Backspace khi đang gõ từ)
    // Trả về true nếu âm tiết đã thay đổi (và còn dữ liệu hoặc vừa trống)
    bool PopChar();

    // Lưu ký tự gốc khi nhấn escape ('\') trong VIQR
    void ForceAppendRaw(char32_t ch);

    // Cho phép reset cờ modified (dùng sau khi khôi phục)
    void SetToneStyleChanged() noexcept { /* RenderNfc luôn tính lại vị trí dấu động */ }

private:
    std::vector<SyllableChar> chars_;
    Tone tone_ = Tone::None;
    char32_t lastToneTrigger_ = 0; // Phím dấu gần nhất (để gõ lặp hoàn nguyên: ass -> as)
    std::u32string rawKeys_;
    bool modified_ = false;        // true nếu đã có biến đổi tiếng Việt (đ/dấu phụ/dấu thanh)
    bool escaped_ = false;         // true nếu người dùng đã chủ động gõ lặp để thoát (vd: ddd, ass)
    bool adjacentEscaped_ = false; // true nếu thoát bằng 2 phím giống hệt nhau liền kề (rr, WW, xx, ss...)
    std::size_t escapedAtLen_ = 0; // độ dài chars_ ngay tại lúc thoát để phân biệt 'ass' vs 'issue'
    bool viqrNextLiteral_ = false; // true sau khi bấm '\' trong VIQR

    // Tìm chỉ số trong chars_ của các nguyên âm (bỏ qua 'u' trong "qu" và 'i' trong "gi" khi có nguyên âm sau)
    [[nodiscard]] std::vector<std::size_t> ActiveVowelIndices() const;
    [[nodiscard]] int FindToneIndex(ToneStyle style) const;

    bool HasVowel() const noexcept;
    bool ApplyTone(Tone t, char32_t triggerLower, bool allowDoubleEscape);
    bool ClearTone();
    bool ApplyCircumflex(char32_t targetBase, bool allowDoubleEscape, char32_t triggerChar);
    bool ApplyBreve(bool allowDoubleEscape, char32_t triggerChar);
    bool ApplyHorn(bool allowDoubleEscape, char32_t triggerChar);
    bool ApplyDStroke(bool allowDoubleEscape, char32_t triggerChar);
    bool TryApplyTelexW(char32_t rawCh, bool extendedW);
    bool TryApplyTelexDouble(char32_t rawCh);
    bool TryApplyVniDigit(char32_t rawCh);
    bool TryApplyViqrChar(char32_t rawCh);

    void AppendLiteral(char32_t rawCh);
};

} // namespace vunikey
