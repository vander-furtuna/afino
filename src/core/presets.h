// factory presets, tone controls and the text format shared with other equalizers
#pragma once
#include "filters.h"
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

namespace afino {

enum class PresetKind { Flat, Traditional, Professional, Quick, Own };

struct Preset {
    std::string name;
    std::string use;
    std::vector<Band> bands;
    PresetKind kind = PresetKind::Professional;
};

// gains from the android presets (apache 2.0); the width is our choice
inline std::vector<Band> fiveBands(float a, float b, float c, float d, float e) {
    std::vector<Band> v;
    const float hz[] = {60, 230, 910, 3600, 14000}, db[] = {a, b, c, d, e};
    for (int i = 0; i < 5; ++i) if (db[i] != 0) v.push_back({Kind::Bell, hz[i], db[i], 0.7f});
    return v;
}

inline const std::vector<Preset>& factoryPresets() {
    static const std::vector<Preset> list = {
        {"Plano", "sem ajuste", {}, PresetKind::Flat},
        {"Clássica", "tradicional", fiveBands(5, 3, -2, 4, 4), PresetKind::Traditional},
        {"Dance", "tradicional", fiveBands(6, 0, 2, 4, 1), PresetKind::Traditional},
        {"Folk", "tradicional", fiveBands(3, 0, 0, 2, -1), PresetKind::Traditional},
        {"Heavy metal", "tradicional", fiveBands(4, 1, 9, 3, 0), PresetKind::Traditional},
        {"Hip hop", "tradicional", fiveBands(5, 3, 0, 1, 3), PresetKind::Traditional},
        {"Jazz", "tradicional", fiveBands(4, 2, -2, 2, 5), PresetKind::Traditional},
        {"Pop", "tradicional", fiveBands(-1, 2, 5, 1, -2), PresetKind::Traditional},
        {"Rock", "tradicional", fiveBands(5, 3, -1, 3, 5), PresetKind::Traditional},
        {"Grave de referência", "fone de som neutro", {{Kind::LowShelf, 105, 6, 0.71f}}},
        {"Grave contido", "menos grave que a referência", {{Kind::LowShelf, 105, 4, 0.71f}}},
        {"Grave reforçado", "mais grave que a referência", {{Kind::LowShelf, 105, 10, 0.71f}}},
        {"Sala de referência", "caixas neutras na sala", {{Kind::LowShelf, 105, 6.6f, 0.71f}, {Kind::HighShelf, 2500, -2.4f, 0.71f}}},
        {"Sala hi-fi 1974", "caixas, som mais suave", {{Kind::HighShelf, 304, -1.2f, 0.71f}, {Kind::HighShelf, 2900, -4.7f, 0.34f}}},
        {"Cinema (curva X)", "conferir mixagem de cinema", {{Kind::HighShelf, 3180, -3, 0.87f}, {Kind::HighShelf, 11300, -10.2f, 0.52f}}},
        {"Volume baixo", "ouvir baixo sem perder grave", {{Kind::LowShelf, 131, 11.7f, 0.35f}, {Kind::HighShelf, 10200, 4.5f, 0.83f}}},
        {"Voz clara", "aulas, chamadas e podcasts", {{Kind::HighPass, 80, 0, 0.71f}, {Kind::Bell, 200, -2, 1}, {Kind::Bell, 1800, 3, 0.8f}}},
        // simple needs, with values of our own
        {"Mais graves", "reforça a batida", {{Kind::LowShelf, 120, 5, 0.71f}}, PresetKind::Quick},
        {"Menos graves", "tira o som abafado", {{Kind::LowShelf, 120, -5, 0.71f}}, PresetKind::Quick},
        {"Mais agudos", "mais brilho", {{Kind::HighShelf, 6000, 5, 0.71f}}, PresetKind::Quick},
        {"Menos agudos", "menos chiado", {{Kind::HighShelf, 6000, -5, 0.71f}}, PresetKind::Quick},
        {"Vocais", "voz à frente da música", {{Kind::LowShelf, 150, -3, 0.71f}, {Kind::Bell, 2500, 4, 0.7f}}, PresetKind::Quick},
        {"Quente", "encorpado e macio", {{Kind::LowShelf, 200, 3, 0.6f}, {Kind::HighShelf, 4000, -3, 0.6f}}, PresetKind::Quick},
        {"Alto-falantes pequenos", "notebooks e caixas pequenas", {{Kind::HighPass, 90, 0, 0.71f}, {Kind::Bell, 180, 4, 0.9f}, {Kind::HighShelf, 5000, 2, 0.71f}}, PresetKind::Quick},
        {"Eletrônica", "batida forte e brilho", {{Kind::LowShelf, 90, 6, 0.71f}, {Kind::Bell, 500, -2, 0.8f}, {Kind::HighShelf, 8000, 4, 0.71f}}, PresetKind::Quick},
        {"Acústica", "violão, voz e piano", {{Kind::Bell, 200, 2, 0.7f}, {Kind::Bell, 2500, 1.5f, 0.8f}, {Kind::HighShelf, 9000, 3, 0.71f}}, PresetKind::Quick},
    };
    return list;
}

struct Mix {
    float strength = 100, bass = 0, mid = 0, treble = 0;
};

// height of the curve at one frequency, in dB, to draw it
inline double curveDb(const Band* bands, size_t count, double hz, double rate = 48000) {
    double db = 0;
    for (size_t i = 0; i < count; ++i) {
        Band b = bands[i];
        if (fit(b, rate)) db += responseDb(design(b, rate), hz, rate);
    }
    return db;
}

// highest point of the whole curve, in dB
inline double peakDb(const Settings& s, double rate = 48000) {
    Coefficients k[kMaxBands];
    uint32_t n = 0;
    double peak = -1000;
    for (uint32_t i = 0; i < s.count; ++i) {
        Band b = s.bands[i];
        if (fit(b, rate)) k[n++] = design(b, rate);
    }
    for (int i = 0; i <= 600; ++i) {
        double db = 0;
        for (uint32_t j = 0; j < n; ++j) db += responseDb(k[j], 20 * std::pow(1000.0, i / 600.0), rate);
        peak = std::fmax(peak, db);
    }
    return peak;
}

// strength scales the gains; the volume drops by the highest point so nothing distorts
// a volume chosen by the person takes the place of that drop, and then only the limiter holds the peaks
inline Settings build(const std::vector<Band>& bands, const Mix& mix, bool on = true, std::optional<float> preGain = std::nullopt) {
    Settings s;
    s.on = on;
    for (Band b : bands) {
        if (s.count == kUserBands) break;
        b.gainDb *= mix.strength / 100;
        s.bands[s.count++] = b;
    }
    if (mix.bass != 0) s.bands[s.count++] = {Kind::LowShelf, 120, mix.bass, 0.71f};
    if (mix.mid != 0) s.bands[s.count++] = {Kind::Bell, 1000, mix.mid, 0.6f};
    if (mix.treble != 0) s.bands[s.count++] = {Kind::HighShelf, 5000, mix.treble, 0.71f};
    s.preDb = preGain.value_or(0);
    sanitize(s);
    if (preGain) return s;
    // the top moves a little with the sample rate, so take the highest of the usual ones
    for (const double rate : {44100.0, 48000.0, 96000.0}) s.preDb = std::fmin(s.preDb, static_cast<float>(-peakDb(s, rate)));
    return s;
}

// the original sound at the volume of the preset; the louder of two sounds seems better, so a fair comparison needs them level
inline Settings originalAtSameVolume(Settings s) {
    s.count = 0;
    return s;
}

struct Imported {
    std::vector<Band> bands;
    float preDb = 0;
    bool hasPre = false;
    int skipped = 0;
};

// reads the parametric text written by equalizer apo and autoeq
inline Imported parseText(const std::string& text) {
    Imported r;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(at, end - at);
        at = end + 1;
        std::vector<std::string> w;
        for (size_t i = 0; i < line.size();) {
            while (i < line.size() && static_cast<unsigned char>(line[i]) <= ' ') ++i;
            size_t j = i;
            while (j < line.size() && static_cast<unsigned char>(line[j]) > ' ') ++j;
            if (j > i) w.push_back(line.substr(i, j - i));
            i = j;
        }
        if (w.empty() || w[0][0] == '#') continue;
        // the number that follows a word; false when there is none
        const auto after = [&](const char* word, float& v) {
            for (size_t i = 0; i + 1 < w.size(); ++i)
                if (w[i] == word) {
                    char* stop = nullptr;
                    v = std::strtof(w[i + 1].c_str(), &stop);
                    return stop != w[i + 1].c_str() && *stop == 0 && std::isfinite(v);
                }
            return false;
        };
        if (w[0] == "Preamp:") {
            r.hasPre = after("Preamp:", r.preDb) || r.hasPre;
            continue;
        }
        if (w[0].compare(0, 6, "Filter") != 0) { ++r.skipped; continue; }
        size_t i = 1;
        while (i < w.size() && w[i] != "ON" && w[i] != "OFF") ++i;
        if (i < w.size() && w[i] == "OFF") continue;
        const std::string type = i + 1 < w.size() ? w[i + 1] : "";
        Band b;
        bool ok = after("Fc", b.hz), gain = true;
        const bool q = after("Q", b.q);
        if (type == "PK" || type == "PEQ") { b.kind = Kind::Bell; ok = ok && q; }
        else if (type == "LSC") b.kind = Kind::LowShelf;
        else if (type == "HSC") b.kind = Kind::HighShelf;
        else {
            gain = false;
            if (type == "HP" || type == "HPQ") b.kind = Kind::HighPass;
            else if (type == "LP" || type == "LPQ") b.kind = Kind::LowPass;
            else if (type == "NO") { b.kind = Kind::Notch; if (!q) b.q = 10; }
            else ok = false;
        }
        if (gain) ok = after("Gain", b.gainDb) && ok;
        if (!ok || r.bands.size() == kUserBands) ++r.skipped;
        else r.bands.push_back(b);
    }
    return r;
}

}  // namespace afino
