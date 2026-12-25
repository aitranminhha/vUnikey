#include "vunikey/ai/ai_protocol.hpp"
#include "vunikey/converter.hpp"
#include "vunikey/engine.hpp"
#include "vunikey/macro.hpp"
#include "vunikey/spellcheck.hpp"
#include "vunikey/utf.hpp"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

using namespace vunikey;

namespace {

int g_passed = 0;
int g_failed = 0;

void CheckEq(std::string_view label, std::string_view actual, std::string_view expected) {
    if (actual == expected) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << label << "\n  expected: \"" << expected << "\"\n  actual:   \"" << actual << "\"\n";
    }
}

void CheckTrue(std::string_view label, bool cond) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << label << " (expected true)\n";
    }
}

// Mô phỏng gõ phím qua vUnikeyHook (áp dụng backspaceCount + replacementUtf16 lên màn hình ảo)
std::string SimulateTyping(std::string_view keys, EngineConfig cfg, MacroTable* loadMacros = nullptr) {
    Engine engine(cfg);
    if (loadMacros) {
        engine.Macros() = *loadMacros;
    }
    std::u16string screen;
    for (char c : keys) {
        KeyEvent ev{};
        if (c == ' ') {
            ev.isSpace = true;
        } else if (c == '\n') {
            ev.isEnter = true;
        } else if (c == '\t') {
            ev.isTab = true;
        } else if (c == '\b') {
            ev.isBackspace = true;
        } else {
            ev.codePoint = static_cast<char32_t>(static_cast<unsigned char>(c));
        }

        const EngineAction act = engine.ProcessKey(ev);
        if (act.kind == ActionKind::PassThrough) {
            if (ev.isBackspace) {
                if (!screen.empty()) screen.pop_back();
            } else {
                screen.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
            }
        } else if (act.kind == ActionKind::Replace) {
            const std::size_t bs = std::min<std::size_t>(act.backspaceCount, screen.size());
            screen.resize(screen.size() - bs);
            screen += act.replacementUtf16;
        } else if (act.kind == ActionKind::Commit) {
            if (act.backspaceCount > 0 || !act.replacementUtf16.empty()) {
                const std::size_t bs = std::min<std::size_t>(act.backspaceCount, screen.size());
                screen.resize(screen.size() - bs);
                screen += act.replacementUtf16;
            } else {
                screen.push_back(static_cast<char16_t>(static_cast<unsigned char>(c)));
            }
        }
    }
    return Utf16ToUtf8(screen);
}

// Mô phỏng xuất byte 8-bit (TCVN3 / VNI Windows)
std::pair<std::string, bool> SimulateTypingBytes(std::string_view keys, EngineConfig cfg) {
    Engine engine(cfg);
    std::string screen;
    bool requiresUpperFont = false;
    for (char c : keys) {
        KeyEvent ev{};
        if (c == ' ') {
            ev.isSpace = true;
        } else {
            ev.codePoint = static_cast<char32_t>(static_cast<unsigned char>(c));
        }
        const EngineAction act = engine.ProcessKey(ev);
        if (act.kind == ActionKind::PassThrough) {
            screen.push_back(c);
        } else if (act.kind == ActionKind::Replace || act.kind == ActionKind::Commit) {
            if (act.backspaceCount > 0 || !act.replacementEncodedBytes.empty()) {
                const std::size_t bs = std::min<std::size_t>(act.backspaceCount, screen.size());
                screen.resize(screen.size() - bs);
                screen += act.replacementEncodedBytes;
                if (act.tcvn3RequiresUpperFont) requiresUpperFont = true;
            } else {
                screen.push_back(c);
            }
        }
    }
    return { screen, requiresUpperFont };
}

