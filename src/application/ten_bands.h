// the mode in the middle: ten fixed bands that the person only moves up and down
#pragma once
#include "band_editor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace afino {

inline constexpr size_t kTen = 10;
inline constexpr float kTenLimit = 12;

struct TenBand { const char* label; const char* spoken; Band band; };

// one for each octave; the ends also take what is beyond them, which follows the shelves of the presets
inline const std::array<TenBand, kTen>& tenBands() {
    static const std::array<TenBand, kTen> all{{
        {"31", "31 hertz", {Kind::LowShelf, 44.5f, 0, 0.71f}},
        {"62", "62 hertz", {Kind::Bell, 63, 0, 1}},
        {"125", "125 hertz", {Kind::Bell, 125, 0, 1}},
        {"250", "250 hertz", {Kind::Bell, 250, 0, 1}},
        {"500", "500 hertz", {Kind::Bell, 500, 0, 1}},
        {"1k", "1 quilohertz", {Kind::Bell, 1000, 0, 1}},
        {"2k", "2 quilohertz", {Kind::Bell, 2000, 0, 1}},
        {"4k", "4 quilohertz", {Kind::Bell, 4000, 0, 1}},
        {"8k", "8 quilohertz", {Kind::Bell, 8000, 0, 1}},
        {"16k", "16 quilohertz", {Kind::HighShelf, 11300, 0, 0.71f}},
    }};
    return all;
}

using TenGains = std::array<float, kTen>;

struct Ten {
    TenGains gain{};
    Draft others;        // cuts and filters of the advanced mode, which go on playing beside the ten
    bool exact = true;   // false when the ten only come close to the sound
    bool fits = true;    // false when the others leave no room for the ten
};

inline bool isTenBand(const Band& b, size_t slot) {
    const Band& t = tenBands()[slot].band;
    return b.kind == t.kind && b.hz == t.hz && b.q == t.q;
}

// the gains that come closest to a sound; reading the height at each frequency would count the neighbours twice
inline TenGains closestTen(const std::vector<Band>& sound) {
    constexpr int kPoints = 120;
    using Line = std::array<double, kPoints + 1>;
    const auto lineOf = [](const Band& b) {
        Line line{};
        Band one = b;
        if (!fit(one, 48000)) return line;
        const Coefficients k = design(one, 48000);
        for (int i = 0; i <= kPoints; ++i) line[i] = responseDb(k, 20 * std::pow(1000.0, i / static_cast<double>(kPoints)), 48000);
        return line;
    };
    Line wanted{};
    for (const Band& b : sound) { const Line line = lineOf(b); for (int i = 0; i <= kPoints; ++i) wanted[i] += line[i]; }

    std::array<double, kTen> gain{};
    // the shape of a filter changes a little with its gain, so a few rounds are enough
    for (int round = 0; round < 5; ++round) {
        Line rest = wanted;
        std::array<Line, kTen> slope;
        for (size_t j = 0; j < kTen; ++j) {
            Band b = tenBands()[j].band;
            b.gainDb = static_cast<float>(gain[j]);
            const Line now = lineOf(b);
            b.gainDb += 0.5f;
            slope[j] = lineOf(b);
            for (int i = 0; i <= kPoints; ++i) { slope[j][i] = (slope[j][i] - now[i]) * 2; rest[i] -= now[i]; }
        }
        // least squares, with a small weight that keeps neighbours from fighting each other
        double m[kTen][kTen + 1] = {};
        for (size_t a = 0; a < kTen; ++a) {
            for (int i = 0; i <= kPoints; ++i) {
                for (size_t b = 0; b < kTen; ++b) m[a][b] += slope[a][i] * slope[b][i];
                m[a][kTen] += slope[a][i] * rest[i];
            }
            m[a][a] += 0.03;
            m[a][kTen] -= 0.03 * gain[a];
        }
        for (size_t a = 0; a < kTen; ++a)
            for (size_t r = 0; r < kTen; ++r) {
                if (r == a) continue;
                const double part = m[r][a] / m[a][a];
                for (size_t c = a; c <= kTen; ++c) m[r][c] -= part * m[a][c];
            }
        for (size_t a = 0; a < kTen; ++a) gain[a] = std::clamp(gain[a] + m[a][kTen] / m[a][a], -double{kTenLimit}, double{kTenLimit});
    }
    TenGains out{};
    for (size_t j = 0; j < kTen; ++j) out[j] = static_cast<float>(std::round(gain[j] * 10) / 10) + 0.0f;
    return out;
}

