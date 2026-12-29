// where each preset goes in the narrow panel of the tray, and where the arrow keys lead
#pragma once
#include "preset_groups.h"
#include <algorithm>
#include <vector>

namespace afino {

struct PresetTile { size_t preset; int row, column, x, y; };
struct TileTitle { const char* name; int y; };
struct PresetTiles {
    std::vector<PresetTile> tiles;
    std::vector<TileTitle> titles;
    int height = 0;

    int find(size_t preset) const {
        for (size_t i = 0; i < tiles.size(); ++i) if (tiles[i].preset == preset) return static_cast<int>(i);
        return 0;
    }
    int beside(int i, int step) const { return std::clamp(i + step, 0, static_cast<int>(tiles.size()) - 1); }
    // the same column in the next row, or the last tile of a row that is shorter
    int below(int i, int step) const {
        int best = i;
        for (int j = 0; j < static_cast<int>(tiles.size()); ++j)
            if (tiles[j].row == tiles[i].row + step && tiles[j].column <= tiles[i].column) best = j;
        return best;
    }
};

struct TileSizes { int columns, width, height, gap, title; };

inline PresetTiles layOut(const std::vector<PresetGroup>& groups, const TileSizes& s) {
    PresetTiles all;
    int y = 0, row = 0;
    for (const auto& group : groups) {
        if (group.presets.empty()) continue;
        all.titles.push_back({group.name, y});
        y += s.title;
        int column = 0;
        for (const size_t preset : group.presets) {
            if (column == s.columns) { column = 0; ++row; y += s.height + s.gap; }
            all.tiles.push_back({preset, row, column, column * (s.width + s.gap), y});
            ++column;
        }
        ++row;
        y += s.height + s.gap;
    }
    all.height = (std::max)(0, y - s.gap);
    return all;
}

}  // namespace afino
