#pragma once

#include <functional>
#include <string>
#include <vector>

namespace vunikey {

struct SuggestionContext {
    std::u16string currentWord;
    std::u16string precedingText;   // Chỉ gửi khi người dùng bật opt-in AI
    bool isSensitiveField = false;  // Luôn false-guard / bỏ qua nếu true
};

struct SuggestionItem {
    std::u16string text;
    std::u16string reason;
    float confidence = 0.0f;
};

// Hợp đồng giao tiếp bất đồng bộ cho NAHA AI Brains (Giai đoạn 7)
// Triển khai thực tế chạy out-of-process qua Named Pipe để không bao giờ chặn luồng phím.
class ISuggestionProvider {
public:
    using Callback = std::function<void(std::vector<SuggestionItem>)>;
    virtual ~ISuggestionProvider() = default;

    virtual void RequestSuggestions(const SuggestionContext& ctx, Callback cb) = 0;
    virtual void CancelPending() = 0;
};

} // namespace vunikey
