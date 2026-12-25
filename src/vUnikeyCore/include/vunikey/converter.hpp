#pragma once

#include "vunikey/types.hpp"

#include <string>
#include <string_view>

namespace vunikey {

enum class CaseTransform : uint8_t {
    None,
    Upper,
    Lower,
    Title,
};

struct ConvertOptions {
    bool stripDiacritics = false;
    CaseTransform caseTransform = CaseTransform::None;
    bool tcvn3SourceIsUpperFont = false; // true nếu nguồn là font chữ hoa .VnTimeH
};

struct ConvertResult {
    std::string data;                  // UTF-8 cho NFC/NFD; chuỗi byte 8-bit cho TCVN3/VNI Windows
    bool tcvn3RequiresUpperFont = false; // true nếu đích là TCVN3 và có chữ hoa có dấu (cần .VnTimeH)
};

// Chuyển chuỗi Unicode NFC (UTF-32) sang dạng đích
std::u32string NfcToNfd(std::u32string_view nfc);
std::u32string NfdToNfc(std::u32string_view nfd);

ConvertResult EncodeFromNfc(std::u32string_view nfc, Encoding target);
std::u32string DecodeToNfc(std::string_view input, Encoding source, bool tcvn3SourceIsUpperFont = false);

// Chuyển đổi trực tiếp giữa bất kỳ cặp bảng mã nào trong 4 bảng mã v1.0
ConvertResult ConvertText(std::string_view input, Encoding source, Encoding target, const ConvertOptions& opts = {});

// Biến đổi chữ hoa/thường tiếng Việt chuẩn xác
std::u32string ApplyCaseTransform(std::u32string_view input, CaseTransform mode);

} // namespace vunikey
