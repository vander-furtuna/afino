#include "../../src/application/preset_groups.h"
#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace afino;

TEST_CASE("every factory preset shows up in exactly one group") {
    const auto groups = presetGroups();
    std::set<size_t> seen;
    for (const auto& g : groups) {
        INFO(g.name);
        CHECK_FALSE(g.presets.empty());
        for (const size_t i : g.presets) CHECK(seen.insert(i).second);
    }
    CHECK(seen.size() == factoryPresets().size());
}

TEST_CASE("the groups come in the order of the screen") {
    const auto groups = presetGroups();
    REQUIRE(groups.size() == 4);
    CHECK(groups[0].presets.size() == 1);
    CHECK(groups[1].presets.size() == 9);
    CHECK(groups[2].presets.size() == 8);
    CHECK(groups[3].presets.size() == 8);
    CHECK(std::string(factoryPresets()[groups[0].presets[0]].name) == "Plano");
}
