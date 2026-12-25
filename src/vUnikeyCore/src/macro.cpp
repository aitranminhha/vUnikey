#include "vunikey/macro.hpp"
#include "vunikey/utf.hpp"

#include <algorithm>
#include <sstream>

namespace vunikey {

namespace {

std::string ToLowerUtf8(std::string_view s) {
    std::u32string u = Utf8ToUtf32(s);
    for (char32_t& ch : u) {
        ch = ToLowerVi(ch);
    }
    return Utf32ToUtf8(u);
}

std::string_view Trim(std::string_view sv) noexcept {
    while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r')) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r')) {
        sv.remove_suffix(1);
    }
    return sv;
}

bool IsAllUpper(std::u32string_view word) noexcept {
    bool hasLetter = false;
    for (char32_t ch : word) {
        if (IsVietnameseLetter(ch)) {
            hasLetter = true;
            if (!IsUpperVi(ch)) {
                return false;
            }
        }
    }
    return hasLetter;
}

bool IsFirstUpperOnly(std::u32string_view word) noexcept {
    if (word.empty() || !IsUpperVi(word[0])) {
        return false;
    }
    for (std::size_t i = 1; i < word.size(); ++i) {
        if (IsVietnameseLetter(word[i]) && IsUpperVi(word[i])) {
            return false;
        }
    }
    return true;
}

} // namespace

void MacroTable::Clear() noexcept {
    entries_.clear();
}

void MacroTable::Set(std::string_view keyUtf8, std::string_view valueUtf8) {
    if (keyUtf8.empty()) {
        return;
    }
    const std::string lowerKey = ToLowerUtf8(keyUtf8);
    entries_[lowerKey] = MacroEntry{ std::string(keyUtf8), std::string(valueUtf8) };
}

bool MacroTable::Remove(std::string_view keyUtf8) {
    return entries_.erase(ToLowerUtf8(keyUtf8)) > 0;
}

std::vector<MacroEntry> MacroTable::List() const {
    std::vector<MacroEntry> out;
    out.reserve(entries_.size());
    for (const auto& [_, entry] : entries_) {
        out.push_back(entry);
    }
    std::sort(out.begin(), out.end(), [](const MacroEntry& a, const MacroEntry& b) {
        return a.key < b.key;
    });
    return out;
}

bool MacroTable::TryExpand(std::u32string_view typedWord, std::u32string& outExpanded) const {
    if (typedWord.empty() || entries_.empty()) {
        return false;
    }
    std::u32string lower;
    lower.reserve(typedWord.size());
    for (char32_t ch : typedWord) {
        lower.push_back(ToLowerVi(ch));
    }
    const auto it = entries_.find(Utf32ToUtf8(lower));
    if (it == entries_.end()) {
        return false;
    }

    std::u32string val = Utf8ToUtf32(it->second.value);
    if (typedWord.size() >= 2 && IsAllUpper(typedWord)) {
        for (char32_t& ch : val) {
            ch = ToUpperVi(ch);
        }
    } else if (IsFirstUpperOnly(typedWord) && !val.empty()) {
        val[0] = ToUpperVi(val[0]);
    }
    outExpanded = std::move(val);
    return true;
}

std::size_t MacroTable::LoadFromText(std::string_view utf8Content) {
    std::size_t count = 0;
    std::size_t pos = 0;
    // Bỏ qua UTF-8 BOM nếu có
    if (utf8Content.size() >= 3 &&
        static_cast<uint8_t>(utf8Content[0]) == 0xEF &&
        static_cast<uint8_t>(utf8Content[1]) == 0xBB &&
        static_cast<uint8_t>(utf8Content[2]) == 0xBF) {
        utf8Content.remove_prefix(3);
    }
    while (pos <= utf8Content.size()) {
        const std::size_t nl = utf8Content.find('\n', pos);
        std::string_view line = (nl == std::string_view::npos)
            ? utf8Content.substr(pos)
            : utf8Content.substr(pos, nl - pos);
        line = Trim(line);
        if (!line.empty() && line.front() != ';' && line.front() != '#') {
            // Tương thích UniKey (key:value), INI (key=value), TSV (key\tvalue)
            std::size_t sep = line.find(':');
            if (sep == std::string_view::npos) sep = line.find('=');
            if (sep == std::string_view::npos) sep = line.find('\t');
            if (sep != std::string_view::npos && sep > 0) {
                const auto k = Trim(line.substr(0, sep));
                const auto v = Trim(line.substr(sep + 1));
                if (!k.empty()) {
                    Set(k, v);
                    ++count;
                }
            }
        }
        if (nl == std::string_view::npos) {
            break;
        }
        pos = nl + 1;
    }
    return count;
}

std::string MacroTable::SaveToText() const {
    std::string out = ";vUnikey Macro File (UTF-8, UniKey-compatible)\n";
    for (const auto& entry : List()) {
        out += entry.key;
        out.push_back(':');
        out += entry.value;
        out.push_back('\n');
    }
    return out;
}

} // namespace vunikey