void TestTelex() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::Telex;
    cfg.toneStyle = ToneStyle::New;

    CheckEq("Telex: Tieengs Vieejt", SimulateTyping("Tieengs Vieejt ", cfg), "Tiếng Việt ");
    CheckEq("Telex: toasn (free tone)", SimulateTyping("toasn ", cfg), "toán ");
    CheckEq("Telex: tieengs (free tone)", SimulateTyping("tieengs ", cfg), "tiếng ");
    CheckEq("Telex: dduowcj", SimulateTyping("dduowcj ", cfg), "được ");
    CheckEq("Telex: dduocwj (free w)", SimulateTyping("dduocwj ", cfg), "được ");
    CheckEq("Telex: nguowfi", SimulateTyping("nguowfi ", cfg), "người ");
    CheckEq("Telex: nguyeenx", SimulateTyping("nguyeenx ", cfg), "nguyễn ");
    CheckEq("Telex: quocos", SimulateTyping("quocs ", cfg), "quóc ");
    CheckEq("Telex: quoocs", SimulateTyping("quoocs ", cfg), "quốc ");
    CheckEq("Telex: quyens (huyen)", SimulateTyping("quyeefn ", cfg), "quyền ");
    CheckEq("Telex: quyf", SimulateTyping("quyf ", cfg), "quỳ ");
    CheckEq("Telex: giaf", SimulateTyping("giaf ", cfg), "già ");
    CheckEq("Telex: giuwax", SimulateTyping("giuwax ", cfg), "giữa ");
    CheckEq("Telex: ginf", SimulateTyping("ginf ", cfg), "gìn ");
    CheckEq("Telex: khuuyr -> khuỷu", SimulateTyping("khuyur ", cfg), "khuỷu ");
    CheckEq("Telex: nghieeng", SimulateTyping("nghieeng ", cfg), "nghiêng ");
    CheckEq("Telex: hoawng -> hoăng", SimulateTyping("hoawng ", cfg), "hoăng ");
    CheckEq("Telex: w -> ư", SimulateTyping("w ", cfg), "ư ");
    CheckEq("Telex: ww -> w", SimulateTyping("ww ", cfg), "w ");
    CheckEq("Telex: VIEETJ NAM", SimulateTyping("VIEETJ NAM ", cfg), "VIỆT NAM ");
    CheckEq("Telex: dd -> đ", SimulateTyping("ddi ", cfg), "đi ");
    CheckEq("Telex: ddd -> dd", SimulateTyping("ddd ", cfg), "dd ");
    CheckEq("Telex: aaa -> aa", SimulateTyping("aaa ", cfg), "aa ");
    CheckEq("Telex: ass -> as", SimulateTyping("ass ", cfg), "as ");
    CheckEq("Telex: aww -> aw", SimulateTyping("aww ", cfg), "aw ");
    CheckEq("Telex: oww -> ow", SimulateTyping("oww ", cfg), "ow ");
    CheckEq("Telex: uww -> uw", SimulateTyping("uww ", cfg), "uw ");
    CheckEq("Telex: clear tone z", SimulateTyping("toansz ", cfg), "toan ");
    CheckEq("Telex: dad (not đad)", SimulateTyping("dad ", cfg), "dad ");
    CheckEq("Telex: banana (not bâna)", SimulateTyping("banana ", cfg), "banana ");
    CheckEq("Telex: add", SimulateTyping("add ", cfg), "add ");
}

void TestToneStyleOldVsNew() {
    EngineConfig oldCfg{};
    oldCfg.inputMethod = InputMethod::Telex;
    oldCfg.toneStyle = ToneStyle::Old;

    EngineConfig newCfg = oldCfg;
    newCfg.toneStyle = ToneStyle::New;

    CheckEq("Old: hoaf -> hòa", SimulateTyping("hoaf ", oldCfg), "hòa ");
    CheckEq("New: hoaf -> hoà", SimulateTyping("hoaf ", newCfg), "hoà ");

    CheckEq("Old: khoer -> khỏe", SimulateTyping("khoer ", oldCfg), "khỏe ");
    CheckEq("New: khoer -> khoẻ", SimulateTyping("khoer ", newCfg), "khoẻ ");

    CheckEq("Old: thuys -> thúy", SimulateTyping("thuys ", oldCfg), "thúy ");
    CheckEq("New: thuys -> thuý", SimulateTyping("thuys ", newCfg), "thuý ");

    CheckEq("Old: hoaj -> họa", SimulateTyping("hoaj ", oldCfg), "họa ");
    CheckEq("New: hoaj -> hoạ", SimulateTyping("hoaj ", newCfg), "hoạ ");

    // Bất biến
    CheckEq("Old: quys -> quý", SimulateTyping("quys ", oldCfg), "quý ");
    CheckEq("New: quys -> quý", SimulateTyping("quys ", newCfg), "quý ");
    CheckEq("Old: dduowcj -> được", SimulateTyping("dduowcj ", oldCfg), "được ");
    CheckEq("New: dduowcj -> được", SimulateTyping("dduowcj ", newCfg), "được ");
}

