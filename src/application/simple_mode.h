// what the simple mode says about the sound, without hertz or Q
#pragma once
#include "window_messages.h"
#include <cstdio>
#include <string>

namespace afino {

inline std::string decibels(float v) {
    const long tenths = std::lround(v * 10);
    char text[32];
    std::snprintf(text, sizeof text, "%s%ld,%ld dB", tenths > 0 ? "+" : tenths < 0 ? "−" : "", std::labs(tenths) / 10, std::labs(tenths) % 10);
    return text;
}
inline std::string percent(float v) { return std::to_string(std::lround(v)) + "%"; }

inline const Preset* presetNamed(const std::string& name) {
    for (const auto& p : factoryPresets()) if (name == p.name) return &p;
    return nullptr;
}

// strength multiplies the gains of the preset, so a flat one has nothing to change
inline bool strengthMatters(const TrayStatus& s) {
    const Preset* preset = presetNamed(s.preset);
    if (preset) for (const Band& b : preset->bands) if (b.gainDb != 0) return true;
    return false;
}
inline std::string strengthText(const TrayStatus& s) { return strengthMatters(s) ? percent(s.mix.strength) : "Sem preset"; }

// what is playing now: with nothing applied, the curve is flat
inline Settings heardNow(const TrayStatus& s) {
    const Preset* preset = presetNamed(s.preset);
    const bool applied = s.on && s.ready && !s.comparing;
    return applied ? build(preset ? preset->bands : std::vector<Band>{}, s.mix) : Settings{};
}

inline std::string soundPhrase(const TrayStatus& s, const Settings& heard) {
    if (!s.on || !s.ready) return "Som original";
    if (s.comparing) return "Ouvindo sem efeito";
    if (std::lround(heard.preDb * 10) == 0) return "Sem mudança no volume";
    return "Volume reduzido em " + decibels(-heard.preDb).substr(1) + " para não distorcer";
}

}  // namespace afino
