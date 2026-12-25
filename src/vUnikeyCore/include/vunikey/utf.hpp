#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace vunikey {

// Phụ âm / dấu phụ nguyên âm tiếng Việt
enum class VowelMark : uint8_t {
    None = 0,
    Breve,       // ă (trăng)
    Circumflex,  // â, ê, ô (mũ)
    Horn,        // ơ, ư (móc)
};

// Thanh điệu tiếng Việt
enum class Tone : uint8_t {
    None = 0,
    Acute,       // Sắc (´)
    Grave,       // Huyền (`)
    Hook,        // Hỏi (ˀ)
    Tilde,       // Ngã (~)
    Dot,         // Nặng (.)
};

struct VowelParts {
    char32_t base = 0;         // chữ thường ASCII: a, e, i, o, u, y
    VowelMark mark = VowelMark::None;
    Tone tone = Tone::None;
    bool isUpper = false;
    bool valid = false;
};

// Chuyển đổi UTF-32 <-> UTF-16 <-> UTF-8 (thuần C++, không phụ thuộc OS)
std::u16string Utf32ToUtf16(std::u32string_view input);
std::u32string Utf16ToUtf32(std::u16string_view input);
std::string Utf32ToUtf8(std::u32string_view input);
std::u32string Utf8ToUtf32(std::string_view input);
std::string Utf16ToUtf8(std::u16string_view input);
std::u16string Utf8ToUtf16(std::string_view input);

// Kiểm tra & chuẩn hóa chữ cái tiếng Việt
bool IsAsciiLetter(char32_t ch) noexcept;
bool IsAsciiUpper(char32_t ch) noexcept;
char32_t ToAsciiLower(char32_t ch) noexcept;
char32_t ToAsciiUpper(char32_t ch) noexcept;

bool IsUpperVi(char32_t ch) noexcept;
char32_t ToLowerVi(char32_t ch) noexcept;
char32_t ToUpperVi(char32_t ch) noexcept;

bool IsDStroke(char32_t ch) noexcept;           // đ / Đ
bool IsVietnameseVowel(char32_t ch) noexcept;   // a..y và toàn bộ dạng có dấu NFC
bool IsVietnameseLetter(char32_t ch) noexcept;  // chữ cái ASCII (trừ f,j,w,z? không: gồm cả chữ cái để parser xử lý)

// Tách / ghép nguyên âm NFC tiếng Việt (12 nguyên âm gốc x 6 thanh x 2 hoa/thường)
VowelParts DecomposeVowel(char32_t ch) noexcept;
char32_t ComposeVowel(char32_t baseLower, VowelMark mark, Tone tone, bool isUpper) noexcept;

// Bỏ toàn bộ dấu tiếng Việt (giữ hoa/thường, đ -> d, Đ -> D)
std::u32string StripDiacritics(std::u32string_view input);

} // namespace vunikey