// what the ten sliders show for the sound of now, with the tone of the simple mode inside
inline Ten tenOf(const TrayStatus& s, const std::vector<Preset>& all) {
    const Draft shown = shownBands(s, all);
    Ten ten;
    std::vector<Band> sound;
    bool front = shown.size() >= kTen;
    for (size_t i = 0; front && i < kTen; ++i) front = isTenBand(shown[i].band, i);
    if (front) {
        // made here: whatever comes after the ten was added in the advanced mode
        for (size_t i = 0; i < kTen; ++i) if (shown[i].on) ten.gain[i] = shown[i].band.gainDb;
        ten.others.assign(shown.begin() + kTen, shown.end());
    } else {
        // a saved preset keeps only the bands that do something
        std::array<bool, kTen> taken{};
        for (const auto& b : shown) {
            if (!b.on) continue;
            if (!usesGain(b.band.kind)) { ten.others.push_back(b); continue; }
            sound.push_back(b.band);
            size_t slot = 0;
            while (slot < kTen && (taken[slot] || !isTenBand(b.band, slot))) ++slot;
            if (slot == kTen) ten.exact = false;
            else { taken[slot] = true; ten.gain[slot] = b.band.gainDb; }
        }
        // what is unmarked does not play, so it only stays while there is room
        for (const auto& b : shown) if (!b.on && ten.others.size() < kUserBands - kTen) ten.others.push_back(b);
    }
    ten.fits = ten.others.size() <= kUserBands - kTen;
    if (hasTone(s.mix)) ten.exact = false;
    if (ten.exact) return ten;
    if (front) for (size_t i = 0; i < kTen; ++i) { sound.push_back(tenBands()[i].band); sound.back().gainDb = ten.gain[i]; }
    const Settings tone = build({}, {100, s.mix.bass, s.mix.mid, s.mix.treble});
    sound.insert(sound.end(), tone.bands, tone.bands + tone.count);
    ten.gain = closestTen(sound);
    return ten;
}

// the ten become the filters of the output, and the tone is already in them
inline Edit withTen(const TrayStatus& s, const Ten& ten, const std::vector<Preset>& all) {
    Draft now;
    for (size_t i = 0; i < kTen; ++i) { now.push_back({tenBands()[i].band}); now.back().band.gainDb = ten.gain[i]; }
    now.insert(now.end(), ten.others.begin(), ten.others.end());
    // all at zero is the flat preset as it was
    const Preset* preset = presetNamed(s.preset, all);
    const bool zero = std::all_of(ten.gain.begin(), ten.gain.end(), [](float g) { return g == 0; });
    if (zero && ten.others.empty() && preset && preset->bands.empty()) now.clear();
    Edit e = edited(s, now, all);
    e.mix = {};
    return e;
}

// under the sliders, only when there is something to know
inline std::string tenNote(const TrayStatus& s, const Ten& ten) {
    if (!ten.fits) return "Este ajuste tem cortes demais para caber junto das 10 faixas. Use o modo Avançado.";
    if (ten.exact && ten.others.empty() && ten.gain == TenGains{}) return "Mova uma faixa e clique em “Salvar” para criar um preset seu.";
    std::string text;
    if (!ten.exact) text = "As faixas mostram o formato aproximado de “" + s.preset + "”. Ao mover uma delas, o som passa a ser o das 10 faixas.";
    const auto playing = std::count_if(ten.others.begin(), ten.others.end(), [](const DraftBand& b) { return b.on; });
    if (playing) text += (text.empty() ? "" : " ") + (playing == 1 ? std::string("Mais 1 filtro continua tocando junto. Veja") : "Mais " + std::to_string(playing) + " filtros continuam tocando junto. Veja") + " no modo Avançado.";
    return text;
}

}  // namespace afino
