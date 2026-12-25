#pragma once

#include "vunikey/suggestion_if.hpp"
#include "vunikey/utf.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace vunikey::ai {

inline constexpr const char* kDefaultPipeName = R"(\\.\pipe\NahaAiBrains_vUnikey_v1)";

struct AiBridgeConfig {
    bool enabled = false;                 // Mặc định TẮT (Opt-in 100% tôn trọng quyền riêng tư)
    bool localOnly = true;                // Chỉ cho phép Named Pipe nội bộ (\\.\pipe\...)
    bool blockSensitiveApps = true;       // Tự chặn ở app mật khẩu / ngân hàng / trình duyệt ẩn danh
    uint32_t timeoutMs = 180;             // Thời gian chờ tối đa trên worker thread (không chặn phím)
    std::string pipeName = kDefaultPipeName;
};

// Kiểm tra đường dẫn Named Pipe có đúng chuẩn local-only trên máy cục bộ hay không (\\.\pipe\...)
// Từ chối mọi pipe mạng từ xa (\\server\pipe\...) khi chế độ Local-only đang bật.
inline bool IsLocalOnlyPipeName(std::string_view pipeName) noexcept {
    constexpr std::string_view kLocalPrefix = R"(\\.\pipe\)";
    if (pipeName.size() <= kLocalPrefix.size()) {
        return false;
    }
    if (pipeName.substr(0, kLocalPrefix.size()) != kLocalPrefix) {
        return false;
    }
    const std::string_view tail = pipeName.substr(kLocalPrefix.size());
    return tail.find('\\') == std::string_view::npos &&
           tail.find('/') == std::string_view::npos &&
           tail.find("..") == std::string_view::npos;
}

inline std::string AsciiLower(std::string_view input) {
    std::string out(input);
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) {
        return static_cast<char>((c >= 'A' && c <= 'Z') ? (c + 32) : c);
    });
    return out;
}

// Bộ lọc quyền riêng tư P7-03 (thuần C++ để chạy Unit Test đa nền tảng):
// Chặn gửi ngữ cảnh sang AI khi đang ở trình quản lý mật khẩu, Remote Desktop,
// tab ẩn danh trình duyệt hoặc trang ngân hàng/đăng nhập.
inline bool IsSensitiveWindowOrProcess(std::string_view exeNameLower, std::string_view windowTitleUtf8) {
    static constexpr auto kSensitiveProcs = std::to_array<std::string_view>({
        "keepass.exe",
        "keepassxc.exe",
        "1password.exe",
        "bitwarden.exe",
        "lastpass.exe",
        "enpass.exe",
        "dashlane.exe",
        "mstsc.exe",
        "putty.exe",
        "pageant.exe",
        "credentialuibroker.exe",
    });

    const std::string exe = AsciiLower(exeNameLower);
    for (std::string_view p : kSensitiveProcs) {
        if (exe == p) {
            return true;
        }
    }

    if (windowTitleUtf8.empty()) {
        return false;
    }

    const std::string title = AsciiLower(windowTitleUtf8);
    static constexpr auto kSensitiveKeywords = std::to_array<std::string_view>({
        "inprivate",
        "incognito",
        "private browsing",
        "ẩn danh",
        "duyệt riêng tư",
        "ngân hàng",
        "internet banking",
        "ebanking",
        "e-banking",
        "vietcombank",
        "techcombank",
        "vietinbank",
        "bidv",
        "tpbank",
        "mbbank",
        "vpbank",
        "sacombank",
        "agribank",
        "password",
        "mật khẩu",
        "sign in",
        "log in",
        "đăng nhập",
        "xác thực otp",
    });

    for (std::string_view kw : kSensitiveKeywords) {
        if (title.find(kw) != std::string::npos) {
            return true;
        }
    }
    return false;
}

