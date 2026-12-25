#include "vunikey/tsf/shared_state.hpp"

namespace vunikey::tsf {

namespace {

uint32_t PackFlags(const EngineConfig& cfg) noexcept {
    uint32_t f = 0;
    if (cfg.spellCheck)     f |= kFlagSpellCheck;
    if (cfg.autoRestore)    f |= kFlagAutoRestore;
    if (cfg.macroEnabled)   f |= kFlagMacroEnabled;
    if (cfg.extendedTelexW)    f |= kFlagExtendedTelexW;
    if (cfg.freeTonePlacement) f |= kFlagFreeTonePlacement;
    return f;
}

void UnpackFlags(uint32_t f, EngineConfig& cfg) noexcept {
    cfg.spellCheck        = (f & kFlagSpellCheck) != 0;
    cfg.autoRestore       = (f & kFlagAutoRestore) != 0;
    cfg.macroEnabled      = (f & kFlagMacroEnabled) != 0;
    cfg.extendedTelexW    = (f & kFlagExtendedTelexW) != 0;
    cfg.freeTonePlacement = (f & kFlagFreeTonePlacement) != 0;
}

} // namespace

SharedState::~SharedState() {
    Close();
}

bool SharedState::OpenOrCreate(bool createIfMissing) {
    Close();

    if (createIfMissing) {
        mapHandle_ = CreateFileMappingW(
            INVALID_HANDLE_VALUE,
            nullptr,
            PAGE_READWRITE,
            0,
            sizeof(SharedStateData),
            kSharedStateMapName);
    } else {
        mapHandle_ = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, kSharedStateMapName);
        if (!mapHandle_) {
            // Fallback read-only in restricted sandbox/AppContainer processes
            mapHandle_ = OpenFileMappingW(FILE_MAP_READ, FALSE, kSharedStateMapName);
        }
    }

    if (!mapHandle_) {
        return false;
    }

    const bool created = (createIfMissing && GetLastError() != ERROR_ALREADY_EXISTS);
    data_ = static_cast<SharedStateData*>(
        MapViewOfFile(mapHandle_, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedStateData)));
    if (!data_) {
        data_ = static_cast<SharedStateData*>(
            MapViewOfFile(mapHandle_, FILE_MAP_READ, 0, 0, sizeof(SharedStateData)));
    }
    if (!data_) {
        Close();
        return false;
    }

    if (created || data_->magic != kSharedStateMagic || data_->version != kSharedStateVersion) {
        if (createIfMissing) {
            EngineConfig defaults{};
            data_->magic = kSharedStateMagic;
            data_->version = kSharedStateVersion;
            data_->vietnameseEnabled = 1;
            data_->inputMethod = static_cast<uint32_t>(defaults.inputMethod);
            data_->encoding = static_cast<uint32_t>(defaults.encoding);
            data_->toneStyle = static_cast<uint32_t>(defaults.toneStyle);
            data_->flags = PackFlags(defaults);
            data_->tsfHeartbeatTickMs = 0;
            data_->tsfActivePid = 0;
            data_->reserved = 0;
            InterlockedExchange(&data_->seq, 1);
        }
    }

    eventHandle_ = createIfMissing
        ? CreateEventW(nullptr, FALSE, FALSE, kSharedStateEventName)
        : OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, FALSE, kSharedStateEventName);
    return true;
}

void SharedState::Close() noexcept {
    if (data_) {
        UnmapViewOfFile(data_);
        data_ = nullptr;
    }
    if (eventHandle_) {
        CloseHandle(eventHandle_);
        eventHandle_ = nullptr;
    }
    if (mapHandle_) {
        CloseHandle(mapHandle_);
        mapHandle_ = nullptr;
    }
}

LONG SharedState::ReadSeq() const noexcept {
    if (!data_ || data_->magic != kSharedStateMagic) {
        return -1;
    }
    return InterlockedCompareExchange(const_cast<volatile LONG*>(&data_->seq), 0, 0);
}

bool SharedState::ReadSnapshot(bool& outVietnameseEnabled, EngineConfig& outConfig) const noexcept {
    if (!data_ || data_->magic != kSharedStateMagic || data_->version != kSharedStateVersion) {
        return false;
    }
    outVietnameseEnabled = (InterlockedCompareExchange(const_cast<volatile LONG*>(&data_->vietnameseEnabled), 0, 0) != 0);
    outConfig.inputMethod = static_cast<InputMethod>(data_->inputMethod);
    outConfig.encoding    = static_cast<Encoding>(data_->encoding);
    outConfig.toneStyle   = static_cast<ToneStyle>(data_->toneStyle);
    UnpackFlags(data_->flags, outConfig);
    return true;
}

void SharedState::WriteMode(bool vietnameseEnabled) noexcept {
    if (!data_ || data_->magic != kSharedStateMagic) {
        return;
    }
    InterlockedExchange(&data_->vietnameseEnabled, vietnameseEnabled ? 1 : 0);
    InterlockedIncrement(&data_->seq);
    if (eventHandle_) {
        SetEvent(eventHandle_);
    }
}

void SharedState::WriteSettings(bool vietnameseEnabled, const EngineConfig& config) noexcept {
    if (!data_ || data_->magic != kSharedStateMagic) {
        return;
    }
    data_->inputMethod = static_cast<uint32_t>(config.inputMethod);
    data_->encoding    = static_cast<uint32_t>(config.encoding);
    data_->toneStyle   = static_cast<uint32_t>(config.toneStyle);
    data_->flags       = PackFlags(config);
    InterlockedExchange(&data_->vietnameseEnabled, vietnameseEnabled ? 1 : 0);
    InterlockedIncrement(&data_->seq);
    if (eventHandle_) {
        SetEvent(eventHandle_);
    }
}

void SharedState::UpdateTsfHeartbeat(uint32_t pid) noexcept {
    if (!data_ || data_->magic != kSharedStateMagic) {
        return;
    }
    data_->tsfActivePid = pid;
    InterlockedExchange64(&data_->tsfHeartbeatTickMs, static_cast<LONGLONG>(GetTickCount64()));
}

bool SharedState::IsTsfActiveForPid(uint32_t pid, ULONGLONG maxAgeMs) const noexcept {
    if (!data_ || data_->magic != kSharedStateMagic || pid == 0) {
        return false;
    }
    if (data_->tsfActivePid != pid) {
        return false;
    }
    const LONGLONG last = InterlockedCompareExchange64(
        const_cast<volatile LONGLONG*>(&data_->tsfHeartbeatTickMs), 0, 0);
    if (last <= 0) {
        return false;
    }
    const ULONGLONG now = GetTickCount64();
    return (now >= static_cast<ULONGLONG>(last)) && (now - static_cast<ULONGLONG>(last) <= maxAgeMs);
}

} // namespace vunikey::tsf
