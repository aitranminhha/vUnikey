#include "vunikey/utf.hpp"

#include <array>

namespace vunikey {

namespace {

struct VowelRow {
    char32_t baseLower;
    VowelMark mark;
    std::array<char32_t, 6> lower; // None, Acute, Grave, Hook, Tilde, Dot
    std::array<char32_t, 6> upper;
};

// 12 nguyên âm cơ sở x 6 thanh điệu = 72 chữ thường + 72 chữ hoa (bao gồm 12 chữ không dấu)
constexpr std::array<VowelRow, 12> kVowelTable = {{
    { U'a', VowelMark::None,       { U'a', U'\u00E1', U'\u00E0', U'\u1EA3', U'\u00E3', U'\u1EA1' },
                                   { U'A', U'\u00C1', U'\u00C0', U'\u1EA2', U'\u00C3', U'\u1EA0' } },
    { U'a', VowelMark::Breve,      { U'\u0103', U'\u1EAF', U'\u1EB1', U'\u1EB3', U'\u1EB5', U'\u1EB7' },
                                   { U'\u0102', U'\u1EAE', U'\u1EB0', U'\u1EB2', U'\u1EB4', U'\u1EB6' } },
    { U'a', VowelMark::Circumflex, { U'\u00E2', U'\u1EA5', U'\u1EA7', U'\u1EA9', U'\u1EAB', U'\u1EAD' },
                                   { U'\u00C2', U'\u1EA4', U'\u1EA6', U'\u1EA8', U'\u1EAA', U'\u1EAC' } },
    { U'e', VowelMark::None,       { U'e', U'\u00E9', U'\u00E8', U'\u1EBB', U'\u1EBD', U'\u1EB9' },
                                   { U'E', U'\u00C9', U'\u00C8', U'\u1EBA', U'\u1EBC', U'\u1EB8' } },
    { U'e', VowelMark::Circumflex, { U'\u00EA', U'\u1EBF', U'\u1EC1', U'\u1EC3', U'\u1EC5', U'\u1EC7' },
                                   { U'\u00CA', U'\u1EBE', U'\u1EC0', U'\u1EC2', U'\u1EC4', U'\u1EC6' } },
    { U'i', VowelMark::None,       { U'i', U'\u00ED', U'\u00EC', U'\u1EC9', U'\u0129', U'\u1ECB' },
                                   { U'I', U'\u00CD', U'\u00CC', U'\u1EC8', U'\u0128', U'\u1ECA' } },
    { U'o', VowelMark::None,       { U'o', U'\u00F3', U'\u00F2', U'\u1ECF', U'\u00F5', U'\u1ECD' },
                                   { U'O', U'\u00D3', U'\u00D2', U'\u1ECE', U'\u00D5', U'\u1ECC' } },
    { U'o', VowelMark::Circumflex, { U'\u00F4', U'\u1ED1', U'\u1ED3', U'\u1ED5', U'\u1ED7', U'\u1ED9' },
                                   { U'\u00D4', U'\u1ED0', U'\u1ED2', U'\u1ED4', U'\u1ED6', U'\u1ED8' } },
    { U'o', VowelMark::Horn,       { U'\u01A1', U'\u1EDB', U'\u1EDD', U'\u1EDF', U'\u1EE1', U'\u1EE3' },
                                   { U'\u01A0', U'\u1EDA', U'\u1EDC', U'\u1EDE', U'\u1EE0', U'\u1EE2' } },
    { U'u', VowelMark::None,       { U'u', U'\u00FA', U'\u00F9', U'\u1EE7', U'\u0169', U'\u1EE5' },
                                   { U'U', U'\u00DA', U'\u00D9', U'\u1EE6', U'\u0168', U'\u1EE4' } },
    { U'u', VowelMark::Horn,       { U'\u01B0', U'\u1EE9', U'\u1EEB', U'\u1EED', U'\u1EEF', U'\u1EF1' },
                                   { U'\u01AF', U'\u1EE8', U'\u1EEA', U'\u1EEC', U'\u1EEE', U'\u1EF0' } },
    { U'y', VowelMark::None,       { U'y', U'\u00FD', U'\u1EF3', U'\u1EF7', U'\u1EF9', U'\u1EF5' },
                                   { U'Y', U'\u00DD', U'\u1EF2', U'\u1EF6', U'\u1EF8', U'\u1EF4' } },
}};

void AppendUtf8(std::string& out, char32_t cp) {
    if (cp <= 0x7Fu) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FFu) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else {
        out.append("\xEF\xBF\xBD"); // U+FFFD
    }
}

void AppendUtf16(std::u16string& out, char32_t cp) {
    if (cp <= 0xFFFFu) {
        out.push_back(static_cast<char16_t>(cp));
    } else if (cp <= 0x10FFFFu) {
        const char32_t v = cp - 0x10000u;
        out.push_back(static_cast<char16_t>(0xD800u + (v >> 10)));
        out.push_back(static_cast<char16_t>(0xDC00u + (v & 0x3FFu)));
    } else {
        out.push_back(u'\uFFFD');
    }
}

} // namespace

