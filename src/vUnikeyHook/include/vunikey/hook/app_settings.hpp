#pragma once

#include "vunikey/types.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>

namespace vunikey::hook {

enum class SwitchHotkey : uint8_t {
    CtrlShift = 0,
    AltZ = 1,
};

struct AppSettings {
    bool vietnameseEnabled = true;          // true = V (Tiếng Việt), false = E (Tiếng Anh)
    SwitchHotkey switchHotkey = SwitchHotkey::CtrlShift;
    bool autoStart = false;
    bool smartSwitchPerApp = false;         // Nhớ V/E theo tên tiến trình (.exe)
    bool restoreRawOnShift = false;         // Nhấn thả riêng phím Shift để hoàn nguyên từ gốc
    bool chromeAddressBarFix = true;        // Xử lý autocomplete thanh địa chỉ Chrome/Edge/Firefox
    bool protectPasswordFields = true;      // Tự tắt bỏ dấu ở ô mật khẩu (ES_PASSWORD)
    EngineConfig engine{};                  // Cấu hình lõi vUnikeyCore
    std::string macroFilePath{};            // Đường dẫn macros.txt (UTF-8)
    std::unordered_map<std::string, bool> perAppMode{};   // key = lowercase exe name (vd: "code.exe")
    std::unordered_set<std::string> excludedApps{};       // Tiến trình loại trừ hoàn toàn khỏi xử lý bộ gõ
};

} // namespace vunikey::hook
