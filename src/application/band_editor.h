// what the advanced mode does with the filters, and how it writes and reads their numbers
#pragma once
#include "simple_mode.h"
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace afino {

inline const char* kindName(Kind kind) {
    const char* names[] = {"Sino", "Prateleira grave", "Prateleira aguda", "Passa-altas", "Passa-baixas", "Corte estreito"};
    static_assert(std::size(names) == static_cast<size_t>(Kind::Count));
    return names[static_cast<int>(kind)];
}

// ---- numbers, always with a comma, whatever the language of windows is
inline std::string shortNumber(double v, int places) {
    char text[32];
    std::snprintf(text, sizeof text, "%.*f", places, v);
    std::string s = text;
    for (char& c : s) if (c == '.') c = ',';
    if (places > 0) while (s.back() == '0' || s.back() == ',') { const bool sign = s.back() == ','; s.pop_back(); if (sign) break; }
    return s;
}
inline std::string hertz(float v) { return std::lround(v) >= 1000 ? shortNumber(v / 1000, 2) + " kHz" : shortNumber(v, v < 100 ? 1 : 0) + " Hz"; }
inline std::string quality(float v) {
    char text[32];
    std::snprintf(text, sizeof text, "%ld,%02ld", std::lround(v * 100) / 100, std::lround(v * 100) % 100);
    return text;
}

struct Typed { double value = 0; bool kilo = false, split = false; };

// accepts a comma or a point, the long minus sign, and the units of the screen
inline std::optional<Typed> readNumber(const std::string& text) {
    std::string s;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text.compare(i, 3, "−") == 0) { s += '-'; i += 2; continue; }
        const char c = text[i];
        if (c != ' ' && c != '\t') s += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    }
    Typed t;
    size_t i = 0;
    const bool minus = !s.empty() && s[0] == '-';
    if (!s.empty() && (s[0] == '-' || s[0] == '+')) ++i;
    double scale = 1;
    int digits = 0;
    for (; i < s.size(); ++i) {
        if (s[i] >= '0' && s[i] <= '9') {
            if (++digits > 12) return std::nullopt;
            t.value = t.value * 10 + (s[i] - '0');
            if (t.split) scale *= 10;
        } else if ((s[i] == ',' || s[i] == '.') && !t.split) t.split = true;
        else break;
    }
    if (!digits) return std::nullopt;
    t.value = (minus ? -t.value : t.value) / scale;
    const std::string unit = s.substr(i);
    t.kilo = unit == "k" || unit == "khz";
    if (!unit.empty() && !t.kilo && unit != "hz" && unit != "db") return std::nullopt;
    return t;
}
// "3,2" and "3.200" can only be kilohertz, because nobody hears three hertz
inline std::optional<float> readHertz(const std::string& text) {
    const auto t = readNumber(text);
    if (!t || t->value <= 0) return std::nullopt;
    return static_cast<float>(std::clamp(t->value * (t->kilo || (t->split && t->value < 20) ? 1000 : 1), 20.0, 20000.0));
}
inline std::optional<float> readDecibels(const std::string& text) {
    const auto t = readNumber(text);
    if (!t || t->kilo) return std::nullopt;
    return static_cast<float>(std::round(std::clamp(t->value, -24.0, 24.0) * 10) / 10);
}
inline std::optional<float> readQuality(const std::string& text) {
    const auto t = readNumber(text);
    if (!t || t->kilo || t->value <= 0) return std::nullopt;
    return static_cast<float>(std::round(std::clamp(t->value, 0.1, 10.0) * 100) / 100);
}

inline std::optional<float> readPreGain(const std::string& text) {
    const auto t = readNumber(text);
    if (!t || t->kilo) return std::nullopt;
    return static_cast<float>(std::round(std::clamp<double>(t->value, kLowestPreDb, kHighestPreDb) * 10) / 10);
}

// three digits are finer than anyone hears, and easy to read
inline float roundHertz(double hz) {
    hz = std::clamp(hz, 20.0, 20000.0);
    const double step = std::pow(10, std::floor(std::log10(hz)) - 2);
    return static_cast<float>(std::round(hz / step) * step);
}
inline float stepHertz(float hz, int steps) { return roundHertz(hz * std::pow(2, steps / 12.0)); }
inline float stepDecibels(float db, int steps) { return static_cast<float>(std::clamp(std::round(db * 10) / 10 + steps * 0.5, -24.0, 24.0)); }
inline float stepQuality(float q, int steps) { return static_cast<float>(std::clamp(std::round(q * std::pow(1.1, steps) * 100) / 100, 0.1, 10.0)); }

// ---- the volume before the filters
inline float automaticPreGain(const TrayStatus& s, const std::vector<Preset>& all) { return build(bandsNow(s, all), s.mix).preDb; }
inline float stepPreGain(float db, int steps) { return static_cast<float>(std::clamp<double>(std::round(db * 10) / 10 + steps * 0.5, kLowestPreDb, kHighestPreDb)); }
// only when the person asked for more volume than the curve leaves room for
inline std::string preGainAdvice(const TrayStatus& s, const std::vector<Preset>& all) {
    const float room = automaticPreGain(s, all);
    if (!s.preGain || std::lround(*s.preGain * 10) <= std::lround(room * 10)) return "";
    return "Acima de " + decibels(room) + ", que é o valor automático, os picos podem passar do limite. O Afino segura esses picos, mas o som pode perder impacto.";
}

