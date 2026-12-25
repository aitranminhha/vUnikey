#include "vunikey/hook/window_info.hpp"
#include "vunikey/utf.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <string>

namespace vunikey::hook {

namespace {

constexpr auto kBrowserNames = std::to_array<std::string_view>({
    "chrome.exe",
    "msedge.exe",
    "brave.exe",
    "coccoc.exe",
    "browser.exe", // Cốc Cốc cũ
    "firefox.exe",
    "opera.exe",
    "vivaldi.exe",
});

} // namespace

std::string GetActiveProcessNameLower() {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        return {};
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == 0) {
        return {};
    }

    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) {
        return {};
    }

    wchar_t fullPath[MAX_PATH * 2]{};
    DWORD size = static_cast<DWORD>(std::size(fullPath));
    std::string result;
    if (QueryFullProcessImageNameW(proc, 0, fullPath, &size) && size > 0) {
        std::wstring_view pathView(fullPath, size);
        const std::size_t slash = pathView.find_last_of(L"\\/");
        const std::wstring_view baseName = (slash == std::wstring_view::npos) ? pathView : pathView.substr(slash + 1);
        std::u16string u16(reinterpret_cast<const char16_t*>(baseName.data()), baseName.size());
        result = Utf16ToUtf8(u16);
        std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
            return static_cast<char>((ch >= 'A' && ch <= 'Z') ? (ch + 32) : ch);
        });
    }
    CloseHandle(proc);
    return result;
}

bool IsBrowserProcess(std::string_view exeNameLower) noexcept {
    for (std::string_view name : kBrowserNames) {
        if (exeNameLower == name) {
            return true;
        }
    }
    return false;
}

bool IsFocusedControlPassword() noexcept {
    HWND fg = GetForegroundWindow();
    if (!fg) {
        return false;
    }
    const DWORD tid = GetWindowThreadProcessId(fg, nullptr);
    if (tid == 0) {
        return false;
    }
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(GUITHREADINFO);
    if (!GetGUIThreadInfo(tid, &gti) || !gti.hwndFocus) {
        return false;
    }
    const LONG_PTR style = GetWindowLongPtrW(gti.hwndFocus, GWL_STYLE);
    return (style & ES_PASSWORD) != 0;
}

} // namespace vunikey::hook
