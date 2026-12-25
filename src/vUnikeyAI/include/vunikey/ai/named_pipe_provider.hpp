#pragma once

#include "vunikey/ai/ai_protocol.hpp"
#include "vunikey/suggestion_if.hpp"

#include <atomic>
#include <mutex>
#include <string>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace vunikey::ai {

// Triển khai ISuggestionProvider bất đồng bộ qua Windows Named Pipe (P7-01 + P7-03).
// Luồng gõ phím chỉ ghi vào slot atomic/mutex siêu nhẹ (< 5µs), tuyệt đối không bao giờ chờ I/O AI.
class NamedPipeSuggestionProvider final : public ISuggestionProvider {
public:
    NamedPipeSuggestionProvider() = default;
    ~NamedPipeSuggestionProvider() override;

    NamedPipeSuggestionProvider(const NamedPipeSuggestionProvider&) = delete;
    NamedPipeSuggestionProvider& operator=(const NamedPipeSuggestionProvider&) = delete;

    void Start(const AiBridgeConfig& config);
    void Stop() noexcept;
    void UpdateConfig(const AiBridgeConfig& config);

    // Kiểm tra nhanh Named Pipe của NAHA AI Brains có đang lắng nghe không (dùng cho nút Kiểm tra trong UI)
    static bool ProbePipeAvailable(const std::string& pipeNameUtf8, bool localOnly, DWORD timeoutMs = 150) noexcept;

    void RequestSuggestions(const SuggestionContext& ctx, Callback cb) override;
    void CancelPending() override;

private:
    struct PendingRequest {
        uint64_t seq = 0;
        SuggestionContext ctx{};
        Callback cb;
        bool valid = false;
    };

    mutable std::mutex mutex_;
    AiBridgeConfig config_{};
    PendingRequest pending_{};
    std::atomic<uint64_t> latestSeq_{0};
    std::atomic<bool> stopping_{false};
    HANDLE wakeEvent_ = nullptr;
    HANDLE workerThread_ = nullptr;

    static DWORD WINAPI WorkerThreadProc(LPVOID param);
    void WorkerLoop();
    bool QueryPipeOnce(const AiBridgeConfig& cfg, uint64_t seq, const SuggestionContext& ctx,
                       std::vector<SuggestionItem>& outItems);
};

} // namespace vunikey::ai
