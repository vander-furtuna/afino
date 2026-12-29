#include "../../src/application/preset_tiles.h"
#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace afino;

namespace {
const TileSizes kSizes{3, 100, 60, 6, 20};
}

TEST_CASE("every preset has its own place in the panel") {
    const PresetTiles t = layOut(presetGroups(), kSizes);
    std::set<std::pair<int, int>> places;
    std::set<size_t> presets;
    for (const auto& tile : t.tiles) {
        CHECK(places.insert({tile.x, tile.y}).second);
        CHECK(presets.insert(tile.preset).second);
        CHECK(tile.x + kSizes.width <= 3 * 100 + 2 * 6);
        CHECK(tile.y + kSizes.height <= t.height);
    }
    CHECK(presets.size() == factoryPresets().size());
    CHECK(t.titles.size() == 4);
}

TEST_CASE("the arrows walk through the panel without leaving it") {
    const PresetTiles t = layOut({{"a", {0}}, {"b", {1, 2, 3, 4, 5}}}, kSizes);
    CHECK(t.beside(0, -1) == 0);
    CHECK(t.beside(0, 1) == 1);
    CHECK(t.beside(5, 1) == 5);
    CHECK(t.below(0, -1) == 0);
    CHECK(t.below(0, 1) == 1);
    CHECK(t.below(3, 1) == 5);   // the row below is shorter
    CHECK(t.below(3, -1) == 0);
    CHECK(t.below(5, 1) == 5);
    CHECK(t.find(4) == 4);
}

TEST_CASE("the preview never leaves the tile") {
    for (const auto& p : factoryPresets())
        for (int i = 0; i <= 48; ++i) {
            const double level = previewLevel(p, i / 48.0);
            INFO(p.name);
            CHECK((level >= -1 && level <= 1));
        }
    CHECK(previewLevel(factoryPresets()[0], 0.5) == 0);
}
