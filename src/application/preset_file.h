// a preset in a file of its own, in the text that equalizer apo and autoeq use, so it also works outside afino
#pragma once
#include "../core/library.h"
#include <cmath>
#include <string>

namespace afino {

inline constexpr char kPresetTitle[] = "# Afino: ";

inline std::string presetText(const Preset& p) {
    // rounded down, so another equalizer never gets less room than it needs
    char pre[32];
    std::snprintf(pre, sizeof pre, "%.1f", std::floor(build(p.bands, {}).preDb * 10) / 10 + 0.0);
    std::string text = kPresetTitle + p.name + "\r\nPreamp: " + pre + " dB\r\n";
    int n = 0;
    for (const Band& b : p.bands) text += "Filter " + std::to_string(++n) + ": " + formatBand(b) + "\r\n";
    return text;
}

// a name that windows accepts for a file
inline std::string fileNameFor(const std::string& preset) {
    std::string name = cleanName(preset);
    for (char& c : name) if (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos) c = '-';
    while (!name.empty() && (name.back() == '.' || name.back() == ' ')) name.pop_back();
    return name.empty() ? "Preset" : name;
}

struct PresetFile {
    std::string name;
    std::vector<Band> bands;
    int skipped = 0;        // lines that say nothing to afino
    int changed = 0;        // filters that were beyond the limits
    bool channels = false;  // it has something for only one side
};

inline PresetFile readPreset(const std::string& text, const std::string& fileName) {
    PresetFile file{fileName};
    const auto read = parseText(text);
    file.skipped = read.skipped;
    for (const Band& b : read.bands) {
        file.bands.push_back(withinLimits(b));
        const Band& now = file.bands.back();
        file.changed += now.hz != b.hz || now.q != b.q || (usesGain(b.kind) && now.gainDb != b.gainDb);
    }
    const std::string autoEq = " ParametricEQ";
    if (file.name.ends_with(autoEq)) file.name.resize(file.name.size() - autoEq.size());
    for (size_t at = 0; at < text.size();) {
        const size_t end = (std::min)(text.find('\n', at), text.size());
        const std::string line = cleanName(text.substr(at, end - at));
        at = end + 1;
        if (line.starts_with(kPresetTitle)) file.name = line.substr(std::size(kPresetTitle) - 1);
        if (line.starts_with("Channel:") && cleanName(line.substr(8)) != "all") file.channels = true;
    }
    return file;
}

inline std::string importAdvice(const PresetFile& f) {
    const auto count = [](size_t n, const char* one, const char* many) { return n == 1 ? std::string("1 ") + one : std::to_string(n) + " " + many; };
    std::string text = count(f.bands.size(), "filtro.", "filtros.");
    if (f.skipped) text += " " + count(f.skipped, "linha ficou de fora.", "linhas ficaram de fora.");
    if (f.changed) text += " " + count(f.changed, "filtro passava dos limites e foi ajustado.", "filtros passavam dos limites e foram ajustados.");
    if (f.channels) text += " O arquivo separa os canais, e o Afino usa a mesma curva nos dois lados. Confira o som.";
    if (!f.skipped && !f.changed && !f.channels) text += " O som não muda até você usar o preset.";
    return text;
}

}  // namespace afino
