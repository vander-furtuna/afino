// what the person chose, and the text it is kept in
#pragma once
#include "draft.h"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

namespace afino {

// tone in tenths of dB and strength in percent, so no decimal sign depends on the language of windows
inline std::string formatMix(const Mix& m) {
    const auto tenths = [](float v) { return std::to_string(std::lround(v * 10)); };
    return tenths(m.bass) + ";" + tenths(m.mid) + ";" + tenths(m.treble) + ";" + std::to_string(std::lround(m.strength));
}

// what goes over the limits of the screen is brought back to them
inline std::optional<Mix> parseMix(const std::string& text) {
    long v[4] = {};
    const char* at = text.c_str();
    for (int i = 0; i < 4; ++i) {
        char* stop = nullptr;
        v[i] = std::strtol(at, &stop, 10);
        if (stop == at || *stop != (i < 3 ? ';' : 0)) return std::nullopt;
        at = stop + 1;
    }
    const auto tone = [](long n) { return static_cast<float>(std::clamp(n, -120L, 120L)) / 10; };
    return Mix{static_cast<float>(std::clamp(v[3], 0L, 100L)), tone(v[0]), tone(v[1]), tone(v[2])};
}

// in tenths of dB too
inline std::string formatPreGain(float v) { return std::to_string(std::lround(v * 10)); }
inline std::optional<float> parsePreGain(const std::string& text) {
    char* stop = nullptr;
    const long v = std::strtol(text.c_str(), &stop, 10);
    if (stop == text.c_str() || *stop) return std::nullopt;
    return static_cast<float>(std::clamp(v, std::lround(kLowestPreDb * 10), std::lround(kHighestPreDb * 10))) / 10;
}
inline bool samePreGain(const std::optional<float>& a, const std::optional<float>& b) {
    return a.has_value() == b.has_value() && (!a || formatPreGain(*a) == formatPreGain(*b));
}

inline bool sameMix(const Mix& a, const Mix& b) { return formatMix(a) == formatMix(b); }

// the numbers are saved in the file of each person, so the order stays
enum class Shortcut { CtrlAltE, CtrlAltF9, None, Count };

struct Preferences {
    bool on = true;
    Shortcut shortcut = Shortcut::CtrlAltF9;  // windows reads AltGr as Ctrl + Alt, and AltGr + E types a sign on brazilian keyboards
    std::map<std::string, std::string> presets;  // output, in upper case -> preset
    std::map<std::string, Mix> mixes;            // the same, for tone and strength
    std::map<std::string, Draft> drafts;         // the same, for filters changed and not saved yet
    std::map<std::string, float> preGains;       // the same, only where the person chose the volume by hand
    std::set<std::string> silent;                // outputs with their own switch off

