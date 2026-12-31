// what the simple mode says about the sound, without hertz or Q
#pragma once
#include "../core/library.h"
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

inline const Preset* presetNamed(const std::string& name, const std::vector<Preset>& all) {
    for (const auto& p : all) if (name == p.name) return &p;
    return nullptr;
}

// the filters in use, before the strength and the tone
inline std::vector<Band> bandsNow(const TrayStatus& s, const std::vector<Preset>& all) {
    if (s.draft) return playing(*s.draft);
    const Preset* preset = presetNamed(s.preset, all);
    return preset ? preset->bands : std::vector<Band>{};
}

// strength multiplies the gains of the preset, so a flat one has nothing to change
inline bool strengthMatters(const TrayStatus& s, const std::vector<Preset>& all = factoryPresets()) {
    for (const Band& b : bandsNow(s, all)) if (b.gainDb != 0) return true;
    return false;
}
inline bool isFlat(const TrayStatus& s, const std::vector<Preset>& all) {
    return bandsNow(s, all).empty();
}
inline std::string strengthText(const TrayStatus& s, const std::vector<Preset>& all = factoryPresets()) { return strengthMatters(s, all) ? percent(s.mix.strength) : isFlat(s, all) ? "Sem preset" : "Sem efeito"; }

// what is playing now: with nothing applied, the curve is flat
inline Settings heardNow(const TrayStatus& s, const std::vector<Preset>& all = factoryPresets()) {
    const bool applied = s.on && s.ready && !s.comparing;
    return applied ? build(bandsNow(s, all), s.mix, true, s.preGain) : Settings{};
}

inline std::string soundPhrase(const TrayStatus& s, const Settings& heard, bool advanced = false) {
    if (s.ready && !s.on && s.everywhere) return "Som original, só nesta saída";
    if (!s.on || !s.ready) return "Som original";
    if (s.comparing) return "Ouvindo sem efeito";
    if (s.preGain) return "Pré-ganho manual de " + decibels(*s.preGain) + (advanced ? "" : ", escolhido no modo Avançado");
    if (std::lround(heard.preDb * 10) == 0) return "Sem mudança no volume";
    return "Volume reduzido em " + decibels(-heard.preDb).substr(1) + " para não distorcer";
}

// what the dialog says about a name; the presets of the person can be saved over, never by a rename
inline std::string nameAdvice(NameProblem p, bool renaming) {
    switch (p) {
        case NameProblem::TooLong: return "O nome pode ter até 40 letras.";
        case NameProblem::Factory: return "Este nome já é de um preset do Afino.";
        case NameProblem::Taken: return renaming ? "Você já tem um preset com este nome." : "Você já tem um preset com este nome. Ele passa a ter o ajuste atual.";
        case NameProblem::NoRoom: return "Você já tem 50 presets. Apague um para salvar outro.";
        default: return "";
    }
}
inline bool nameWorks(NameProblem p, bool renaming) { return p == NameProblem::None || (p == NameProblem::Taken && !renaming); }

// only something that changes the sound and fits in the engine is worth keeping
inline bool canSave(const TrayStatus& s, const std::vector<Preset>& all) {
    if (!s.ready) return false;
    const size_t n = frozen(bandsNow(s, all), s.mix).size();
    return n > 0 && n <= kUserBands;
}

}  // namespace afino
