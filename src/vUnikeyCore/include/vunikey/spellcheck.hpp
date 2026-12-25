#pragma once

#include "vunikey/types.hpp"
#include "vunikey/utf.hpp"

#include <string>
#include <string_view>

namespace vunikey {

// Kiểm tra âm tiết tiếng Việt (dạng NFC UTF-32) có hợp lệ theo âm vị học tiếng Việt không.
// allowOpenToneForStops = true khi người dùng đang gõ dở giữa chừng (chưa nhấn dấu sắc/nặng).
bool IsValidVietnameseSyllable(std::u32string_view wordNfc, bool allowIncomplete = false);

// Kiểm tra phụ âm đầu hợp lệ
bool IsValidOnset(std::string_view onsetAsciiLower) noexcept;

// Kiểm tra phụ âm cuối hợp lệ
bool IsValidCoda(std::string_view codaAsciiLower) noexcept;

// Kiểm tra một ký tự ASCII có phải ký tự phân tách từ (Space, Enter, dấu câu...)
bool IsWordSeparator(char32_t ch) noexcept;

} // namespace vunikey