void TestVni() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::VNI;
    cfg.toneStyle = ToneStyle::New;

    CheckEq("VNI: Tie6ng1 Vie6t5", SimulateTyping("Tie6ng1 Vie6t5 ", cfg), "Tiếng Việt ");
    CheckEq("VNI: d9u7o7c5", SimulateTyping("d9u7o7c5 ", cfg), "được ");
    CheckEq("VNI: nguo7i2", SimulateTyping("nguo7i2 ", cfg), "người ");
    CheckEq("VNI: ha8ng1", SimulateTyping("ha8ng1 ", cfg), "hắng ");
    CheckEq("VNI: quoc61", SimulateTyping("quoc61 ", cfg), "quốc ");
    CheckEq("VNI: clear tone 0", SimulateTyping("toan10 ", cfg), "toan ");
    CheckEq("VNI: double escape a66", SimulateTyping("a66 ", cfg), "a6 ");
    CheckEq("VNI: standalone number 2026", SimulateTyping("2026 ", cfg), "2026 ");
    CheckEq("VNI: c6 unchanged", SimulateTyping("c6 ", cfg), "c6 ");
}

void TestViqr() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::VIQR;
    cfg.toneStyle = ToneStyle::New;

    CheckEq("VIQR: Tie^ng' Vie^t.", SimulateTyping("Tie^ng' Vie^t. ", cfg), "Tiếng Việt ");
    CheckEq("VIQR: ddu+o+c.", SimulateTyping("ddu+o+c. ", cfg), "được ");
    CheckEq("VIQR: ngu+o+i`", SimulateTyping("ngu+o+i` ", cfg), "người ");
    CheckEq("VIQR: a(?", SimulateTyping("a(? ", cfg), "ẳ ");
    CheckEq("VIQR: Ngo~", SimulateTyping("Ngo~ ", cfg), "Ngõ ");
    CheckEq("VIQR: escape \\'", SimulateTyping("a\\' ", cfg), "a' ");
    CheckEq("VIQR: punctuation after toned", SimulateTyping("Vie^t.?", cfg), "Việt?");
    CheckEq("VIQR: double dot escape", SimulateTyping("a.. ", cfg), "a. ");
}

