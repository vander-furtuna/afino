// the factory presets in the groups that the screens show
#pragma once
#include "../core/presets.h"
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

}  // namespace afino
