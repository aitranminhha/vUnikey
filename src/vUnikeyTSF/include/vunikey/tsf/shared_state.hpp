#pragma once

#include "vunikey/types.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>

namespace vunikey::tsf {

inline constexpr const wchar_t* kSharedStateMapName   = L"Local\\vUnikey_SharedState_v1";
inline constexpr const wchar_t* kSharedStateEventName = L"Local\\vUnikey_SharedStateChanged_v1";
inline constexpr uint32_t kSharedStateMagic           = 0x56554E4B; // "VUNK"
inline constexpr uint32_t kSharedStateVersion         = 1;

// Plain POD layout shared between vUnikeyUI (x64/x86) and every vUnikeyTSF host process.
// Fixed-width fields guarantee identical layout across 32-bit WOW64 and 64-bit processes!
#pragma pack(push, 8)
struct SharedStateData {
    uint32_t magic;
    uint32_t version;
    volatile LONG seq;              // Monotonically incremented whenever vUnikeyUI or TSF changes settings
    volatile LONG vietnameseEnabled;// 1 = V, 0 = E
    uint32_t inputMethod;           // vunikey::InputMethod
    uint32_t encoding;              // vunikey::Encoding
    uint32_t toneStyle;             // vunikey::ToneStyle
    uint32_t flags;                 // bit0=spellCheck, bit1=autoRestore, bit2=macroEnabled, bit3=extendedTelexW, bit4=freeTonePlacement
    volatile LONGLONG tsfHeartbeatTickMs; // GetTickCount64() of last active TSF key focus (anti-double-hook P3-07)
    uint32_t tsfActivePid;          // PID of foreground host app currently owned by vUnikeyTSF
    uint32_t reserved;
};
#pragma pack(pop)

inline constexpr uint32_t kFlagSpellCheck         = 1u << 0;
inline constexpr uint32_t kFlagAutoRestore        = 1u << 1;
inline constexpr uint32_t kFlagMacroEnabled       = 1u << 2;
inline constexpr uint32_t kFlagExtendedTelexW     = 1u << 3;
inline constexpr uint32_t kFlagFreeTonePlacement  = 1u << 4;

class SharedState {
public:
    SharedState() = default;
    ~SharedState();

    SharedState(const SharedState&) = delete;
    SharedState& operator=(const SharedState&) = delete;

    bool OpenOrCreate(bool createIfMissing);
    void Close() noexcept;

    [[nodiscard]] bool IsOpen() const noexcept { return data_ != nullptr; }
    [[nodiscard]] LONG ReadSeq() const noexcept;
    [[nodiscard]] bool ReadSnapshot(bool& outVietnameseEnabled, EngineConfig& outConfig) const noexcept;
    void WriteMode(bool vietnameseEnabled) noexcept;
    void WriteSettings(bool vietnameseEnabled, const EngineConfig& config) noexcept;
    void UpdateTsfHeartbeat(uint32_t pid) noexcept;
    [[nodiscard]] bool IsTsfActiveForPid(uint32_t pid, ULONGLONG maxAgeMs = 1500) const noexcept;

private:
    HANDLE mapHandle_ = nullptr;
    HANDLE eventHandle_ = nullptr;
    SharedStateData* data_ = nullptr;
};

} // namespace vunikey::tsf
