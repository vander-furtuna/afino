// the factory presets in the groups that the screens show
#pragma once
#include "../core/presets.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace afino {

struct PresetGroup {
    const char* name;
    std::vector<size_t> presets;  // positions in factoryPresets()
};

inline std::vector<PresetGroup> presetGroups() {
    std::vector<PresetGroup> groups = {{"Sem ajuste", {}}, {"Ajustes rápidos", {}}, {"Tradicionais", {}}, {"Profissionais", {}}};
    const auto place = [](PresetKind k) { return k == PresetKind::Flat ? 0 : k == PresetKind::Quick ? 1 : k == PresetKind::Traditional ? 2 : 3; };
    const auto& all = factoryPresets();
    for (size_t i = 0; i < all.size(); ++i) groups[place(all[i].kind)].presets.push_back(i);
    return groups;
}

// the small curve on the button of a preset: from the lowest sound (0) to the highest (1), between -1 and 1
inline constexpr int kPreviewPoints = 48;
inline double previewLevel(const Preset& p, double along) {
    return std::clamp(curveDb(p.bands.data(), p.bands.size(), 20 * std::pow(1000.0, along)) / 10, -1.0, 1.0);
}

}  // namespace afino