inline std::string EscapeJsonString(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    static constexpr char kHex[] = "0123456789abcdef";
                    buf[0] = '\\'; buf[1] = 'u'; buf[2] = '0'; buf[3] = '0';
                    buf[4] = kHex[(c >> 4) & 0xF];
                    buf[5] = kHex[c & 0xF];
                    buf[6] = '\0';
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

// Đóng gói yêu cầu gợi ý thành 1 dòng JSON-Lines UTF-8 gửi qua Named Pipe
inline std::string SerializeAiRequest(uint64_t requestId, const SuggestionContext& ctx, bool localOnly) {
    const std::string wordUtf8 = Utf16ToUtf8(ctx.currentWord);
    const std::string prevUtf8 = Utf16ToUtf8(ctx.precedingText);
    std::string line = "{\"v\":1,\"req_id\":";
    line += std::to_string(requestId);
    line += ",\"local_only\":";
    line += localOnly ? "true" : "false";
    line += ",\"word\":\"";
    line += EscapeJsonString(wordUtf8);
    line += "\",\"preceding\":\"";
    line += EscapeJsonString(prevUtf8);
    line += "\"}\n";
    return line;
}

namespace detail {

inline bool ExtractJsonStringAt(std::string_view json, std::size_t from, std::string_view key,
                                std::string& outVal, std::size_t& outEndPos) {
    const std::string pat = std::string("\"") + std::string(key) + "\"";
    const std::size_t pos = json.find(pat, from);
    if (pos == std::string_view::npos) return false;
    const std::size_t colon = json.find(':', pos + pat.size());
    if (colon == std::string_view::npos) return false;
    const std::size_t q1 = json.find('"', colon + 1);
    if (q1 == std::string_view::npos) return false;

    std::string val;
    std::size_t i = q1 + 1;
    for (; i < json.size(); ++i) {
        const char c = json[i];
        if (c == '\\' && i + 1 < json.size()) {
            const char nxt = json[++i];
            switch (nxt) {
                case '"':  val.push_back('"');  break;
                case '\\': val.push_back('\\'); break;
                case '/':  val.push_back('/');  break;
                case 'n':  val.push_back('\n'); break;
                case 'r':  val.push_back('\r'); break;
                case 't':  val.push_back('\t'); break;
                default:   val.push_back(nxt);  break;
            }
        } else if (c == '"') {
            outVal = std::move(val);
            outEndPos = i + 1;
            return true;
        } else {
            val.push_back(c);
        }
    }
    return false;
}

inline float ExtractJsonFloat(std::string_view obj, std::string_view key, float fallback) {
    const std::string pat = std::string("\"") + std::string(key) + "\"";
    const std::size_t pos = obj.find(pat);
    if (pos == std::string_view::npos) return fallback;
    const std::size_t colon = obj.find(':', pos + pat.size());
    if (colon == std::string_view::npos) return fallback;
    std::size_t p = colon + 1;
    while (p < obj.size() && (obj[p] == ' ' || obj[p] == '\t')) ++p;
    if (p >= obj.size()) return fallback;
    std::string numStr;
    while (p < obj.size() &&
           ((obj[p] >= '0' && obj[p] <= '9') || obj[p] == '.' || obj[p] == '-' || obj[p] == '+')) {
        numStr.push_back(obj[p++]);
    }
    if (numStr.empty()) return fallback;
    return static_cast<float>(std::atof(numStr.c_str()));
}

} // namespace detail

// Giải mã phản hồi JSON-Lines từ NAHA AI Brains thành danh sách tối đa 5 gợi ý
inline std::vector<SuggestionItem> ParseAiResponse(std::string_view jsonLine) {
    std::vector<SuggestionItem> result;
    const std::size_t arrKey = jsonLine.find("\"suggestions\"");
    if (arrKey == std::string_view::npos) {
        return result;
    }
    const std::size_t lb = jsonLine.find('[', arrKey);
    if (lb == std::string_view::npos) {
        return result;
    }

    std::size_t pos = lb + 1;
    while (pos < jsonLine.size() && result.size() < 5) {
        const std::size_t ob = jsonLine.find('{', pos);
        if (ob == std::string_view::npos) break;
        // Tìm dấu '}' kết thúc object (bỏ qua dấu '}' nằm trong chuỗi trích dẫn)
        bool inStr = false;
        std::size_t cb = std::string_view::npos;
        for (std::size_t i = ob + 1; i < jsonLine.size(); ++i) {
            if (jsonLine[i] == '\\' && inStr) {
                ++i;
                continue;
            }
            if (jsonLine[i] == '"') {
                inStr = !inStr;
            } else if (!inStr && jsonLine[i] == '}') {
                cb = i;
                break;
            }
        }
        if (cb == std::string_view::npos) break;

        const std::string_view obj = jsonLine.substr(ob, cb - ob + 1);
        std::string textUtf8;
        std::size_t endPos = 0;
        if (detail::ExtractJsonStringAt(obj, 0, "text", textUtf8, endPos) && !textUtf8.empty()) {
            SuggestionItem item{};
            item.text = Utf8ToUtf16(textUtf8);
            std::string reasonUtf8;
            if (detail::ExtractJsonStringAt(obj, 0, "reason", reasonUtf8, endPos)) {
                item.reason = Utf8ToUtf16(reasonUtf8);
            }
            item.confidence = detail::ExtractJsonFloat(obj, "score", 0.5f);
            result.push_back(std::move(item));
        }
        pos = cb + 1;
    }
    return result;
}

} // namespace vunikey::ai