void TestAutoRestoreAndSpellCheck() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::Telex;
    cfg.spellCheck = true;
    cfg.autoRestore = true;

    const std::vector<std::string> englishWords = {
        "windows", "export", "screen", "google", "twitter",
        "string", "status", "debug", "build", "format",
        "browser", "system", "source", "value", "result",
        "focus", "event", "macro", "driver", "thread",
        "stream", "client", "socket", "folder", "backup",
        "upload", "update", "signed", "bridge", "cursor",
        "scroll", "margin", "border", "window", "global",
        "remote", "regex", "github", "cmake", "server",
        "Microsoft", "Windows", "Excel", "Word", "Computer", "Hospital", "Website",
    };

    for (const auto& w : englishWords) {
        CheckEq("AutoRestore: " + w, SimulateTyping(w + " ", cfg), w + " ");
    }

    // Double-tap escape regression tests (exact sequences from Windows 11 diagnostic log v0.2.4)
    // Auto-restore MUST keep the manually escaped result instead of re-inserting duplicate escape keys.
    CheckEq("EscapeKeep (log): Micrrosoft\\n -> Microsoft\\n", SimulateTyping("Micrrosoft\n", cfg), "Microsoft\n");
    CheckEq("EscapeKeep (log): WWindows\\n -> Windows\\n", SimulateTyping("WWindows\n", cfg), "Windows\n");
    CheckEq("EscapeKeep (log): Exxcel\\n -> Excel\\n", SimulateTyping("Exxcel\n", cfg), "Excel\n");
    CheckEq("EscapeKeep: Computerr -> Computer", SimulateTyping("Computerr ", cfg), "Computer ");
    CheckEq("EscapeKeep: Hosspital -> Hospital", SimulateTyping("Hosspital ", cfg), "Hospital ");
    CheckEq("EscapeKeep: WWord -> Word", SimulateTyping("WWord ", cfg), "Word ");
    CheckEq("EscapeKeep: wwww -> www", SimulateTyping("wwww ", cfg), "www ");
    CheckEq("EscapeKeep: WWebsite -> Website", SimulateTyping("WWebsite ", cfg), "Website ");
    CheckEq("EscapeKeep: Virrus -> Virus", SimulateTyping("Virrus ", cfg), "Virus ");

    // Standard UniKey semantics: adjacent double-tap escape keeps the escaped text (WYSIWYG)
    CheckEq("EscapeKeep: issue -> isue", SimulateTyping("issue ", cfg), "isue ");
    CheckEq("EscapeKeep: office -> ofice", SimulateTyping("office ", cfg), "ofice ");
    CheckEq("EscapeKeep: class -> clas", SimulateTyping("class ", cfg), "clas ");
    CheckEq("EscapeKeep: access -> acces", SimulateTyping("access ", cfg), "acces ");
    CheckEq("EscapeKeep: error -> eror", SimulateTyping("error ", cfg), "eror ");
    CheckEq("EscapeKeep: buffer -> bufer", SimulateTyping("buffer ", cfg), "bufer ");

    // Valid Vietnamese collision: 'reset' actually spells 'rết' (centipede)
    CheckEq("Valid Vietnamese word: reset -> rết", SimulateTyping("reset ", cfg), "rết ");

    // Valid Vietnamese words must NOT be restored
    CheckEq("SpellCheck keeps tiếng", SimulateTyping("tieengs ", cfg), "tiếng ");
    CheckEq("SpellCheck keeps được", SimulateTyping("dduowcj ", cfg), "được ");
    CheckEq("SpellCheck keeps nghiêng", SimulateTyping("nghieeng ", cfg), "nghiêng ");
    CheckEq("SpellCheck keeps khuỷu", SimulateTyping("khuyur ", cfg), "khuỷu ");
    CheckEq("SpellCheck keeps quốc", SimulateTyping("quoocs ", cfg), "quốc ");

    CheckTrue("IsValid(việt)", IsValidVietnameseSyllable(Utf8ToUtf32("việt"), false));
    CheckTrue("IsValid(người)", IsValidVietnameseSyllable(Utf8ToUtf32("người"), false));
    CheckTrue("!IsValid(windows)", !IsValidVietnameseSyllable(Utf8ToUtf32("ưindơs"), false));
    CheckTrue("!IsValid(ci)", !IsValidVietnameseSyllable(Utf8ToUtf32("ci"), false));
    CheckTrue("!IsValid(ka)", !IsValidVietnameseSyllable(Utf8ToUtf32("ka"), false));
    CheckTrue("!IsValid(ngha)", !IsValidVietnameseSyllable(Utf8ToUtf32("ngha"), false));
    CheckTrue("!IsValid(toan? -> hoc tone ngã)", !IsValidVietnameseSyllable(Utf8ToUtf32("họcx"), false));
}

void TestBackspaceAndRestoreRaw() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::Telex;
    cfg.toneStyle = ToneStyle::New;

    CheckEq("Backspace mid-word: tiên -> BS(n) -> BS(ê) -> eng", SimulateTyping("tieen\b\beeng ", cfg), "tiêng ");
    CheckEq("Backspace then retype", SimulateTyping("toans\bn ", cfg), "toán ");

    Engine eng(cfg);
    std::string keys = "tieengs";
    for (char c : keys) {
        KeyEvent ev{};
        ev.codePoint = static_cast<char32_t>(c);
        (void)eng.ProcessKey(ev);
    }
    CheckEq("Composition before RestoreRaw", Utf16ToUtf8(eng.CurrentCompositionUtf16()), "tiếng");
    const auto restored = eng.RestoreRaw();
    CheckTrue("RestoreRaw returns Commit", restored.kind == ActionKind::Commit);
}