    Mix mixOf(const std::string& output) const {
        const auto it = mixes.find(output);
        return it == mixes.end() ? Mix{} : it->second;
    }
    bool plays(const std::string& output) const { return on && !silent.count(output); }
    void turnOn(const std::string& output) {
        on = true;
        silent.erase(output);
    }
    // the main switch speaks about the output in use, so turning it on always brings the sound back
    void toggle(const std::string& output) {
        if (plays(output)) on = false;
        else turnOn(output);
    }
    void switchAt(const std::string& output, bool now) {
        if (now) silent.erase(output);
        else silent.insert(output);
    }
    // whoever picks a sound wants to hear it, so both of these turn the equalizer on
    void choose(const std::string& output, const std::string& preset) {
        turnOn(output);
        pick(output, preset);
    }
    // for an output that may be away: the main switch stays as it is
    void chooseAt(const std::string& output, const std::string& preset) {
        silent.erase(output);
        pick(output, preset);
    }
    // a new preset starts with a neutral tone and the automatic volume, and the strength stays as the person likes it
    void pick(const std::string& output, const std::string& preset) {
        if (std::exchange(presets[output], preset) == preset) return;
        drafts.erase(output);
        preGains.erase(output);
        const auto it = mixes.find(output);
        if (it != mixes.end()) it->second = Mix{it->second.strength};
    }
    // the new preset already carries the tone and the strength
    void saved(const std::string& output, const std::string& preset) {
        presets[output] = preset;
        mixes.erase(output);
        drafts.erase(output);
    }
    void renamed(const std::string& before, const std::string& now) {
        for (auto& [output, preset] : presets) if (preset == before) preset = now;
    }
    void removed(const std::string& preset) {
        for (auto it = presets.begin(); it != presets.end();) {
            if (it->second != preset) { ++it; continue; }
            if (const auto mix = mixes.find(it->first); mix != mixes.end()) mix->second = Mix{mix->second.strength};
            drafts.erase(it->first);
            preGains.erase(it->first);
            it = presets.erase(it);
        }
    }
    void adjust(const std::string& output, const Mix& mix) {
        turnOn(output);
        mixes[output] = mix;
    }
    void edit(const std::string& output, const std::string& preset, const Mix& mix, const std::optional<Draft>& draft, const std::optional<float>& preGain = std::nullopt) {
        adjust(output, mix);
        presets[output] = preset;
        if (draft) drafts[output] = *draft;
        else drafts.erase(output);
        if (preGain) preGains[output] = *preGain;
        else preGains.erase(output);
    }
    std::optional<float> preGainOf(const std::string& output) const {
        const auto it = preGains.find(output);
        return it == preGains.end() ? std::nullopt : std::optional(it->second);
    }
    const Draft* draftOf(const std::string& output) const {
        const auto it = drafts.find(output);
        return it == drafts.end() ? nullptr : &it->second;
    }
};

inline constexpr char kMixSuffix[] = ".AJUSTE", kDraftSuffix[] = ".FILTROS", kPreGainSuffix[] = ".PREGANHO", kSilentSuffix[] = ".DESLIGADA";

// a line that makes no sense is left out and the rest still counts
inline Preferences parsePreferences(const std::string& text) {
    Preferences p;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t split = line.find('=');
        if (split == std::string::npos || split == 0) continue;
        std::string name = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (name == "ligado") p.on = value != "0";
        else if (name == "atalho") {
            if (value.size() == 1 && value[0] >= '0' && value[0] < '0' + static_cast<int>(Shortcut::Count)) p.shortcut = static_cast<Shortcut>(value[0] - '0');
        } else if (name[0] == '{') {
            for (char& c : name) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
            const size_t close = name.find('}');
            if (close != std::string::npos && name.substr(close + 1) == kMixSuffix) {
                if (const auto mix = parseMix(value)) p.mixes[name.substr(0, close + 1)] = *mix;
            } else if (close != std::string::npos && name.substr(close + 1) == kDraftSuffix) {
                if (const auto draft = parseDraft(value)) p.drafts[name.substr(0, close + 1)] = *draft;
            } else if (close != std::string::npos && name.substr(close + 1) == kPreGainSuffix) {
                if (const auto gain = parsePreGain(value)) p.preGains[name.substr(0, close + 1)] = *gain;
            } else if (close != std::string::npos && name.substr(close + 1) == kSilentSuffix) {
                if (value == "1") p.silent.insert(name.substr(0, close + 1));
            } else p.presets[name] = value;
        }
    }
    return p;
}

inline std::string formatPreferences(const Preferences& p) {
    std::string text = std::string("ligado=") + (p.on ? "1" : "0") + "\natalho=" + std::to_string(static_cast<int>(p.shortcut)) + "\n";
    for (const auto& [output, preset] : p.presets) text += output + "=" + preset + "\n";
    for (const auto& [output, mix] : p.mixes) if (!sameMix(mix, {})) text += output + kMixSuffix + "=" + formatMix(mix) + "\n";
    for (const auto& [output, draft] : p.drafts) text += output + kDraftSuffix + "=" + formatDraft(draft) + "\n";
    for (const auto& [output, gain] : p.preGains) text += output + kPreGainSuffix + "=" + formatPreGain(gain) + "\n";
    for (const auto& output : p.silent) text += output + kSilentSuffix + "=1\n";
    return text;
}

}  // namespace afino
