#include "vunikey/spellcheck.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace vunikey {

namespace {

constexpr auto kValidOnsetsFull = std::to_array<std::string_view>({
    "", "b", "c", "ch", "d", "dd", "g", "gh", "gi", "h", "k", "kh", "l",
    "m", "n", "ng", "ngh", "nh", "p", "ph", "qu", "r", "s", "t", "th", "tr", "v", "x",
});

constexpr auto kValidCodas = std::to_array<std::string_view>({
    "", "c", "ch", "m", "n", "ng", "nh", "p", "t",
});

constexpr auto kStopCodas = std::to_array<std::string_view>({ "c", "ch", "p", "t" });

// Các vần nguyên âm hợp lệ (chữ thường NFC không dấu thanh)
constexpr auto kValidVowelClusters = std::to_array<std::u32string_view>({
    // 1 nguyên âm (12)
    U"a", U"\u0103", U"\u00E2", U"e", U"\u00EA", U"i", U"o", U"\u00F4", U"\u01A1", U"u", U"\u01B0", U"y",
    // 2 nguyên âm (33)
    U"ai", U"ao", U"au", U"ay",
    U"\u00E2u", U"\u00E2y",                         // âu, ây
    U"eo", U"\u00EAu",                              // eo, êu
    U"ia", U"i\u00EA", U"iu",                       // ia, iê, iu
    U"oa", U"o\u0103", U"oe", U"oi",                // oa, oă, oe, oi
    U"\u00F4i", U"\u01A1i", U"oo",                  // ôi, ơi, oo
    U"ua", U"u\u0103", U"u\u00E2", U"u\u00EA", U"ui", // ua, uă, uâ, uê, ui
    U"uo", U"u\u00F4", U"u\u01A1",                  // uo, uô, uơ
    U"\u01B0a", U"\u01B0i", U"\u01B0o", U"\u01B0\u01A1", U"\u01B0u", // ưa, ưi, ưo (đang gõ), ươ, ưu
    U"uy", U"y\u00EA",                              // uy, yê
    // 3 nguyên âm (16)
    U"i\u00EAu",                                    // iêu
    U"oai", U"oao", U"oay", U"oeo",                 // oai, oao, oay, oeo
    U"uai", U"uao", U"uay", U"u\u00E2y",            // uai, uao, uay, uây
    U"u\u00F4i",                                    // uôi
    U"uya", U"uy\u00EA", U"uyu",                    // uya, uyê, uyu
    U"\u01B0\u01A1i", U"\u01B0\u01A1u",             // ươi, ươu
    U"y\u00EAu",                                    // yêu
});

bool Contains(const auto& arr, auto val) noexcept {
    return std::find(arr.begin(), arr.end(), val) != arr.end();
}

} // namespace

bool IsValidOnset(std::string_view onsetAsciiLower) noexcept {
    return Contains(kValidOnsetsFull, onsetAsciiLower);
}

bool IsValidCoda(std::string_view codaAsciiLower) noexcept {
    return Contains(kValidCodas, codaAsciiLower);
}

bool IsWordSeparator(char32_t ch) noexcept {
    if (ch <= U' ') {
        return true;
    }
    switch (ch) {
        case U',': case U';': case U':': case U'!': case U'?':
        case U'.': case U'(': case U')': case U'[': case U']':
        case U'{': case U'}': case U'<': case U'>': case U'/':
        case U'\\': case U'"': case U'\'': case U'-': case U'_':
        case U'=': case U'+': case U'*': case U'&': case U'|':
        case U'@': case U'#': case U'$': case U'%': case U'^':
        case U'~': case U'`':
            return true;
        default:
            return false;
    }
}

