#include "vunikey/converter.hpp"
#include "vunikey/utf.hpp"

#include <array>
#include <cstdint>

namespace vunikey {

namespace {

// Combining diacritical marks for Unicode NFD
constexpr char32_t kCombGrave      = 0x0300u; // huyền
constexpr char32_t kCombAcute      = 0x0301u; // sắc
constexpr char32_t kCombCircumflex = 0x0302u; // mũ
constexpr char32_t kCombTilde      = 0x0303u; // ngã
constexpr char32_t kCombBreve      = 0x0306u; // trăng
constexpr char32_t kCombHook       = 0x0309u; // hỏi
constexpr char32_t kCombHorn       = 0x031Bu; // móc
constexpr char32_t kCombDotBelow   = 0x0323u; // nặng

// Bảng ánh xạ chính xác theo chuẩn TCVN 5712 (ABC / .VnTime) và VietUnicode
struct TcvnEntry {
    char32_t nfc;
    uint8_t byte;
    bool requiresUpperFont;
};

constexpr std::array<TcvnEntry, 134> kTcvnTable = {{
    // 7 chữ hoa không dấu có sẵn trong .VnTime (0xA1..0xA7)
    { U'\u0102', 0xA1, false }, // Ă
    { U'\u00C2', 0xA2, false }, // Â
    { U'\u00CA', 0xA3, false }, // Ê
    { U'\u00D4', 0xA4, false }, // Ô
    { U'\u01A0', 0xA5, false }, // Ơ
    { U'\u01AF', 0xA6, false }, // Ư
    { U'\u0110', 0xA7, false }, // Đ

    // 7 chữ thường không dấu (0xA8..0xAE)
    { U'\u0103', 0xA8, false }, // ă
    { U'\u00E2', 0xA9, false }, // â
    { U'\u00EA', 0xAA, false }, // ê
    { U'\u00F4', 0xAB, false }, // ô
    { U'\u01A1', 0xAC, false }, // ơ
    { U'\u01B0', 0xAD, false }, // ư
    { U'\u0111', 0xAE, false }, // đ

    // 60 nguyên âm thường có dấu thanh (0xB5..0xFE)
    { U'\u00E0', 0xB5, false }, { U'\u1EA3', 0xB6, false }, { U'\u00E3', 0xB7, false }, { U'\u00E1', 0xB8, false }, { U'\u1EA1', 0xB9, false }, // à ả ã á ạ
    { U'\u1EB1', 0xBB, false }, { U'\u1EB3', 0xBC, false }, { U'\u1EB5', 0xBD, false }, { U'\u1EAF', 0xBE, false }, { U'\u1EB7', 0xC6, false }, // ằ ẳ ẵ ắ ặ
    { U'\u1EA7', 0xC7, false }, { U'\u1EA9', 0xC8, false }, { U'\u1EAB', 0xC9, false }, { U'\u1EA5', 0xCA, false }, { U'\u1EAD', 0xCB, false }, // ầ ẩ ẫ ấ ậ
    { U'\u00E8', 0xCC, false }, { U'\u1EBB', 0xCE, false }, { U'\u1EBD', 0xCF, false }, { U'\u00E9', 0xD0, false }, { U'\u1EB9', 0xD1, false }, // è ẻ ẽ é ẹ
    { U'\u1EC1', 0xD2, false }, { U'\u1EC3', 0xD3, false }, { U'\u1EC5', 0xD4, false }, { U'\u1EBF', 0xD5, false }, { U'\u1EC7', 0xD6, false }, // ề ể ễ ế ệ
    { U'\u00EC', 0xD7, false }, { U'\u1EC9', 0xD8, false }, { U'\u0129', 0xDC, false }, { U'\u00ED', 0xDD, false }, { U'\u1ECB', 0xDE, false }, // ì ỉ ĩ í ị
    { U'\u00F2', 0xDF, false }, { U'\u1ECF', 0xE1, false }, { U'\u00F5', 0xE2, false }, { U'\u00F3', 0xE3, false }, { U'\u1ECD', 0xE4, false }, // ò ỏ õ ó ọ
    { U'\u1ED3', 0xE5, false }, { U'\u1ED5', 0xE6, false }, { U'\u1ED7', 0xE7, false }, { U'\u1ED1', 0xE8, false }, { U'\u1ED9', 0xE9, false }, // ồ ổ ỗ ố ộ
    { U'\u1EDD', 0xEA, false }, { U'\u1EDF', 0xEB, false }, { U'\u1EE1', 0xEC, false }, { U'\u1EDB', 0xED, false }, { U'\u1EE3', 0xEE, false }, // ờ ở ỡ ớ ợ
    { U'\u00F9', 0xEF, false }, { U'\u1EE7', 0xF1, false }, { U'\u0169', 0xF2, false }, { U'\u00FA', 0xF3, false }, { U'\u1EE5', 0xF4, false }, // ù ủ ũ ú ụ
    { U'\u1EEB', 0xF5, false }, { U'\u1EED', 0xF6, false }, { U'\u1EEF', 0xF7, false }, { U'\u1EE9', 0xF8, false }, { U'\u1EF1', 0xF9, false }, // ừ ử ữ ứ ự
    { U'\u1EF3', 0xFA, false }, { U'\u1EF7', 0xFB, false }, { U'\u1EF9', 0xFC, false }, { U'\u00FD', 0xFD, false }, { U'\u1EF5', 0xFE, false }, // ỳ ỷ ỹ ý ỵ

    // 60 nguyên âm HOA có dấu thanh (trong TCVN3 dùng cùng mã byte nhưng yêu cầu font chữ hoa .VnTimeH)
    { U'\u00C0', 0xB5, true }, { U'\u1EA2', 0xB6, true }, { U'\u00C3', 0xB7, true }, { U'\u00C1', 0xB8, true }, { U'\u1EA0', 0xB9, true }, // À Ả Ã Á Ạ
    { U'\u1EB0', 0xBB, true }, { U'\u1EB2', 0xBC, true }, { U'\u1EB4', 0xBD, true }, { U'\u1EAE', 0xBE, true }, { U'\u1EB6', 0xC6, true }, // Ằ Ẳ Ẵ Ắ Ặ
    { U'\u1EA6', 0xC7, true }, { U'\u1EA8', 0xC8, true }, { U'\u1EAA', 0xC9, true }, { U'\u1EA4', 0xCA, true }, { U'\u1EAC', 0xCB, true }, // Ầ Ẩ Ẫ Ấ Ậ
    { U'\u00C8', 0xCC, true }, { U'\u1EBA', 0xCE, true }, { U'\u1EBC', 0xCF, true }, { U'\u00C9', 0xD0, true }, { U'\u1EB8', 0xD1, true }, // È Ẻ Ẽ É Ẹ
    { U'\u1EC0', 0xD2, true }, { U'\u1EC2', 0xD3, true }, { U'\u1EC4', 0xD4, true }, { U'\u1EBE', 0xD5, true }, { U'\u1EC6', 0xD6, true }, // Ề Ể Ễ Ế Ệ
    { U'\u00CC', 0xD7, true }, { U'\u1EC8', 0xD8, true }, { U'\u0128', 0xDC, true }, { U'\u00CD', 0xDD, true }, { U'\u1ECA', 0xDE, true }, // Ì Ỉ Ĩ Í Ị
    { U'\u00D2', 0xDF, true }, { U'\u1ECE', 0xE1, true }, { U'\u00D5', 0xE2, true }, { U'\u00D3', 0xE3, true }, { U'\u1ECC', 0xE4, true }, // Ò Ỏ Õ Ó Ọ
    { U'\u1ED2', 0xE5, true }, { U'\u1ED4', 0xE6, true }, { U'\u1ED6', 0xE7, true }, { U'\u1ED0', 0xE8, true }, { U'\u1ED8', 0xE9, true }, // Ồ Ổ Ỗ Ố Ộ
    { U'\u1EDC', 0xEA, true }, { U'\u1EDE', 0xEB, true }, { U'\u1EE0', 0xEC, true }, { U'\u1EDA', 0xED, true }, { U'\u1EE2', 0xEE, true }, // Ờ Ở Ỡ Ớ Ợ
    { U'\u00D9', 0xEF, true }, { U'\u1EE6', 0xF1, true }, { U'\u0168', 0xF2, true }, { U'\u00DA', 0xF3, true }, { U'\u1EE4', 0xF4, true }, // Ù Ủ Ũ Ú Ụ
    { U'\u1EEA', 0xF5, true }, { U'\u1EEC', 0xF6, true }, { U'\u1EEE', 0xF7, true }, { U'\u1EE8', 0xF8, true }, { U'\u1EF0', 0xF9, true }, // Ừ Ử Ữ Ứ Ự
    { U'\u1EF2', 0xFA, true }, { U'\u1EF6', 0xFB, true }, { U'\u1EF8', 0xFC, true }, { U'\u00DD', 0xFD, true }, { U'\u1EF4', 0xFE, true }, // Ỳ Ỷ Ỹ Ý Ỵ
}};

// Bảng ánh xạ chính xác VNI Windows (VNI-Times) theo chuẩn VietUnicode
struct VniEntry {
    char32_t nfc;
    uint8_t b0;
    uint8_t b1; // 0 nếu ký tự 1 byte
};

constexpr std::array<VniEntry, 134> kVniTable = {{
    // đ / Đ
    { U'\u0111', 0xF1, 0 }, { U'\u0110', 0xD1, 0 },
    // a / A
    { U'\u00E0', 'a', 0xF8 }, { U'\u00E1', 'a', 0xF9 }, { U'\u1EA3', 'a', 0xFB }, { U'\u00E3', 'a', 0xF5 }, { U'\u1EA1', 'a', 0xEF },
    { U'\u00C0', 'A', 0xD8 }, { U'\u00C1', 'A', 0xD9 }, { U'\u1EA2', 'A', 0xDB }, { U'\u00C3', 'A', 0xD5 }, { U'\u1EA0', 'A', 0xCF },
    // ă / Ă
    { U'\u0103', 'a', 0xEA }, { U'\u1EB1', 'a', 0xE8 }, { U'\u1EAF', 'a', 0xE9 }, { U'\u1EB3', 'a', 0xFA }, { U'\u1EB5', 'a', 0xFC }, { U'\u1EB7', 'a', 0xEB },
    { U'\u0102', 'A', 0xCA }, { U'\u1EB0', 'A', 0xC8 }, { U'\u1EAE', 'A', 0xC9 }, { U'\u1EB2', 'A', 0xDA }, { U'\u1EB4', 'A', 0xDC }, { U'\u1EB6', 'A', 0xCB },
    // â / Â
    { U'\u00E2', 'a', 0xE2 }, { U'\u1EA7', 'a', 0xE0 }, { U'\u1EA5', 'a', 0xE1 }, { U'\u1EA9', 'a', 0xE5 }, { U'\u1EAB', 'a', 0xE3 }, { U'\u1EAD', 'a', 0xE4 },
    { U'\u00C2', 'A', 0xC2 }, { U'\u1EA6', 'A', 0xC0 }, { U'\u1EA4', 'A', 0xC1 }, { U'\u1EA8', 'A', 0xC5 }, { U'\u1EAA', 'A', 0xC3 }, { U'\u1EAC', 'A', 0xC4 },
    // e / E
    { U'\u00E8', 'e', 0xF8 }, { U'\u00E9', 'e', 0xF9 }, { U'\u1EBB', 'e', 0xFB }, { U'\u1EBD', 'e', 0xF5 }, { U'\u1EB9', 'e', 0xEF },
    { U'\u00C8', 'E', 0xD8 }, { U'\u00C9', 'E', 0xD9 }, { U'\u1EBA', 'E', 0xDB }, { U'\u1EBC', 'E', 0xD5 }, { U'\u1EB8', 'E', 0xCF },
    // ê / Ê
    { U'\u00EA', 'e', 0xE2 }, { U'\u1EC1', 'e', 0xE0 }, { U'\u1EBF', 'e', 0xE1 }, { U'\u1EC3', 'e', 0xE5 }, { U'\u1EC5', 'e', 0xE3 }, { U'\u1EC7', 'e', 0xE4 },
    { U'\u00CA', 'E', 0xC2 }, { U'\u1EC0', 'E', 0xC0 }, { U'\u1EBE', 'E', 0xC1 }, { U'\u1EC2', 'E', 0xC5 }, { U'\u1EC4', 'E', 0xC3 }, { U'\u1EC6', 'E', 0xC4 },
    // i / I (đều 1 byte)
    { U'\u00EC', 0xEC, 0 }, { U'\u00ED', 0xED, 0 }, { U'\u1EC9', 0xE6, 0 }, { U'\u0129', 0xF3, 0 }, { U'\u1ECB', 0xF2, 0 },
    { U'\u00CC', 0xCC, 0 }, { U'\u00CD', 0xCD, 0 }, { U'\u1EC8', 0xC6, 0 }, { U'\u0128', 0xD3, 0 }, { U'\u1ECA', 0xD2, 0 },
    // o / O
    { U'\u00F2', 'o', 0xF8 }, { U'\u00F3', 'o', 0xF9 }, { U'\u1ECF', 'o', 0xFB }, { U'\u00F5', 'o', 0xF5 }, { U'\u1ECD', 'o', 0xEF },
    { U'\u00D2', 'O', 0xD8 }, { U'\u00D3', 'O', 0xD9 }, { U'\u1ECE', 'O', 0xDB }, { U'\u00D5', 'O', 0xD5 }, { U'\u1ECC', 'O', 0xCF },
    // ô / Ô
    { U'\u00F4', 'o', 0xE2 }, { U'\u1ED3', 'o', 0xE0 }, { U'\u1ED1', 'o', 0xE1 }, { U'\u1ED5', 'o', 0xE5 }, { U'\u1ED7', 'o', 0xE3 }, { U'\u1ED9', 'o', 0xE4 },
    { U'\u00D4', 'O', 0xC2 }, { U'\u1ED2', 'O', 0xC0 }, { U'\u1ED0', 'O', 0xC1 }, { U'\u1ED4', 'O', 0xC5 }, { U'\u1ED6', 'O', 0xC3 }, { U'\u1ED8', 'O', 0xC4 },
    // ơ / Ơ (0xF4 / 0xD4 + thanh điệu; nặng là 0xEF / 0xCF)
    { U'\u01A1', 0xF4, 0 },    { U'\u1EDD', 0xF4, 0xF8 }, { U'\u1EDB', 0xF4, 0xF9 }, { U'\u1EDF', 0xF4, 0xFB }, { U'\u1EE1', 0xF4, 0xF5 }, { U'\u1EE3', 0xF4, 0xEF },
    { U'\u01A0', 0xD4, 0 },    { U'\u1EDC', 0xD4, 0xD8 }, { U'\u1EDA', 0xD4, 0xD9 }, { U'\u1EDE', 0xD4, 0xDB }, { U'\u1EE0', 0xD4, 0xD5 }, { U'\u1EE2', 0xD4, 0xCF },
    // u / U
    { U'\u00F9', 'u', 0xF8 }, { U'\u00FA', 'u', 0xF9 }, { U'\u1EE7', 'u', 0xFB }, { U'\u0169', 'u', 0xF5 }, { U'\u1EE5', 'u', 0xEF },
    { U'\u00D9', 'U', 0xD8 }, { U'\u00DA', 'U', 0xD9 }, { U'\u1EE6', 'U', 0xDB }, { U'\u0168', 'U', 0xD5 }, { U'\u1EE4', 'U', 0xCF },
    // ư / Ư (0xF6 / 0xD6 + thanh điệu; nặng là 0xEF / 0xCF)
    { U'\u01B0', 0xF6, 0 },    { U'\u1EEB', 0xF6, 0xF8 }, { U'\u1EE9', 0xF6, 0xF9 }, { U'\u1EED', 0xF6, 0xFB }, { U'\u1EEF', 0xF6, 0xF5 }, { U'\u1EF1', 0xF6, 0xEF },
    { U'\u01AF', 0xD6, 0 },    { U'\u1EEA', 0xD6, 0xD8 }, { U'\u1EE8', 0xD6, 0xD9 }, { U'\u1EEC', 0xD6, 0xDB }, { U'\u1EEE', 0xD6, 0xD5 }, { U'\u1EF0', 0xD6, 0xCF },
    // y / Y (chú ý ỵ = 0xEE và Ỵ = 0xCE là 1 byte theo chuẩn VNI-Times!)
    { U'\u1EF3', 'y', 0xF8 }, { U'\u00FD', 'y', 0xF9 }, { U'\u1EF7', 'y', 0xFB }, { U'\u1EF9', 'y', 0xF5 }, { U'\u1EF5', 0xEE, 0 },
    { U'\u1EF2', 'Y', 0xD8 }, { U'\u00DD', 'Y', 0xD9 }, { U'\u1EF6', 'Y', 0xDB }, { U'\u1EF8', 'Y', 0xD5 }, { U'\u1EF4', 0xCE, 0 },
}};

bool IsCombiningMark(char32_t cp) noexcept {
    return cp == kCombGrave || cp == kCombAcute || cp == kCombCircumflex ||
           cp == kCombTilde || cp == kCombBreve || cp == kCombHook ||
           cp == kCombHorn || cp == kCombDotBelow;
}

bool AppendFallbackTypography(std::string& out, char32_t ch) {
    switch (ch) {
        case U'\u2013': // en-dash (–) — Word hay tự đổi từ '-'
        case U'\u2014': // em-dash (—)
        case U'\u2212': // minus (−)
            out.push_back('-');
            return true;
        case U'\u2018': // ‘
        case U'\u2019': // ’
            out.push_back('\'');
            return true;
        case U'\u201C': // “
        case U'\u201D': // ”
            out.push_back('"');
            return true;
        case U'\u2026': // …
            out.append("...");
            return true;
        case U'\u00A0': // non-breaking space
            out.push_back(' ');
            return true;
        case U'\u2022': // •
            out.push_back('*');
            return true;
        default:
            return false;
    }
}

} // namespace

std::u32string NfcToNfd(std::u32string_view nfc) {
    std::u32string out;
    out.reserve(nfc.size() * 2);
    for (char32_t ch : nfc) {
        const auto vp = DecomposeVowel(ch);
        if (!vp.valid || (vp.mark == VowelMark::None && vp.tone == Tone::None)) {
            out.push_back(ch);
            continue;
        }
        out.push_back(vp.isUpper ? ToAsciiUpper(vp.base) : vp.base);
        switch (vp.mark) {
            case VowelMark::Breve:      out.push_back(kCombBreve); break;
            case VowelMark::Circumflex: out.push_back(kCombCircumflex); break;
            case VowelMark::Horn:       out.push_back(kCombHorn); break;
            case VowelMark::None:       break;
        }
        switch (vp.tone) {
            case Tone::Grave: out.push_back(kCombGrave); break;
            case Tone::Acute: out.push_back(kCombAcute); break;
            case Tone::Hook:  out.push_back(kCombHook); break;
            case Tone::Tilde: out.push_back(kCombTilde); break;
            case Tone::Dot:   out.push_back(kCombDotBelow); break;
            case Tone::None:  break;
        }
    }
    return out;
}

std::u32string NfdToNfc(std::u32string_view nfd) {
    std::u32string out;
    out.reserve(nfd.size());
    std::size_t i = 0;
    const std::size_t n = nfd.size();
    while (i < n) {
        const char32_t ch = nfd[i];
        const auto vp = DecomposeVowel(ch);
        if (vp.valid) {
            VowelMark mark = vp.mark;
            Tone tone = vp.tone;
            std::size_t j = i + 1;
            bool consumed = false;
            while (j < n && IsCombiningMark(nfd[j])) {
                switch (nfd[j]) {
                    case kCombBreve:      mark = VowelMark::Breve; break;
                    case kCombCircumflex: mark = VowelMark::Circumflex; break;
                    case kCombHorn:       mark = VowelMark::Horn; break;
                    case kCombGrave:      tone = Tone::Grave; break;
                    case kCombAcute:      tone = Tone::Acute; break;
                    case kCombHook:       tone = Tone::Hook; break;
                    case kCombTilde:      tone = Tone::Tilde; break;
                    case kCombDotBelow:   tone = Tone::Dot; break;
                    default: break;
                }
                consumed = true;
                ++j;
            }
            if (consumed) {
                out.push_back(ComposeVowel(vp.base, mark, tone, vp.isUpper));
                i = j;
                continue;
            }
        }
        out.push_back(ch);
        ++i;
    }
    return out;
}

ConvertResult EncodeFromNfc(std::u32string_view nfc, Encoding target) {
    ConvertResult res{};
    switch (target) {
        case Encoding::UnicodeNFC:
            res.data = Utf32ToUtf8(nfc);
            return res;
        case Encoding::UnicodeNFD:
            res.data = Utf32ToUtf8(NfcToNfd(nfc));
            return res;
        case Encoding::TCVN3: {
            res.data.reserve(nfc.size());
            for (char32_t ch : nfc) {
                bool matched = false;
                for (const auto& entry : kTcvnTable) {
                    if (entry.nfc == ch) {
                        res.data.push_back(static_cast<char>(entry.byte));
                        if (entry.requiresUpperFont) {
                            res.tcvn3RequiresUpperFont = true;
                        }
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    if (ch < 0x80u) {
                        res.data.push_back(static_cast<char>(ch));
                    } else if (!AppendFallbackTypography(res.data, ch)) {
                        res.data.push_back('?');
                    }
                }
            }
            return res;
        }
        case Encoding::VNIWindows: {
            res.data.reserve(nfc.size() * 2);
            for (char32_t ch : nfc) {
                bool matched = false;
                for (const auto& entry : kVniTable) {
                    if (entry.nfc == ch) {
                        res.data.push_back(static_cast<char>(entry.b0));
                        if (entry.b1 != 0) {
                            res.data.push_back(static_cast<char>(entry.b1));
                        }
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    if (ch < 0x80u) {
                        res.data.push_back(static_cast<char>(ch));
                    } else if (!AppendFallbackTypography(res.data, ch)) {
                        res.data.push_back('?');
                    }
                }
            }
            return res;
        }
    }
    return res;
}

std::u32string DecodeToNfc(std::string_view input, Encoding source, bool tcvn3SourceIsUpperFont) {
    switch (source) {
        case Encoding::UnicodeNFC:
            return Utf8ToUtf32(input);
        case Encoding::UnicodeNFD:
            return NfdToNfc(Utf8ToUtf32(input));
        case Encoding::TCVN3: {
            std::u32string out;
            out.reserve(input.size());
            for (char c : input) {
                const auto b = static_cast<uint8_t>(c);
                if (b < 0x80u) {
                    out.push_back(static_cast<char32_t>(b));
                    continue;
                }
                bool matched = false;
                // Ưu tiên khớp đúng cờ hoa/thường (.VnTimeH vs .VnTime)
                for (const auto& entry : kTcvnTable) {
                    if (entry.byte == b) {
                        if (entry.requiresUpperFont == tcvn3SourceIsUpperFont) {
                            out.push_back(entry.nfc);
                            matched = true;
                            break;
                        }
                    }
                }
                // Fallback cho các chữ hoa 0xA1..0xA7 hoặc chữ thường không dấu 0xA8..0xAE khi tcvn3SourceIsUpperFont=true
                if (!matched) {
                    for (const auto& entry : kTcvnTable) {
                        if (entry.byte == b && !entry.requiresUpperFont) {
                            out.push_back(tcvn3SourceIsUpperFont && b >= 0xA8u ? ToUpperVi(entry.nfc) : entry.nfc);
                            matched = true;
                            break;
                        }
                    }
                }
                if (!matched) {
                    out.push_back(static_cast<char32_t>(b));
                }
            }
            return out;
        }
        case Encoding::VNIWindows: {
            std::u32string out;
            out.reserve(input.size());
            const std::size_t n = input.size();
            std::size_t i = 0;
            while (i < n) {
                const auto b0 = static_cast<uint8_t>(input[i]);
                bool matched = false;
                // Thử khớp 2-byte trước (greedy longest match)
                if (i + 1 < n) {
                    const auto b1 = static_cast<uint8_t>(input[i + 1]);
                    for (const auto& entry : kVniTable) {
                        if (entry.b1 != 0 && entry.b0 == b0 && entry.b1 == b1) {
                            out.push_back(entry.nfc);
                            i += 2;
                            matched = true;
                            break;
                        }
                    }
                }
                if (!matched) {
                    // Thử khớp 1-byte đặc biệt (đ, Đ, ì..ị, ơ, Ơ, ư, Ư, ỵ, Ỵ)
                    for (const auto& entry : kVniTable) {
                        if (entry.b1 == 0 && entry.b0 == b0) {
                            out.push_back(entry.nfc);
                            ++i;
                            matched = true;
                            break;
                        }
                    }
                }
                if (!matched) {
                    out.push_back(static_cast<char32_t>(b0));
                    ++i;
                }
            }
            return out;
        }
    }
    return {};
}

std::u32string ApplyCaseTransform(std::u32string_view input, CaseTransform mode) {
    std::u32string out;
    out.reserve(input.size());
    bool startOfWord = true;
    for (char32_t ch : input) {
        if (mode == CaseTransform::Upper) {
            out.push_back(ToUpperVi(ch));
        } else if (mode == CaseTransform::Lower) {
            out.push_back(ToLowerVi(ch));
        } else if (mode == CaseTransform::Title) {
            if (IsVietnameseLetter(ch)) {
                out.push_back(startOfWord ? ToUpperVi(ch) : ToLowerVi(ch));
                startOfWord = false;
            } else {
                out.push_back(ch);
                startOfWord = true;
            }
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

ConvertResult ConvertText(std::string_view input, Encoding source, Encoding target, const ConvertOptions& opts) {
    std::u32string nfc = DecodeToNfc(input, source, opts.tcvn3SourceIsUpperFont);
    if (opts.stripDiacritics) {
        nfc = StripDiacritics(nfc);
    }
    if (opts.caseTransform != CaseTransform::None) {
        nfc = ApplyCaseTransform(nfc, opts.caseTransform);
    }
    return EncodeFromNfc(nfc, target);
}

} // namespace vunikey