std::u16string Utf32ToUtf16(std::u32string_view input) {
    std::u16string out;
    out.reserve(input.size());
    for (char32_t cp : input) {
        AppendUtf16(out, cp);
    }
    return out;
}

std::u32string Utf16ToUtf32(std::u16string_view input) {
    std::u32string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char16_t w1 = input[i];
        if (w1 >= 0xD800u && w1 <= 0xDBFFu && i + 1 < input.size()) {
            const char16_t w2 = input[i + 1];
            if (w2 >= 0xDC00u && w2 <= 0xDFFFu) {
                const char32_t cp = 0x10000u + ((static_cast<char32_t>(w1 - 0xD800u) << 10) |
                                                 static_cast<char32_t>(w2 - 0xDC00u));
                out.push_back(cp);
                ++i;
                continue;
            }
        }
        out.push_back(static_cast<char32_t>(w1));
    }
    return out;
}

std::string Utf32ToUtf8(std::u32string_view input) {
    std::string out;
    out.reserve(input.size());
    for (char32_t cp : input) {
        AppendUtf8(out, cp);
    }
    return out;
}

std::u32string Utf8ToUtf32(std::string_view input) {
    std::u32string out;
    out.reserve(input.size());
    std::size_t i = 0;
    const std::size_t n = input.size();
    while (i < n) {
        const auto b0 = static_cast<uint8_t>(input[i]);
        if (b0 < 0x80u) {
            out.push_back(static_cast<char32_t>(b0));
            ++i;
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < n) {
            const auto b1 = static_cast<uint8_t>(input[i + 1]);
            out.push_back(((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu));
            i += 2;
        } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < n) {
            const auto b1 = static_cast<uint8_t>(input[i + 1]);
            const auto b2 = static_cast<uint8_t>(input[i + 2]);
            out.push_back(((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu));
            i += 3;
        } else if ((b0 & 0xF8u) == 0xF0u && i + 3 < n) {
            const auto b1 = static_cast<uint8_t>(input[i + 1]);
            const auto b2 = static_cast<uint8_t>(input[i + 2]);
            const auto b3 = static_cast<uint8_t>(input[i + 3]);
            out.push_back(((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) |
                          ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu));
            i += 4;
        } else {
            out.push_back(U'\uFFFD');
            ++i;
        }
    }
    return out;
}

std::string Utf16ToUtf8(std::u16string_view input) {
    return Utf32ToUtf8(Utf16ToUtf32(input));
}

std::u16string Utf8ToUtf16(std::string_view input) {
    return Utf32ToUtf16(Utf8ToUtf32(input));
}

bool IsAsciiLetter(char32_t ch) noexcept {
    return (ch >= U'a' && ch <= U'z') || (ch >= U'A' && ch <= U'Z');
}

bool IsAsciiUpper(char32_t ch) noexcept {
    return ch >= U'A' && ch <= U'Z';
}

char32_t ToAsciiLower(char32_t ch) noexcept {
    return IsAsciiUpper(ch) ? (ch + 32) : ch;
}

char32_t ToAsciiUpper(char32_t ch) noexcept {
    return (ch >= U'a' && ch <= U'z') ? (ch - 32) : ch;
}

bool IsDStroke(char32_t ch) noexcept {
    return ch == U'\u0111' || ch == U'\u0110'; // đ / Đ
}

bool IsUpperVi(char32_t ch) noexcept {
    if (IsAsciiUpper(ch) || ch == U'\u0110') {
        return true;
    }
    const auto vp = DecomposeVowel(ch);
    return vp.valid && vp.isUpper;
}

char32_t ToLowerVi(char32_t ch) noexcept {
    if (IsAsciiUpper(ch)) {
        return ch + 32;
    }
    if (ch == U'\u0110') {
        return U'\u0111';
    }
    const auto vp = DecomposeVowel(ch);
    if (vp.valid && vp.isUpper) {
        return ComposeVowel(vp.base, vp.mark, vp.tone, false);
    }
    return ch;
}

char32_t ToUpperVi(char32_t ch) noexcept {
    if (ch >= U'a' && ch <= U'z') {
        return ch - 32;
    }
    if (ch == U'\u0111') {
        return U'\u0110';
    }
    const auto vp = DecomposeVowel(ch);
    if (vp.valid && !vp.isUpper) {
        return ComposeVowel(vp.base, vp.mark, vp.tone, true);
    }
    return ch;
}

VowelParts DecomposeVowel(char32_t ch) noexcept {
    for (const auto& row : kVowelTable) {
        for (std::size_t t = 0; t < 6; ++t) {
            if (row.lower[t] == ch) {
                return VowelParts{ row.baseLower, row.mark, static_cast<Tone>(t), false, true };
            }
            if (row.upper[t] == ch) {
                return VowelParts{ row.baseLower, row.mark, static_cast<Tone>(t), true, true };
            }
        }
    }
    return {};
}

char32_t ComposeVowel(char32_t baseLower, VowelMark mark, Tone tone, bool isUpper) noexcept {
    const auto tIdx = static_cast<std::size_t>(tone);
    if (tIdx >= 6) {
        return baseLower;
    }
    for (const auto& row : kVowelTable) {
        if (row.baseLower == baseLower && row.mark == mark) {
            return isUpper ? row.upper[tIdx] : row.lower[tIdx];
        }
    }
    // Fallback if invalid mark for vowel (e.g., Horn on 'e')
    for (const auto& row : kVowelTable) {
        if (row.baseLower == baseLower && row.mark == VowelMark::None) {
            return isUpper ? row.upper[tIdx] : row.lower[tIdx];
        }
    }
    return isUpper ? ToAsciiUpper(baseLower) : baseLower;
}

bool IsVietnameseVowel(char32_t ch) noexcept {
    return DecomposeVowel(ch).valid;
}

bool IsVietnameseLetter(char32_t ch) noexcept {
    return IsAsciiLetter(ch) || IsDStroke(ch) || IsVietnameseVowel(ch);
}

std::u32string StripDiacritics(std::u32string_view input) {
    std::u32string out;
    out.reserve(input.size());
    for (char32_t ch : input) {
        if (ch == U'\u0111') {
            out.push_back(U'd');
        } else if (ch == U'\u0110') {
            out.push_back(U'D');
        } else {
            const auto vp = DecomposeVowel(ch);
            if (vp.valid) {
                out.push_back(vp.isUpper ? ToAsciiUpper(vp.base) : vp.base);
            } else {
                out.push_back(ch);
            }
        }
    }
    return out;
}

} // namespace vunikey