bool IsValidVietnameseSyllable(std::u32string_view wordNfc, bool allowIncomplete) {
    if (wordNfc.empty()) {
        return false;
    }

    // 1. Mọi ký tự phải là chữ cái tiếng Việt hợp lệ (không có f, j, w, z, số, dấu câu)
    std::string onset;
    std::u32string vowelUnToned;
    std::string coda;
    Tone tone = Tone::None;
    int toneCount = 0;

    enum class Part { Onset, Vowel, Coda };
    Part part = Part::Onset;

    for (char32_t rawCh : wordNfc) {
        const char32_t ch = ToLowerVi(rawCh);
        if (IsDStroke(ch)) {
            if (part != Part::Onset || !onset.empty()) {
                return false; // đ chỉ đứng đầu âm tiết
            }
            onset = "dd";
            continue;
        }
        const auto vp = DecomposeVowel(ch);
        if (vp.valid) {
            // Xử lý đặc biệt phụ âm đầu "qu": u thuộc phụ âm đầu nếu phía trước là "q"
            if (part == Part::Onset && onset == "q" && vp.base == U'u' && vp.mark == VowelMark::None && vp.tone == Tone::None) {
                onset = "qu";
                continue;
            }
            if (part == Part::Coda) {
                return false; // Có nguyên âm sau phụ âm cuối (vd: google, windows, tiengs...)
            }
            part = Part::Vowel;
            vowelUnToned.push_back(ComposeVowel(vp.base, vp.mark, Tone::None, false));
            if (vp.tone != Tone::None) {
                tone = vp.tone;
                ++toneCount;
            }
            continue;
        }
        if (ch >= U'a' && ch <= U'z') {
            if (ch == U'f' || ch == U'j' || ch == U'w' || ch == U'z') {
                return false;
            }
            if (part == Part::Onset) {
                onset.push_back(static_cast<char>(ch));
            } else {
                part = Part::Coda;
                coda.push_back(static_cast<char>(ch));
            }
            continue;
        }
        return false;
    }

    // Không cho phép nhiều hơn 1 dấu thanh trên 1 âm tiết
    if (toneCount > 1) {
        return false;
    }

    // Xử lý đặc biệt "gi" + nguyên âm: 'i' thuộc phụ âm đầu (già, giữa, giêng)
    if (onset == "g" && !vowelUnToned.empty() && vowelUnToned[0] == U'i' && vowelUnToned.size() >= 2) {
        // Kiểm tra trường hợp "gì" vs "già"
        onset = "gi";
        vowelUnToned.erase(vowelUnToned.begin());
    }

    // Nếu đang gõ dở và mới có phụ âm đầu hợp lệ (chưa có nguyên âm)
    if (vowelUnToned.empty()) {
        if (!allowIncomplete) {
            return false;
        }
        // Chấp nhận tiền tố phụ âm đầu (kể cả 'q' đang chờ 'u')
        return IsValidOnset(onset) || onset == "q";
    }

    // 2. Kiểm tra phụ âm đầu & cuối
    if (!IsValidOnset(onset)) {
        return false;
    }
    if (!IsValidCoda(coda)) {
        return false;
    }

    // 3. Kiểm tra cụm nguyên âm
    if (!Contains(kValidVowelClusters, std::u32string_view(vowelUnToned))) {
        return false;
    }

    // 4. Kiểm tra chính tả c/k, g/gh, ng/ngh
    const char32_t firstVowel = vowelUnToned[0];
    const bool isFrontEI = (firstVowel == U'e' || firstVowel == U'\u00EA' || firstVowel == U'i');
    if (onset == "k" && !isFrontEI && firstVowel != U'y') {
        return false;
    }
    if (onset == "c" && isFrontEI) {
        return false;
    }
    if ((onset == "gh" || onset == "ngh") && !isFrontEI) {
        return false;
    }
    if (onset == "g" && (firstVowel == U'e' || firstVowel == U'\u00EA')) {
        return false;
    }
    if (onset == "ng" && isFrontEI) {
        return false;
    }

    // 5. Không cho phép âm cuối "iê"/"uô"/"ươ" đứng trần nếu không phải từ đầy đủ
    if (!allowIncomplete) {
        if ((vowelUnToned == U"i\u00EA" || vowelUnToned == U"u\u00F4" ||
             vowelUnToned == U"y\u00EA") && coda.empty()) {
            return false;
        }
        if (vowelUnToned == U"u\u01A1" || vowelUnToned == U"\u01B0o" || vowelUnToned == U"uo") {
            if (vowelUnToned == U"\u01B0o" || vowelUnToned == U"uo") {
                return false;
            }
        }
        // Quy tắc thanh điệu với phụ âm tắc cuối (c, ch, p, t): chỉ đi với sắc hoặc nặng
        if (Contains(kStopCodas, std::string_view(coda))) {
            if (tone != Tone::Acute && tone != Tone::Dot) {
                return false;
            }
        }
    }

    return true;
}

} // namespace vunikey
