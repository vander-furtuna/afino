// the factory presets in the groups that the screens show
#pragma once
#include "../core/presets.h"
#include <cstddef>
#include <string_view>
#include <vector>

namespace afino {

struct PresetGroup {
    const char* name;
    std::vector<size_t> presets;  // positions in factoryPresets()
};

inline std::vector<PresetGroup> presetGroups() {
    std::vector<PresetGroup> groups = {{"Sem ajuste", {}}, {"Tradicionais", {}}, {"Profissionais", {}}};
    const auto& all = factoryPresets();
    for (size_t i = 0; i < all.size(); ++i) {
        const size_t group = all[i].bands.empty() ? 0 : std::string_view(all[i].use) == "tradicional" ? 1 : 2;
        groups[group].presets.push_back(i);
    }
    return groups;
}

}  // namespace afino
