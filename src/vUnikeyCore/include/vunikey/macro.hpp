#pragma once

#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace vunikey {

struct MacroEntry {
    std::string key;    // UTF-8 (thường hóa khi tra cứu)
    std::string value;  // UTF-8
};

// Engine gõ tắt (Macro) hỗ trợ giữ kiểu chữ (ko -> không, Ko -> Không, KO -> KHÔNG)
// và tương thích định dạng file .txt của UniKey (key:value hoặc key=value).
class MacroTable {
public:
    void Clear() noexcept;
    void Set(std::string_view keyUtf8, std::string_view valueUtf8);
    bool Remove(std::string_view keyUtf8);
    [[nodiscard]] std::size_t Size() const noexcept { return entries_.size(); }
    [[nodiscard]] std::vector<MacroEntry> List() const;

    // Tra cứu và áp dụng kiểu chữ theo từ gốc người dùng gõ (keyU32)
    [[nodiscard]] bool TryExpand(std::u32string_view typedWord, std::u32string& outExpanded) const;

    // Đọc/ghi định dạng file UTF-8 (hỗ trợ header ;;DO NOT DELETE... của UniKey)
    std::size_t LoadFromText(std::string_view utf8Content);
    [[nodiscard]] std::string SaveToText() const;

private:
    std::unordered_map<std::string, MacroEntry> entries_; // key = lowercase UTF-8
};

} // namespace vunikey
