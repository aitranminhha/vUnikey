#include "vunikey/engine.hpp"
#include "vunikey/spellcheck.hpp"
#include "vunikey/suggestion_if.hpp"
#include "vunikey/utf.hpp"

#include <algorithm>

namespace vunikey {

namespace {

EngineAction MakePassThrough() noexcept {
    EngineAction a{};
    a.kind = ActionKind::PassThrough;
    return a;
}

template <typename Str>
std::size_t CommonPrefixLen(const Str& a, const Str& b) noexcept {
    const std::size_t m = std::min(a.size(), b.size());
    std::size_t i = 0;
    while (i < m && a[i] == b[i]) {
        ++i;
    }
    return i;
}

bool IsAsciiDigit(char32_t ch) noexcept {
    return ch >= U'0' && ch <= U'9';
}

bool IsVniModifierDigit(char32_t ch) noexcept {
    return IsAsciiDigit(ch);
}

} // namespace

Engine::Engine(EngineConfig config) : config_(config) {}

void Engine::SetConfig(const EngineConfig& config) {
    config_ = config;
}

const EngineConfig& Engine::GetConfig() const noexcept {
    return config_;
}

bool Engine::IsViqrModifierChar(char32_t ch) const noexcept {
    if (config_.inputMethod != InputMethod::VIQR) {
        return false;
    }
    switch (ch) {
        case U'\'': case U'`': case U'?': case U'~': case U'.':
        case U'^':  case U'(': case U'+': case U'*': case U'\\':
            return true;
        default:
            return false;
    }
}

void Engine::Reset() noexcept {
    syllable_.Clear();
    lastDisplayedNfc_.clear();
    lastDisplayedEncoded_.clear();
}

void Engine::SetSuggestionProvider(ISuggestionProvider* provider) noexcept {
    suggestionProvider_ = provider;
}

std::u16string Engine::CurrentCompositionUtf16() const {
    if (lastDisplayedNfc_.empty()) {
        return {};
    }
    if (config_.encoding == Encoding::UnicodeNFD) {
        return Utf32ToUtf16(NfcToNfd(lastDisplayedNfc_));
    }
    return Utf32ToUtf16(lastDisplayedNfc_);
}

EngineAction Engine::BuildDiffAction(const std::u32string& newNfc, bool finalize, char32_t trailingSep) {
    EngineAction action{};

    const bool is8Bit = (config_.encoding == Encoding::TCVN3 || config_.encoding == Encoding::VNIWindows);
    std::u32string newWithSep = newNfc;
    if (trailingSep != 0) {
        newWithSep.push_back(trailingSep);
    }

    if (is8Bit) {
        const auto enc = EncodeFromNfc(newWithSep, config_.encoding);
        const std::size_t prefix = CommonPrefixLen(lastDisplayedEncoded_, enc.data);
        const std::size_t bsCount = lastDisplayedEncoded_.size() - prefix;
        const std::string suffix = enc.data.substr(prefix);

        action.kind = finalize ? ActionKind::Commit : ActionKind::Replace;
        action.backspaceCount = static_cast<uint32_t>(bsCount);
        action.replacementEncodedBytes = suffix;
        action.tcvn3RequiresUpperFont = enc.tcvn3RequiresUpperFont;
        action.finalizeWord = finalize;

        if (finalize) {
            lastCommittedNfc_ = newNfc;
            lastRawWord_ = syllable_.RawKeys();
            Reset();
        } else {
            lastDisplayedNfc_ = newNfc;
            lastDisplayedEncoded_ = enc.data;
        }
        return action;
    }

    // Unicode NFC hoặc NFD
    const std::u32string prevRender = (config_.encoding == Encoding::UnicodeNFD)
        ? NfcToNfd(lastDisplayedNfc_)
        : lastDisplayedNfc_;
    const std::u32string newRender = (config_.encoding == Encoding::UnicodeNFD)
        ? NfcToNfd(newWithSep)
        : newWithSep;

    // Tính số đơn vị UTF-16 cần xóa (Hook gửi VK_BACK theo UTF-16 code unit; TSF dùng compositionUtf16)
    const std::u16string prevU16 = Utf32ToUtf16(prevRender);
    const std::u16string newU16 = Utf32ToUtf16(newRender);
    const std::size_t prefix = CommonPrefixLen(prevU16, newU16);
    const std::size_t bsCount = prevU16.size() - prefix;
    const std::u16string suffix = newU16.substr(prefix);

    action.kind = finalize ? ActionKind::Commit : ActionKind::Replace;
    action.backspaceCount = static_cast<uint32_t>(bsCount);
    action.replacementUtf16 = suffix;
    action.finalizeWord = finalize;

    if (finalize) {
        lastCommittedNfc_ = newNfc;
        lastRawWord_ = syllable_.RawKeys();
        Reset();
    } else {
        lastDisplayedNfc_ = newNfc;
        lastDisplayedEncoded_.clear();
    }
    return action;
}

EngineAction Engine::FinalizeCurrentWord(char32_t separator) {
    if (syllable_.Empty()) {
        precededByDot_ = (separator == U'.');
        Reset();
        return MakePassThrough();
    }

    const std::u32string rendered = syllable_.RenderNfc(config_.toneStyle);
    const std::u32string raw = syllable_.RawKeys();

    // 1. Ưu tiên kiểm tra Gõ tắt (Macro) theo từ đang hiển thị hoặc từ gốc
    // KHÔNG mở rộng macro ngay sau dấu chấm '.' (tránh naha.com.vn -> naha.com.Việt Nam, file.dc -> file.được)
    if (config_.macroEnabled && !precededByDot_) {
        std::u32string expanded;
        if (macros_.TryExpand(rendered, expanded) || macros_.TryExpand(raw, expanded)) {
            precededByDot_ = (separator == U'.');
            return BuildDiffAction(expanded, true, separator);
        }
    }

    // 2. Trường hợp đặc biệt tên miền "www" / "WWW":
    // Khi gõ 3 phím 'w' liên tiếp trong Telex mở rộng (w->ư, ww->w, www->ww), luôn khôi phục về "www"
    // để gõ được "www.vUnikey.naha.com.vn" mượt ngay lần đầu (còn gõ 4 phím "wwww" -> hiển thị "www" giữ nguyên).
    if (config_.inputMethod == InputMethod::Telex && config_.extendedTelexW &&
        raw.size() == 3 &&
        ToAsciiLower(raw[0]) == U'w' && ToAsciiLower(raw[1]) == U'w' && ToAsciiLower(raw[2]) == U'w' &&
        rendered != raw) {
        precededByDot_ = (separator == U'.');
        return BuildDiffAction(raw, true, separator);
    }

    // 3. Tự động khôi phục từ gốc nếu bật chính tả + khôi phục và âm tiết không hợp lệ tiếng Việt.
    // Theo đúng hành vi chuẩn UniKey: nếu người dùng ĐÃ chủ động gõ lặp 2 phím LIỀN KỀ để thoát dấu
    // (vd: Mic+r+r->Micr, W+W->W, Ex+x->Ex, Hos+s->Hos, w+w->w), GIỮ NGUYÊN kết quả trên màn hình
    // thay vì ghi đè lại bằng rawKeys_ chứa phím thoát thừa (tránh Micrrosoft, WWindows, Exxcel, WWord...).
    // Riêng trường hợp lặp phím KHÔNG liền kề (vd: border r..r, server r..r) vẫn tự động khôi phục.
    if (config_.spellCheck && config_.autoRestore && syllable_.WasModified() && !syllable_.IsAdjacentEscaped()) {
        if (!IsValidVietnameseSyllable(rendered, false)) {
            precededByDot_ = (separator == U'.');
            return BuildDiffAction(raw, true, separator);
        }
    }

    // Không cần sửa chữ (chỉ chốt từ và để separator đi qua tự nhiên)
    lastCommittedNfc_ = rendered;
    lastRawWord_ = raw;
    precededByDot_ = (separator == U'.');
    Reset();
    EngineAction commit{};
    commit.kind = ActionKind::Commit;
    commit.finalizeWord = true;
    return commit;
}

EngineAction Engine::ProcessKey(const KeyEvent& event) {
    // 1. Phím điều khiển hệ thống (Ctrl / Alt / Win) -> xóa buffer và nhường hoàn toàn
    if (event.isCtrl || event.isAlt || event.isWin) {
        Reset();
        return MakePassThrough();
    }

    // 2. Phím Backspace -> xóa ký tự cuối trong syllable và tính lại vị trí dấu
    if (event.isBackspace) {
        if (syllable_.Empty()) {
            return MakePassThrough();
        }
        syllable_.PopChar();
        if (syllable_.Empty()) {
            Reset();
            return MakePassThrough();
        }
        const std::u32string newNfc = syllable_.RenderNfc(config_.toneStyle);
        const std::u32string prevRender = lastDisplayedNfc_;
        EngineAction action = BuildDiffAction(newNfc, false, 0);
        if (action.backspaceCount == 0 && action.replacementUtf16.empty() && action.replacementEncodedBytes.empty() &&
            prevRender.size() > newNfc.size()) {
            action.backspaceCount = static_cast<uint32_t>(prevRender.size() - newNfc.size());
        }
        return action;
    }

    // 3. Space / Enter / Tab -> chốt từ hiện tại (Macro / Auto-restore)
    if (event.isSpace || event.isEnter || event.isTab) {
        const char32_t sep = event.isSpace ? U' ' : (event.isEnter ? U'\n' : U'\t');
        return FinalizeCurrentWord(sep);
    }

    const char32_t ch = event.codePoint;
    if (ch == 0) {
        return MakePassThrough();
    }

    // 4. Chữ cái ASCII, phím số VNI hoặc ký tự dấu VIQR
    const bool isLetter = IsAsciiLetter(ch);
    const bool isVniKey = (config_.inputMethod == InputMethod::VNI && !syllable_.Empty() && IsVniModifierDigit(ch));
    const bool isViqrKey = (IsViqrModifierChar(ch) && !syllable_.Empty());

    if (!isLetter && !isVniKey && !isViqrKey) {
        if (IsWordSeparator(ch)) {
            return FinalizeCurrentWord(ch);
        }
        if (!syllable_.Empty()) {
            return FinalizeCurrentWord(ch);
        }
        return MakePassThrough();
    }

    // Xử lý phím vào âm tiết
    const std::u32string prevNfc = lastDisplayedNfc_;
    const bool wasEscapedBefore = syllable_.IsEscaped();
    const bool changed = syllable_.PushKey(ch, config_);
    const std::u32string newNfc = syllable_.RenderNfc(config_.toneStyle);

    // Trong VIQR, phím '\' chỉ bật cờ escape cho ký tự tiếp theo -> nuốt '\' không in ra màn hình
    if (isViqrKey && ch == U'\\' && !changed && prevNfc == newNfc) {
        EngineAction swallow{};
        swallow.kind = ActionKind::Replace;
        return swallow;
    }

    if (!changed && prevNfc == newNfc) {
        return MakePassThrough();
    }

    // Với VIQR, nếu ký tự dấu (như '.' hay '?') KHÔNG làm biến đổi âm tiết và KHÔNG phải double-escape -> chốt câu
    if (isViqrKey && ch != U'\\' && (!syllable_.IsEscaped() || wasEscapedBefore) &&
        newNfc.size() == prevNfc.size() + 1 && newNfc.back() == ch) {
        if (ch == U'.' || ch == U'?' || ch == U'!' || ch == U',' || ch == U';' || ch == U':') {
            syllable_.PopChar();
            return FinalizeCurrentWord(ch);
        }
    }

    // Nếu chỉ nối thêm đúng 1 ký tự gốc mới ở cuối (cho Unicode) -> PassThrough tiết kiệm SendInput
    if (newNfc.size() == prevNfc.size() + 1 &&
        newNfc.compare(0, prevNfc.size(), prevNfc) == 0 &&
        newNfc.back() == ch &&
        config_.encoding != Encoding::TCVN3 &&
        config_.encoding != Encoding::VNIWindows) {
        lastDisplayedNfc_ = newNfc;
        lastDisplayedEncoded_.clear();
        return MakePassThrough();
    }

    return BuildDiffAction(newNfc, false, 0);
}

EngineAction Engine::RestoreRaw() {
    if (!syllable_.Empty()) {
        const std::u32string raw = syllable_.RawKeys();
        if (raw == lastDisplayedNfc_) {
            return MakePassThrough();
        }
        return BuildDiffAction(raw, true, 0);
    }
    if (!lastRawWord_.empty() && lastRawWord_ != lastCommittedNfc_) {
        lastDisplayedNfc_ = lastCommittedNfc_;
        if (config_.encoding == Encoding::TCVN3 || config_.encoding == Encoding::VNIWindows) {
            lastDisplayedEncoded_ = EncodeFromNfc(lastCommittedNfc_, config_.encoding).data;
        }
        EngineAction a = BuildDiffAction(lastRawWord_, true, 0);
        lastRawWord_.clear();
        lastCommittedNfc_.clear();
        return a;
    }
    return MakePassThrough();
}

} // namespace vunikey