inline std::string metersText(const Meters& m, bool applied) {
    if (m.peak() <= kQuietDb) return "Nada tocando agora.";
    const std::string peak = "Pico na saída: " + decibels(m.peak()) + ".";
    if (!applied) return peak;
    // a tenth of a dB is not something to worry about
    if (m.held() > 0.1f) return peak + " O Afino segurou até " + decibels(m.held()).substr(1) + " dos picos.";
    return peak + " Sem distorção.";
}

// ---- the filters
struct Edit {
    std::string preset;
    Mix mix;
    std::optional<Draft> draft;  // none while the preset is as it was saved
    std::optional<float> preGain;
};
inline Edit editOf(const TrayStatus& s) { return {s.preset, s.mix, s.draft, s.preGain}; }
inline bool sameEdit(const Edit& a, const Edit& b) { return a.preset == b.preset && sameMix(a.mix, b.mix) && sameDraft(a.draft, b.draft) && samePreGain(a.preGain, b.preGain); }

// the strength is already in the gains, so each number is what plays
inline Draft shownBands(const TrayStatus& s, const std::vector<Preset>& all) {
    Draft shown;
    if (s.draft) shown = *s.draft;
    else if (const Preset* preset = presetNamed(s.preset, all)) for (const Band& b : preset->bands) shown.push_back({b});
    for (auto& b : shown) b.band.gainDb *= s.mix.strength / 100;
    return shown;
}

// the strength went into the gains; what became equal to the preset again is not a change
inline Edit edited(const TrayStatus& s, const Draft& now, const std::vector<Preset>& all) {
    Edit e{s.preset, s.mix, now, s.preGain};
    e.mix.strength = 100;
    Draft original;
    if (const Preset* preset = presetNamed(s.preset, all)) for (const Band& b : preset->bands) original.push_back({b});
    if (sameDraft(now, original)) e.draft.reset();
    return e;
}

// the middle of the widest empty stretch, as the ear measures it
inline float freeSpot(const Draft& draft) {
    std::vector<double> at{std::log(20.0), std::log(20000.0)};
    for (const auto& b : draft) at.push_back(std::log(std::clamp<double>(b.band.hz, 20, 20000)));
    if (at.size() == 2) return 1000;
    std::sort(at.begin(), at.end());
    size_t best = 1;
    for (size_t i = 1; i < at.size(); ++i) if (at[i] - at[i - 1] > at[best] - at[best - 1] + 1e-9) best = i;
    return roundHertz(std::exp((at[best] + at[best - 1]) / 2));
}

inline bool hasTone(const Mix& m) { return m.bass != 0 || m.mid != 0 || m.treble != 0; }
inline std::string toneNote(const Mix& m) {
    std::string parts;
    for (const auto& [name, value] : {std::pair{"graves", m.bass}, std::pair{"médios", m.mid}, std::pair{"agudos", m.treble}})
        if (value != 0) parts += (parts.empty() ? "" : ", ") + std::string(name) + " " + decibels(value);
    return parts.empty() ? "" : "O tom do modo Simples soma a esta lista: " + parts + ".";
}
// the same sound with the tone as filters of the list; none when they do not fit
inline std::optional<Edit> toneAsBands(const TrayStatus& s, const std::vector<Preset>& all) {
    Draft now = shownBands(s, all);
    const Settings tone = build({}, {100, s.mix.bass, s.mix.mid, s.mix.treble});
    if (now.size() + tone.count > kUserBands) return std::nullopt;
    for (uint32_t i = 0; i < tone.count; ++i) now.push_back({tone.bands[i]});
    Edit e = edited(s, now, all);
    e.mix = {};
    return e;
}

// room for everything on the screen: 12 dB to each side, or 24 when a filter needs it
inline double curveRange(const Draft& draft, double highest) {
    for (const auto& b : draft) highest = (std::max)(highest, std::fabs(static_cast<double>(b.band.gainDb)));
    return highest > 12.05 ? 24 : 12;
}

// every change of the sound is a step, wherever it was made, so a preset picked by mistake does not cost the work
class History {
public:
    // true when it is a new step
    bool see(const std::string& output, const Edit& now) {
        if (!now_ || output != output_) {
            const bool first = !now_ || !past_.empty() || !future_.empty();
            past_.clear();
            future_.clear();
            output_ = output;
            now_ = now;
            return first;
        }
        if (sameEdit(*now_, now)) return false;
        past_.push_back(*std::exchange(now_, now));
        if (past_.size() > kMost) past_.erase(past_.begin());
        future_.clear();
        return true;
    }
    // something that is not a step yet also has a way back
    bool canUndo(const std::string& output, const Edit& now) const { return now_ && output == output_ && (!past_.empty() || !sameEdit(*now_, now)); }
    bool canUndo() const { return !past_.empty(); }
    bool canRedo() const { return !future_.empty(); }
    std::optional<Edit> undo() { return go(past_, future_); }
    std::optional<Edit> redo() { return go(future_, past_); }

private:
    std::optional<Edit> go(std::vector<Edit>& from, std::vector<Edit>& to) {
        if (from.empty()) return std::nullopt;
        to.push_back(*now_);
        now_ = from.back();
        from.pop_back();
        return now_;
    }
    static constexpr size_t kMost = 100;
    std::string output_;
    std::optional<Edit> now_;
    std::vector<Edit> past_, future_;
};

}  // namespace afino
