#include "vunikey/syllable.hpp"

#include <algorithm>

namespace vunikey {

namespace {

bool IsPlainVowelBase(char32_t lower) noexcept {
    return lower == U'a' || lower == U'e' || lower == U'i' ||
           lower == U'o' || lower == U'u' || lower == U'y';
}

bool IsToneCharTelex(char32_t lower, Tone& out) noexcept {
    switch (lower) {
        case U's': out = Tone::Acute; return true;
        case U'f': out = Tone::Grave; return true;
        case U'r': out = Tone::Hook;  return true;
        case U'x': out = Tone::Tilde; return true;
        case U'j': out = Tone::Dot;   return true;
        default:   return false;
    }
}

bool IsToneCharVni(char32_t ch, Tone& out) noexcept {
    switch (ch) {
        case U'1': out = Tone::Acute; return true;
        case U'2': out = Tone::Grave; return true;
        case U'3': out = Tone::Hook;  return true;
        case U'4': out = Tone::Tilde; return true;
        case U'5': out = Tone::Dot;   return true;
        default:   return false;
    }
}

bool IsToneCharViqr(char32_t ch, Tone& out) noexcept {
    switch (ch) {
        case U'\'': out = Tone::Acute; return true;
        case U'`':  out = Tone::Grave; return true;
        case U'?':  out = Tone::Hook;  return true;
        case U'~':  out = Tone::Tilde; return true;
        case U'.':  out = Tone::Dot;   return true;
        default:    return false;
    }
}

} // namespace

void Syllable::Clear() noexcept {
    chars_.clear();
    tone_ = Tone::None;
    lastToneTrigger_ = 0;
    rawKeys_.clear();
    modified_ = false;
    escaped_ = false;
    adjacentEscaped_ = false;
    escapedAtLen_ = 0;
    viqrNextLiteral_ = false;
}

void Syllable::ForceAppendRaw(char32_t ch) {
    rawKeys_.push_back(ch);
    AppendLiteral(ch);
}

void Syllable::AppendLiteral(char32_t rawCh) {
    SyllableChar sc{};
    sc.isUpper = IsAsciiUpper(rawCh);
    sc.baseLower = ToAsciiLower(rawCh);
    chars_.push_back(sc);
}

bool Syllable::HasVowel() const noexcept {
    return !ActiveVowelIndices().empty();
}

std::vector<std::size_t> Syllable::ActiveVowelIndices() const {
    std::vector<std::size_t> all;
    for (std::size_t i = 0; i < chars_.size(); ++i) {
        if (!chars_[i].isDStroke && IsPlainVowelBase(chars_[i].baseLower)) {
            all.push_back(i);
        }
    }
    if (all.empty()) {
        return all;
    }

    // Bỏ qua 'u' trong phụ âm đầu "qu" nếu còn nguyên âm phía sau (vd: quá, quý, quốc)
    if (all.size() >= 2 && all[0] == 1 &&
        chars_[0].baseLower == U'q' && !chars_[0].isDStroke &&
        chars_[1].baseLower == U'u' && chars_[1].mark == VowelMark::None) {
        all.erase(all.begin());
    }
    // Bỏ qua 'i' trong phụ âm đầu "gi" nếu còn nguyên âm phía sau (vd: già, giữa, giêng)
    else if (all.size() >= 2 && all[0] == 1 &&
             chars_[0].baseLower == U'g' && !chars_[0].isDStroke &&
             chars_[1].baseLower == U'i' && chars_[1].mark == VowelMark::None) {
        all.erase(all.begin());
    }

    return all;
}

int Syllable::FindToneIndex(ToneStyle style) const {
    const auto v = ActiveVowelIndices();
    if (v.empty()) {
        return -1;
    }
    if (v.size() == 1) {
        return static_cast<int>(v[0]);
    }

    // Trường hợp đặc biệt "ươ": luôn đặt dấu lên "ơ"
    for (std::size_t k = 0; k + 1 < v.size(); ++k) {
        if (chars_[v[k]].baseLower == U'u' && chars_[v[k]].mark == VowelMark::Horn &&
            chars_[v[k + 1]].baseLower == U'o' && chars_[v[k + 1]].mark == VowelMark::Horn) {
            return static_cast<int>(v[k + 1]);
        }
    }

    // Ưu tiên nguyên âm có dấu phụ (ă, â, ê, ô, ơ, ư)
    for (std::size_t k = v.size(); k-- > 0;) {
        if (chars_[v[k]].mark != VowelMark::None) {
            return static_cast<int>(v[k]);
        }
    }

    // Kiểm tra có phụ âm cuối sau nguyên âm cuối cùng không
    const bool hasCoda = (v.back() + 1 < chars_.size());

    if (v.size() == 2) {
        if (hasCoda) {
            // Âm tiết khép (toán, hoàng, suất, loét...): dấu trên nguyên âm thứ 2
            return static_cast<int>(v[1]);
        }
        const char32_t c0 = chars_[v[0]].baseLower;
        const char32_t c1 = chars_[v[1]].baseLower;
        const bool isOaOeUy = (c0 == U'o' && (c1 == U'a' || c1 == U'e')) ||
                              (c0 == U'u' && c1 == U'y');
        if (isOaOeUy) {
            return static_cast<int>(style == ToneStyle::New ? v[1] : v[0]);
        }
        // Các vần mở 2 nguyên âm còn lại (cái, cáo, nói, múa, túi, mía, kéo...): dấu trên nguyên âm đầu
        return static_cast<int>(v[0]);
    }

    // 3 nguyên âm (oai, oay, oeo, uai, uao, uay, uya, uyu...): nguyên âm giữa
    return static_cast<int>(v[1]);
}

std::u32string Syllable::RenderNfc(ToneStyle style) const {
    std::u32string out;
    out.reserve(chars_.size());
    const int tonePos = (tone_ != Tone::None) ? FindToneIndex(style) : -1;

    for (std::size_t i = 0; i < chars_.size(); ++i) {
        const auto& sc = chars_[i];
        if (sc.isDStroke) {
            out.push_back(sc.isUpper ? U'\u0110' : U'\u0111');
        } else if (IsPlainVowelBase(sc.baseLower)) {
            const Tone t = (static_cast<int>(i) == tonePos) ? tone_ : Tone::None;
            out.push_back(ComposeVowel(sc.baseLower, sc.mark, t, sc.isUpper));
        } else {
            out.push_back(sc.isUpper ? ToAsciiUpper(sc.baseLower) : sc.baseLower);
        }
    }
    return out;
}

bool Syllable::ApplyTone(Tone t, char32_t triggerRaw, bool allowDoubleEscape) {
    if (!HasVowel()) {
        return false;
    }
    const char32_t triggerLower = ToAsciiLower(triggerRaw);
    // Gõ lặp cùng phím dấu -> bỏ dấu và chèn ký tự gốc (escape)
    if (allowDoubleEscape && tone_ == t && lastToneTrigger_ == triggerLower) {
        tone_ = Tone::None;
        lastToneTrigger_ = 0;
        AppendLiteral(triggerRaw);
        escaped_ = true;
        escapedAtLen_ = chars_.size();
        return true;
    }
    tone_ = t;
    lastToneTrigger_ = triggerLower;
    modified_ = true;
    return true;
}

bool Syllable::ClearTone() {
    if (tone_ == Tone::None) {
        return false;
    }
    tone_ = Tone::None;
    lastToneTrigger_ = 0;
    return true;
}

bool Syllable::ApplyCircumflex(char32_t targetBase, bool allowDoubleEscape, char32_t triggerChar) {
    // Tìm từ phải sang trái nguyên âm khớp (targetBase == 0 trong VNI/VIQR để khớp bất kỳ a/e/o nào)
    for (std::size_t i = chars_.size(); i-- > 0;) {
        auto& sc = chars_[i];
        if (sc.isDStroke) {
            continue;
        }
        const bool matchBase = (targetBase == 0)
            ? (sc.baseLower == U'a' || sc.baseLower == U'e' || sc.baseLower == U'o')
            : (sc.baseLower == targetBase);
        if (!matchBase) {
            continue;
        }
        // Trong Telex, chỉ áp dụng khi nguyên âm nằm liền kề cuối hoặc chỉ cách các nguyên âm (tránh 'banana' -> 'bâna')
        if (targetBase != 0 && i + 1 < chars_.size()) {
            const auto& next = chars_[i + 1];
            if (next.isDStroke || !IsPlainVowelBase(next.baseLower)) {
                return false;
            }
        }
        if (sc.mark == VowelMark::Circumflex) {
            if (allowDoubleEscape) {
                sc.mark = VowelMark::None;
                AppendLiteral(triggerChar);
                escaped_ = true;
                escapedAtLen_ = chars_.size();
                return true;
            }
            return false;
        }
        sc.mark = VowelMark::Circumflex;
        modified_ = true;
        return true;
    }
    return false;
}

bool Syllable::ApplyBreve(bool allowDoubleEscape, char32_t triggerChar) {
    for (std::size_t i = chars_.size(); i-- > 0;) {
        auto& sc = chars_[i];
        if (sc.isDStroke || sc.baseLower != U'a') {
            continue;
        }
        if (sc.mark == VowelMark::Breve) {
            if (allowDoubleEscape) {
                sc.mark = VowelMark::None;
                AppendLiteral(triggerChar);
                escaped_ = true;
                escapedAtLen_ = chars_.size();
                return true;
            }
            return false;
        }
        sc.mark = VowelMark::Breve;
        modified_ = true;
        return true;
    }
    return false;
}

bool Syllable::ApplyHorn(bool allowDoubleEscape, char32_t triggerChar) {
    // Trường hợp cụm "uo" / "uô" / "ưo" / "uơ" -> "ươ" (ưu tiên không đổi 'u' thuộc "qu")
    const auto v = ActiveVowelIndices();
    for (std::size_t k = 0; k + 1 < v.size(); ++k) {
        auto& c0 = chars_[v[k]];
        auto& c1 = chars_[v[k + 1]];
        if (c0.baseLower == U'u' && c1.baseLower == U'o') {
            if (c0.mark == VowelMark::Horn && c1.mark == VowelMark::Horn) {
                if (allowDoubleEscape) {
                    c0.mark = VowelMark::None;
                    c1.mark = VowelMark::None;
                    AppendLiteral(triggerChar);
                    escaped_ = true;
                escapedAtLen_ = chars_.size();
                    return true;
                }
                return false;
            }
            c0.mark = VowelMark::Horn;
            c1.mark = VowelMark::Horn;
            modified_ = true;
            return true;
        }
    }

    // Đơn lẻ 'o' hoặc 'u' (bỏ qua 'u' của phụ âm đầu "qu")
    for (std::size_t k = v.size(); k-- > 0;) {
        auto& sc = chars_[v[k]];
        if (sc.baseLower != U'o' && sc.baseLower != U'u') {
            continue;
        }
        if (sc.mark == VowelMark::Horn) {
            if (allowDoubleEscape) {
                sc.mark = VowelMark::None;
                AppendLiteral(triggerChar);
                escaped_ = true;
                escapedAtLen_ = chars_.size();
                return true;
            }
            return false;
        }
        sc.mark = VowelMark::Horn;
        modified_ = true;
        return true;
    }
    return false;
}

bool Syllable::ApplyDStroke(bool allowDoubleEscape, char32_t triggerChar) {
    // Chỉ xét phụ âm đầu 'd' (và với Telex/VIQR chỉ kích hoạt khi vừa gõ 'd' đầu tiên để tránh 'dad' -> 'đad')
    if (chars_.empty() || chars_[0].baseLower != U'd') {
        return false;
    }
    const bool isVniNine = (triggerChar == U'9');
    if (!chars_[0].isDStroke && !isVniNine && chars_.size() != 1) {
        return false;
    }
    if (chars_[0].isDStroke) {
        if (!isVniNine && chars_.size() != 1) {
            return false;
        }
        if (allowDoubleEscape) {
            chars_[0].isDStroke = false;
            AppendLiteral(triggerChar);
            escaped_ = true;
            escapedAtLen_ = chars_.size();
            return true;
        }
        return false;
    }
    chars_[0].isDStroke = true;
    modified_ = true;
    return true;
}

bool Syllable::TryApplyTelexW(char32_t rawCh, bool extendedW) {
    // 0. Ưu tiên xử lý 'ww' -> 'w' (CHỈ khi rawKeys là đúng "ww", tránh khớp nhầm "uww"!)
    if (extendedW && chars_.size() == 1 &&
        chars_.back().baseLower == U'u' && chars_.back().mark == VowelMark::Horn &&
        rawKeys_.size() == 2 && ToAsciiLower(rawKeys_[0]) == U'w') {
        chars_.back().baseLower = U'w';
        chars_.back().mark = VowelMark::None;
        escaped_ = true;
        escapedAtLen_ = chars_.size();
        return true;
    }

    // 1. Cụm "uo" -> "ươ"
    const auto v = ActiveVowelIndices();
    for (std::size_t k = 0; k + 1 < v.size(); ++k) {
        if (chars_[v[k]].baseLower == U'u' && chars_[v[k + 1]].baseLower == U'o') {
            return ApplyHorn(true, rawCh);
        }
    }

    // 2. Nếu có 'a' (ưu tiên 'ă' trong 'oa'/'ua') -> 'ă'
    for (std::size_t k = v.size(); k-- > 0;) {
        if (chars_[v[k]].baseLower == U'a') {
            return ApplyBreve(true, rawCh);
        }
    }

    // 3. Nếu có 'o' hoặc 'u' (bỏ qua 'u' trong 'qu') -> 'ơ' / 'ư'
    for (std::size_t k = v.size(); k-- > 0;) {
        const char32_t b = chars_[v[k]].baseLower;
        if (b == U'o' || b == U'u') {
            return ApplyHorn(true, rawCh);
        }
    }

    // 4. Telex mở rộng: 'w' đứng riêng / sau phụ âm đầu -> 'ư'
    if (extendedW) {
        SyllableChar sc{};
        sc.baseLower = U'u';
        sc.mark = VowelMark::Horn;
        sc.isUpper = IsAsciiUpper(rawCh);
        chars_.push_back(sc);
        modified_ = true;
        return true;
    }

    return false;
}

bool Syllable::TryApplyTelexDouble(char32_t rawCh) {
    const char32_t lower = ToAsciiLower(rawCh);
    if (lower == U'a' || lower == U'e' || lower == U'o') {
        return ApplyCircumflex(lower, true, rawCh);
    }
    if (lower == U'd') {
        return ApplyDStroke(true, rawCh);
    }
    return false;
}

bool Syllable::TryApplyVniDigit(char32_t rawCh) {
    Tone t{};
    if (IsToneCharVni(rawCh, t)) {
        return ApplyTone(t, rawCh, true);
    }
    switch (rawCh) {
        case U'0': return ClearTone();
        case U'6': return ApplyCircumflex(0, true, rawCh);
        case U'7': return ApplyHorn(true, rawCh);
        case U'8': return ApplyBreve(true, rawCh);
        case U'9': return ApplyDStroke(true, rawCh);
        default:   return false;
    }
}

bool Syllable::TryApplyViqrChar(char32_t rawCh) {
    Tone t{};
    if (IsToneCharViqr(rawCh, t)) {
        // Nếu đã có dấu khác, trong VIQR dấu '.' / '?' có thể là dấu câu — chỉ hoàn nguyên khi trùng
        if (tone_ != Tone::None && tone_ != t) {
            return false;
        }
        return ApplyTone(t, rawCh, true);
    }
    switch (rawCh) {
        case U'^': return ApplyCircumflex(0, true, rawCh);
        case U'(': return ApplyBreve(true, rawCh);
        case U'+':
        case U'*': return ApplyHorn(true, rawCh);
        case U'd':
        case U'D': return ApplyDStroke(true, rawCh);
        default:   return false;
    }
}

bool Syllable::PushKey(char32_t ch, const EngineConfig& cfg) {
    // VIQR: phím '\' thoát ký tự kế tiếp
    if (cfg.inputMethod == InputMethod::VIQR) {
        if (viqrNextLiteral_) {
            viqrNextLiteral_ = false;
            rawKeys_.push_back(ch);
            AppendLiteral(ch);
            return true;
        }
        if (ch == U'\\') {
            viqrNextLiteral_ = true;
            rawKeys_.push_back(ch);
            return false;
        }
    }

    rawKeys_.push_back(ch);

    if (escaped_) {
        AppendLiteral(ch);
        return true;
    }

    const auto markAdjacentIfEscaped = [&]() noexcept {
        if (escaped_ && rawKeys_.size() >= 2 &&
            ToAsciiLower(rawKeys_[rawKeys_.size() - 1]) == ToAsciiLower(rawKeys_[rawKeys_.size() - 2])) {
            adjacentEscaped_ = true;
        }
    };

    const char32_t lower = ToAsciiLower(ch);

    if (cfg.inputMethod == InputMethod::Telex) {
        if (lower == U'w' && TryApplyTelexW(ch, cfg.extendedTelexW)) {
            markAdjacentIfEscaped();
            return true;
        }
        if ((lower == U'a' || lower == U'e' || lower == U'o' || lower == U'd') &&
            TryApplyTelexDouble(ch)) {
            markAdjacentIfEscaped();
            return true;
        }
        Tone t{};
        if (IsToneCharTelex(lower, t) && ApplyTone(t, ch, true)) {
            markAdjacentIfEscaped();
            return true;
        }
        if (lower == U'z' && ClearTone()) {
            return true;
        }
        AppendLiteral(ch);
        return true;
    }

    if (cfg.inputMethod == InputMethod::VNI) {
        if (TryApplyVniDigit(ch)) {
            markAdjacentIfEscaped();
            return true;
        }
        AppendLiteral(ch);
        return true;
    }

    if (cfg.inputMethod == InputMethod::VIQR) {
        if (TryApplyViqrChar(ch)) {
            markAdjacentIfEscaped();
            return true;
        }
        AppendLiteral(ch);
        return true;
    }

    AppendLiteral(ch);
    return true;
}

bool Syllable::PopChar() {
    if (chars_.empty()) {
        return false;
    }
    chars_.pop_back();
    if (!rawKeys_.empty()) {
        rawKeys_.pop_back();
    }
    if (chars_.empty()) {
        Clear();
        return true;
    }
    // Nếu không còn nguyên âm thì bỏ dấu thanh đang treo
    if (!HasVowel()) {
        tone_ = Tone::None;
        lastToneTrigger_ = 0;
    }
    return true;
}

} // namespace vunikey
