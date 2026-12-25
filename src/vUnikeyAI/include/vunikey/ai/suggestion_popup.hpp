#pragma once

#include "vunikey/suggestion_if.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <functional>
#include <vector>

namespace vunikey::ai {

// Cửa sổ popup gợi ý siêu nhẹ (WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW)
// Định vị ngay dưới caret (từ TSF GetTextExt hoặc Win32 GetGUIThreadInfo) mà không bao giờ cướp focus gõ phím.
class SuggestionPopup {
public:
    using SelectCallback = std::function<void(const SuggestionItem&)>;

    SuggestionPopup() = default;
    ~SuggestionPopup();

    SuggestionPopup(const SuggestionPopup&) = delete;
    SuggestionPopup& operator=(const SuggestionPopup&) = delete;

    void SetOnSelect(SelectCallback cb);
    void ShowAt(const RECT& caretScreenRect, const std::vector<SuggestionItem>& items);
    void Hide() noexcept;
    [[nodiscard]] bool IsVisible() const noexcept;
    [[nodiscard]] bool PickByIndex(std::size_t index);

    // Lấy tọa độ màn hình của caret hiện tại (Win32 GetGUIThreadInfo fallback khi chưa có TSF GetTextExt)
    static bool TryGetActiveCaretScreenRect(RECT& outRect) noexcept;

private:
    HWND hwnd_ = nullptr;
    HFONT font_ = nullptr;
    HFONT smallFont_ = nullptr;
    std::vector<SuggestionItem> items_{};
    SelectCallback onSelect_;
    UINT dpi_ = 96;

    bool EnsureCreated();
    void Paint(HDC hdc);
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
};

} // namespace vunikey::ai
