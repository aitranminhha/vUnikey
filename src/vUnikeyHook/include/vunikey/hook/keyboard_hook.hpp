#pragma once

#include "vunikey/ai/named_pipe_provider.hpp"
#include "vunikey/engine.hpp"
#include "vunikey/hook/app_settings.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace vunikey::hook {

// Thông điệp nội bộ gửi bất đồng bộ từ Hook về cửa sổ vUnikeyUI
inline constexpr UINT WM_APP_MODE_CHANGED      = WM_APP + 101; // wParam = 1 (V) / 0 (E)
inline constexpr UINT WM_APP_CONVERT_CLIPBOARD = WM_APP + 102; // Ctrl+Shift+F6
inline constexpr UINT WM_APP_TCVN3_UPPER_WARN  = WM_APP + 103; // Gặp chữ hoa có dấu TCVN3 (.VnTimeH)
inline constexpr UINT WM_APP_AI_SUGGESTIONS    = WM_APP + 104; // Có danh sách gợi ý mới từ NAHA AI Brains
inline constexpr UINT WM_APP_AI_HIDE           = WM_APP + 105; // Ẩn popup gợi ý AI
inline constexpr UINT WM_APP_AI_PICK           = WM_APP + 106; // wParam = index (0..2) khi bấm Alt+1..3

class KeyboardHook {
public:
    static KeyboardHook& Instance() noexcept;

    bool Start(HWND notifyHwnd, const AppSettings& initialSettings);
    void Stop() noexcept;

    void UpdateSettings(const AppSettings& settings);
    [[nodiscard]] AppSettings GetSettings() const;

    void SetVietnameseEnabled(bool enabled, bool savePerApp = false);
    [[nodiscard]] bool IsVietnameseEnabled() const noexcept;

    bool LoadMacrosFromFile(const std::string& utf8Path);
    void ResetEngine() noexcept;

    // Giao tiếp với SuggestionPopup của vUnikeyUI (P7-02)
    [[nodiscard]] std::vector<SuggestionItem> TakePendingAiSuggestions();
    void SetAiPopupVisible(bool visible) noexcept;
    void CommitAiSuggestion(const std::u16string& suggestionUtf16);

    // Xử lý sự kiện từ Win32 callbacks (internal)
    LRESULT OnKeyboardEvent(int nCode, WPARAM wParam, LPARAM lParam);
    LRESULT OnMouseEvent(int nCode, WPARAM wParam, LPARAM lParam);
    void OnWinEvent(DWORD event, HWND hwnd);

private:
    KeyboardHook() = default;
    ~KeyboardHook();

    KeyboardHook(const KeyboardHook&) = delete;
    KeyboardHook& operator=(const KeyboardHook&) = delete;

    mutable std::mutex mutex_;
    Engine engine_{};
    AppSettings settings_{};
    HWND notifyHwnd_ = nullptr;
    HHOOK kbHook_ = nullptr;
    HHOOK mouseHook_ = nullptr;
    HWINEVENTHOOK winEventHook_ = nullptr;

    // Chặn tuyệt đối re-entrancy khi đang gửi SendInput
    std::atomic<bool> sending_{false};
    std::atomic<bool> aiPopupVisible_{false};

    // Cầu nối bất đồng bộ NAHA AI Brains (P7-01 / P7-03)
    vunikey::ai::NamedPipeSuggestionProvider aiProvider_{};
    std::vector<SuggestionItem> pendingAiItems_{};
    std::u16string lastAiWord_{};
    bool isSensitiveWindowForAi_ = false;

    // Theo dõi chính xác từng phím Shift trái/phải & phím bổ trợ
    bool ctrlDown_ = false;
    bool leftShiftDown_ = false;
    bool rightShiftDown_ = false;
    bool shiftDown_ = false;
    bool altDown_ = false;
    bool winDown_ = false;
    bool ctrlShiftChordActive_ = false;
    bool otherKeyDuringChord_ = false;
    bool shiftOnlyCandidate_ = false;
    bool lastEventWasSyntheticAlt_ = false;
    bool warnedTcvn3Upper_ = false;

    std::string activeExeLower_{};
    DWORD activePid_ = 0;
    HWND lastRootHwnd_ = nullptr;
    bool likelyInBrowserOmnibox_ = false; // true sau Ctrl+L / Alt+D / F6 / Ctrl+T / click vùng thanh địa chỉ
    bool isFullscreenGame_ = false;       // true khi foreground là game Direct3D toàn màn hình (P5-06)

    void UpdateActiveProcess(bool applySmartSwitch);
    void ToggleVietnameseAndNotify();
    void DispatchAiSuggestionAsync(const std::u16string& currentWord);
};

} // namespace vunikey::hook
