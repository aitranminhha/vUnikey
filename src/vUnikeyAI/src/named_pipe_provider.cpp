#include "vunikey/ai/named_pipe_provider.hpp"

#include <utility>

namespace vunikey::ai {

namespace {

std::wstring Utf8ToWideStr(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

} // namespace

NamedPipeSuggestionProvider::~NamedPipeSuggestionProvider() {
    Stop();
}

void NamedPipeSuggestionProvider::Start(const AiBridgeConfig& config) {
    Stop();
    {
        std::lock_guard<std::mutex> lock(mutex_);
        config_ = config;
        pending_ = {};
    }
    if (!config.enabled) {
        return;
    }
    stopping_.store(false, std::memory_order_release);
    wakeEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!wakeEvent_) {
        return;
    }
    workerThread_ = CreateThread(nullptr, 0, WorkerThreadProc, this, 0, nullptr);
    if (!workerThread_) {
        CloseHandle(wakeEvent_);
        wakeEvent_ = nullptr;
    }
}

void NamedPipeSuggestionProvider::Stop() noexcept {
    stopping_.store(true, std::memory_order_release);
    latestSeq_.fetch_add(1, std::memory_order_acq_rel);
    if (wakeEvent_) {
        SetEvent(wakeEvent_);
    }
    if (workerThread_) {
        WaitForSingleObject(workerThread_, 1000);
        CloseHandle(workerThread_);
        workerThread_ = nullptr;
    }
    if (wakeEvent_) {
        CloseHandle(wakeEvent_);
        wakeEvent_ = nullptr;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    pending_ = {};
}

void NamedPipeSuggestionProvider::UpdateConfig(const AiBridgeConfig& config) {
    const bool needStart = config.enabled && !workerThread_;
    const bool needStop = !config.enabled && workerThread_ != nullptr;
    if (needStop) {
        Stop();
        std::lock_guard<std::mutex> lock(mutex_);
        config_ = config;
        return;
    }
    if (needStart) {
        Start(config);
        return;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    config_ = config;
}

bool NamedPipeSuggestionProvider::ProbePipeAvailable(
    const std::string& pipeNameUtf8, bool localOnly, DWORD timeoutMs) noexcept {
    if (pipeNameUtf8.empty()) return false;
    if (localOnly && !IsLocalOnlyPipeName(pipeNameUtf8)) return false;
    const std::wstring wPipe = Utf8ToWideStr(pipeNameUtf8);
    if (wPipe.empty()) return false;
    return WaitNamedPipeW(wPipe.c_str(), timeoutMs) != FALSE;
}

void NamedPipeSuggestionProvider::RequestSuggestions(const SuggestionContext& ctx, Callback cb) {
    // Luôn bảo vệ ở lớp đầu tiên: không bao giờ gửi dữ liệu ô nhạy cảm/mật khẩu
    if (ctx.isSensitiveField || ctx.currentWord.empty()) {
        CancelPending();
        return;
    }

    const uint64_t seq = latestSeq_.fetch_add(1, std::memory_order_acq_rel) + 1;
    bool awake = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!config_.enabled || !workerThread_) {
            return;
        }
        pending_.seq = seq;
        pending_.ctx = ctx;
        pending_.cb = std::move(cb);
        pending_.valid = true;
        awake = true;
    }
    if (awake && wakeEvent_) {
        SetEvent(wakeEvent_);
    }
}

void NamedPipeSuggestionProvider::CancelPending() {
    latestSeq_.fetch_add(1, std::memory_order_acq_rel);
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.valid = false;
    pending_.cb = nullptr;
}

DWORD WINAPI NamedPipeSuggestionProvider::WorkerThreadProc(LPVOID param) {
    auto* self = static_cast<NamedPipeSuggestionProvider*>(param);
    if (self) {
        self->WorkerLoop();
    }
    return 0;
}

bool NamedPipeSuggestionProvider::QueryPipeOnce(
    const AiBridgeConfig& cfg, uint64_t seq, const SuggestionContext& ctx,
    std::vector<SuggestionItem>& outItems) {

    outItems.clear();
    if (!cfg.enabled || ctx.isSensitiveField) {
        return false;
    }
    if (cfg.localOnly && !IsLocalOnlyPipeName(cfg.pipeName)) {
        return false;
    }

    const std::wstring wPipe = Utf8ToWideStr(cfg.pipeName);
    if (wPipe.empty()) {
        return false;
    }

    const DWORD waitMs = (cfg.timeoutMs >= 30 && cfg.timeoutMs <= 2000) ? cfg.timeoutMs : 180;
    if (!WaitNamedPipeW(wPipe.c_str(), waitMs)) {
        return false;
    }

    HANDLE hPipe = CreateFileW(
        wPipe.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr);
    if (hPipe == INVALID_HANDLE_VALUE) {
        return false;
    }

    const std::string payload = SerializeAiRequest(seq, ctx, cfg.localOnly);
    DWORD written = 0;
    bool ok = WriteFile(hPipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr) != FALSE;

    std::string response;
    if (ok && written == payload.size()) {
        char buf[1024];
        DWORD bytesRead = 0;
        while (response.size() < 16384 &&
               ReadFile(hPipe, buf, sizeof(buf), &bytesRead, nullptr) != FALSE &&
               bytesRead > 0) {
            response.append(buf, bytesRead);
            if (response.find('\n') != std::string::npos) {
                break;
            }
        }
    }

    CloseHandle(hPipe);

    if (response.empty()) {
        return false;
    }
    outItems = ParseAiResponse(response);
    return !outItems.empty();
}

void NamedPipeSuggestionProvider::WorkerLoop() {
    while (!stopping_.load(std::memory_order_acquire)) {
        const DWORD waitRes = WaitForSingleObject(wakeEvent_, INFINITE);
        if (stopping_.load(std::memory_order_acquire)) {
            break;
        }
        if (waitRes != WAIT_OBJECT_0) {
            continue;
        }

        // Debounce 65ms để người gõ nhanh 100 WPM không tạo request dư thừa
        Sleep(65);
        if (stopping_.load(std::memory_order_acquire)) {
            break;
        }

        PendingRequest job{};
        AiBridgeConfig cfg{};
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!pending_.valid || !config_.enabled) {
                continue;
            }
            job = std::move(pending_);
            pending_.valid = false;
            cfg = config_;
        }

        if (job.seq != latestSeq_.load(std::memory_order_acquire)) {
            continue;
        }

        std::vector<SuggestionItem> items;
        if (QueryPipeOnce(cfg, job.seq, job.ctx, items)) {
            // Bỏ qua kết quả cũ nếu người dùng đã gõ thêm phím trong lúc chờ AI
            if (job.seq == latestSeq_.load(std::memory_order_acquire) && job.cb) {
                job.cb(std::move(items));
            }
        }
    }
}

} // namespace vunikey::ai
