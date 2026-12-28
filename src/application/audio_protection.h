// use case: the windows switch that lets an unsigned effect play, and the way back
#pragma once
#include "registry.h"
#include <utility>

namespace afino {

inline constexpr wchar_t kAudio[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Audio";
inline constexpr wchar_t kProtected[] = L"DisableProtectedAudioDG";
inline constexpr wchar_t kProtectionBefore[] = L"ProtecaoAntes";

class AudioProtection {
public:
    enum class Restored { Done, KeptForOther, Failed };

    AudioProtection(Registry& registry, std::wstring stateKey) : registry_(registry), state_(std::move(stateKey)) {}

    bool isOff() const { return current() == 1u; }

    // remembers how windows was before the engine; a second installation must not overwrite that
    bool turnOff() {
        if (!registry_.open(state_) || !registry_.open(kAudio)) return false;
        const uint32_t now = current().value_or(kAbsent);
        if (now == 1 && before()) return true;
        return registry_.set(state_, kProtectionBefore, numberValue(now)) && registry_.set(kAudio, kProtected, numberValue(1));
    }

    Restored restore(bool anotherEffectNeedsIt) {
        const auto old = before();
        if (!old || *old == 1) return Restored::Done;
        if (anotherEffectNeedsIt) return Restored::KeptForOther;
        if (!registry_.open(kAudio)) return Restored::Failed;
        if (*old != kAbsent) return registry_.set(kAudio, kProtected, numberValue(*old)) ? Restored::Done : Restored::Failed;
        const bool gone = !registry_.value(kAudio, kProtected) || registry_.erase(kAudio, kProtected);
        return gone ? Restored::Done : Restored::Failed;
    }

private:
    static constexpr uint32_t kAbsent = 2;

    std::optional<uint32_t> current() const { return numberOf(registry_.value(kAudio, kProtected)); }
    std::optional<uint32_t> before() const { return numberOf(registry_.value(state_, kProtectionBefore)); }

    Registry& registry_;
    std::wstring state_;
};

}  // namespace afino