void TestEncodingRoundTrips134() {
    // Toàn bộ 134 ký tự tiếng Việt có dấu (67 thường + 67 hoa)
    const std::string all134Utf8 =
        "àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ"
        "ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬĐÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴ";

    const std::string lower67Utf8 =
        "àáảãạăằắẳẵặâầấẩẫậđèéẻẽẹêềếểễệìíỉĩịòóỏõọôồốổỗộơờớởỡợùúủũụưừứửữựỳýỷỹỵ";

    const std::string upper67Utf8 =
        "ÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬĐÈÉẺẼẸÊỀẾỂỄỆÌÍỈĨỊÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢÙÚỦŨỤƯỪỨỬỮỰỲÝỶỸỴ";

    CheckTrue("134 total code points", Utf8ToUtf32(all134Utf8).size() == 134);

    // 1. NFC <-> NFD round-trip for ALL 134 characters
    const auto nfdRes = ConvertText(all134Utf8, Encoding::UnicodeNFC, Encoding::UnicodeNFD);
    CheckTrue("NFD differs from NFC", nfdRes.data != all134Utf8);
    const auto nfcFromNfd = ConvertText(nfdRes.data, Encoding::UnicodeNFD, Encoding::UnicodeNFC);
    CheckEq("RoundTrip NFC -> NFD -> NFC (134 chars)", nfcFromNfd.data, all134Utf8);

    // 2. NFC <-> VNI Windows round-trip for ALL 134 characters
    const auto vniRes = ConvertText(all134Utf8, Encoding::UnicodeNFC, Encoding::VNIWindows);
    const auto nfcFromVni = ConvertText(vniRes.data, Encoding::VNIWindows, Encoding::UnicodeNFC);
    CheckEq("RoundTrip NFC -> VNI -> NFC (134 chars)", nfcFromVni.data, all134Utf8);

    // 3. NFC <-> TCVN3 round-trip (67 thường trên .VnTime, 67 hoa trên .VnTimeH)
    const auto tcvnLower = ConvertText(lower67Utf8, Encoding::UnicodeNFC, Encoding::TCVN3);
    CheckTrue("TCVN3 lower does not require upper font", !tcvnLower.tcvn3RequiresUpperFont);
    const auto nfcFromTcvnLower = ConvertText(tcvnLower.data, Encoding::TCVN3, Encoding::UnicodeNFC);
    CheckEq("RoundTrip NFC -> TCVN3 -> NFC (67 lower)", nfcFromTcvnLower.data, lower67Utf8);

    const auto tcvnUpper = ConvertText(upper67Utf8, Encoding::UnicodeNFC, Encoding::TCVN3);
    CheckTrue("TCVN3 upper sets requiresUpperFont=.VnTimeH", tcvnUpper.tcvn3RequiresUpperFont);
    ConvertOptions upperOpts{};
    upperOpts.tcvn3SourceIsUpperFont = true;
    const auto nfcFromTcvnUpper = ConvertText(tcvnUpper.data, Encoding::TCVN3, Encoding::UnicodeNFC, upperOpts);
    CheckEq("RoundTrip NFC -> TCVN3(.VnTimeH) -> NFC (67 upper)", nfcFromTcvnUpper.data, upper67Utf8);

    // 4. Direct typing into VNI Windows & TCVN3
    EngineConfig vniOut{};
    vniOut.inputMethod = InputMethod::Telex;
    vniOut.encoding = Encoding::VNIWindows;
    const auto [typedVni, unused] = SimulateTypingBytes("Tieengs Vieejt ", vniOut);
    (void)unused;
    CheckEq("Direct typing -> VNI Windows",
            ConvertText(typedVni, Encoding::VNIWindows, Encoding::UnicodeNFC).data,
            "Tiếng Việt ");

    EngineConfig tcvnOut{};
    tcvnOut.inputMethod = InputMethod::Telex;
    tcvnOut.encoding = Encoding::TCVN3;
    const auto [typedTcvn, needsUpper] = SimulateTypingBytes("tieengs vieejt ", tcvnOut);
    CheckTrue("Direct lowercase TCVN3 doesn't need .VnTimeH", !needsUpper);
    CheckEq("Direct typing -> TCVN3",
            ConvertText(typedTcvn, Encoding::TCVN3, Encoding::UnicodeNFC).data,
            "tiếng việt ");

    // 5. Case transform & Strip diacritics
    ConvertOptions stripOpts{};
    stripOpts.stripDiacritics = true;
    CheckEq("StripDiacritics", ConvertText("Đường phố Việt Nam", Encoding::UnicodeNFC, Encoding::UnicodeNFC, stripOpts).data, "Duong pho Viet Nam");

    ConvertOptions upperCaseOpts{};
    upperCaseOpts.caseTransform = CaseTransform::Upper;
    CheckEq("CaseTransform Upper", ConvertText("tiếng việt được", Encoding::UnicodeNFC, Encoding::UnicodeNFC, upperCaseOpts).data, "TIẾNG VIỆT ĐƯỢC");

    // 6. Word typography punctuation (en-dash –, smart quotes, ellipsis) must NOT turn into '?'
    const std::string moto = "Độc lập \u2013 tự do \u2013 hạnh phúc \u2026";
    const auto tcvnMoto = ConvertText(moto, Encoding::UnicodeNFC, Encoding::TCVN3);
    CheckTrue("TCVN3 moto has no '?'", tcvnMoto.data.find('?') == std::string::npos);
    CheckEq("TCVN3 moto roundtrip dash/ellipsis",
            ConvertText(tcvnMoto.data, Encoding::TCVN3, Encoding::UnicodeNFC).data,
            "Độc lập - tự do - hạnh phúc ...");
}

