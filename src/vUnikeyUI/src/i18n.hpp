#pragma once

#include "vunikey/hook/app_settings.hpp"

namespace vunikey::ui {

inline constexpr const wchar_t* Tr(
    vunikey::hook::UiLanguage lang,
    const wchar_t* vi,
    const wchar_t* en) noexcept {
    return (lang == vunikey::hook::UiLanguage::English) ? en : vi;
}

} // namespace vunikey::ui