void TestMacros() {
    MacroTable macros;
    const std::string uniKeySample =
        ";;DO NOT DELETE THIS LINE*** version=1 ***\n"
        "ko:không\n"
        "dc:được\n"
        "vn=Việt Nam\n";
    const auto loaded = macros.LoadFromText(uniKeySample);
    CheckTrue("Macro loaded 3 entries", loaded == 3);

    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::Telex;
    cfg.macroEnabled = true;

    CheckEq("Macro: ko -> không", SimulateTyping("ko ", cfg, &macros), "không ");
    CheckEq("Macro: Ko -> Không", SimulateTyping("Ko ", cfg, &macros), "Không ");
    CheckEq("Macro: KO -> KHÔNG", SimulateTyping("KO ", cfg, &macros), "KHÔNG ");
    CheckEq("Macro: dc -> được", SimulateTyping("dc ", cfg, &macros), "được ");
    CheckEq("Macro: vn -> Việt Nam", SimulateTyping("vn ", cfg, &macros), "Việt Nam ");
    CheckEq("Macro domain guard: naha.com.vn stays intact", SimulateTyping("naha.com.vn ", cfg, &macros), "naha.com.vn ");
    CheckEq("Macro domain guard: www.vUnikey.naha.com.vn", SimulateTyping("www.vUnikey.naha.com.vn ", cfg, &macros), "www.vUnikey.naha.com.vn ");

    // Regression tests for capitalized English words reported by user
    CheckEq("Regression: Microsoft", SimulateTyping("Microsoft ", cfg), "Microsoft ");
    CheckEq("Regression: Windows", SimulateTyping("Windows ", cfg), "Windows ");
    CheckEq("Regression: Computer", SimulateTyping("Computer ", cfg), "Computer ");
    CheckEq("Regression: Hospital", SimulateTyping("Hospital ", cfg), "Hospital ");
    CheckEq("Regression: Word", SimulateTyping("Word ", cfg), "Word ");
    CheckEq("Regression: www", SimulateTyping("www ", cfg), "www ");
    CheckEq("Regression: website", SimulateTyping("website ", cfg), "website ");

    const std::string saved = macros.SaveToText();
    MacroTable reloaded;
    reloaded.LoadFromText(saved);
    CheckTrue("Macro save/reload roundtrip", reloaded.Size() == 3);
}

void TestPerformance() {
    EngineConfig cfg{};
    cfg.inputMethod = InputMethod::Telex;
    Engine engine(cfg);
    const std::string phrase = "Tieengs Vieejt dduowcj thieets kees cho nguowfi Vieejt Nam ";
    constexpr int kIterations = 2000;
    const auto start = std::chrono::steady_clock::now();
    std::size_t keys = 0;
    for (int i = 0; i < kIterations; ++i) {
        for (char c : phrase) {
            KeyEvent ev{};
            if (c == ' ') ev.isSpace = true;
            else ev.codePoint = static_cast<char32_t>(c);
            (void)engine.ProcessKey(ev);
            ++keys;
        }
    }
    const auto end = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(end - start).count();
    const double msPerKey = ms / static_cast<double>(keys);
    std::cout << "[BENCH] " << keys << " keystrokes in " << ms << " ms (" << msPerKey << " ms/key)\n";
    CheckTrue("Latency < 0.05 ms/keystroke", msPerKey < 0.05);
}

void TestAiBridgeProtocolAndPrivacy() {
    using namespace vunikey::ai;

    // 1. Local-only pipe validation (P7-03)
    CheckTrue("AI Pipe local default valid", IsLocalOnlyPipeName(kDefaultPipeName));
    CheckTrue("AI Pipe local custom valid", IsLocalOnlyPipeName(R"(\\.\pipe\MyLocalNahaAI)"));
    CheckTrue("AI Pipe remote UNC rejected", !IsLocalOnlyPipeName(R"(\\192.168.1.5\pipe\NahaAI)"));
    CheckTrue("AI Pipe path traversal rejected", !IsLocalOnlyPipeName(R"(\\.\pipe\..\evil)"));
    CheckTrue("AI Pipe empty rejected", !IsLocalOnlyPipeName(""));

    // 2. Privacy filter for sensitive apps, incognito & banking windows (P7-03)
    CheckTrue("Privacy blocks KeePassXC", IsSensitiveWindowOrProcess("keepassxc.exe", "Passwords.kdbx"));
    CheckTrue("Privacy blocks 1Password", IsSensitiveWindowOrProcess("1Password.exe", "Vault"));
    CheckTrue("Privacy blocks Chrome Incognito", IsSensitiveWindowOrProcess("chrome.exe", "New Tab - Incognito"));
    CheckTrue("Privacy blocks Edge InPrivate", IsSensitiveWindowOrProcess("msedge.exe", "Tab mới - InPrivate"));
    CheckTrue("Privacy blocks Vietnamese Incognito", IsSensitiveWindowOrProcess("chrome.exe", "Cửa sổ ẩn danh - Google Chrome"));
    CheckTrue("Privacy blocks Vietcombank", IsSensitiveWindowOrProcess("msedge.exe", "VCB Digibank - Vietcombank"));
    CheckTrue("Privacy blocks Banking title", IsSensitiveWindowOrProcess("chrome.exe", "Ngân hàng điện tử - Đăng nhập"));
    CheckTrue("Privacy allows normal Word doc", !IsSensitiveWindowOrProcess("winword.exe", "Báo cáo tổng kết 2026 - Word"));
    CheckTrue("Privacy allows normal Notepad", !IsSensitiveWindowOrProcess("notepad.exe", "ghi_chu.txt - Notepad"));

    // 3. JSON-Lines request serialization & response parsing (P7-01)
    SuggestionContext ctx{};
    ctx.currentWord = Utf8ToUtf16("tiếng");
    ctx.precedingText = Utf8ToUtf16("Gõ \"nhanh\"");
    const std::string req = SerializeAiRequest(42, ctx, true);
    CheckTrue("AI req contains req_id 42", req.find("\"req_id\":42") != std::string::npos);
    CheckTrue("AI req contains local_only true", req.find("\"local_only\":true") != std::string::npos);
    CheckTrue("AI req escapes quotes", req.find("\\\"nhanh\\\"") != std::string::npos);
    CheckTrue("AI req newline terminated", !req.empty() && req.back() == '\n');

    const std::string resp =
        "{\"v\":1,\"req_id\":42,\"suggestions\":["
        "{\"text\":\"tiếng Việt\",\"reason\":\"ngữ cảnh\",\"score\":0.96},"
        "{\"text\":\"tiếng Anh\",\"reason\":\"gợi ý\",\"score\":0.72}"
        "]}\n";
    const auto items = ParseAiResponse(resp);
    CheckTrue("AI resp parsed 2 items", items.size() == 2);
    if (items.size() == 2) {
        CheckEq("AI item 0 text", Utf16ToUtf8(items[0].text), "tiếng Việt");
        CheckEq("AI item 0 reason", Utf16ToUtf8(items[0].reason), "ngữ cảnh");
        CheckTrue("AI item 0 confidence > 0.9", items[0].confidence > 0.9f);
        CheckEq("AI item 1 text", Utf16ToUtf8(items[1].text), "tiếng Anh");
    }
}

} // namespace

int main() {
    TestTelex();
    TestToneStyleOldVsNew();
    TestVni();
    TestViqr();
    TestAutoRestoreAndSpellCheck();
    TestBackspaceAndRestoreRaw();
    TestEncodingRoundTrips134();
    TestMacros();
    TestAiBridgeProtocolAndPrivacy();
    TestPerformance();

    std::cout << "\n=== vUnikeyCore Test Results ===\n";
    std::cout << "Passed: " << g_passed << "\n";
    std::cout << "Failed: " << g_failed << "\n";
    return g_failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
