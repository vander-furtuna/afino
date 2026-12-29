// the filters of a preset while the person is changing them, before they become a preset of their own
#pragma once
#include "library.h"
#include <optional>
#include <string>
#include <vector>

namespace afino {

struct DraftBand {
    Band band;
    bool on = true;  // an unmarked filter stays in the list and out of the sound
};
using Draft = std::vector<DraftBand>;

inline std::vector<Band> playing(const Draft& draft) {
    std::vector<Band> bands;
    for (const auto& b : draft) if (b.on) bands.push_back(b.band);
    return bands;
}

// all in one line, because it goes in the messages and in the file of settings
inline std::string formatDraft(const Draft& draft) {
    std::string text;
    for (const auto& b : draft) text += (text.empty() ? "" : "|") + std::string(b.on ? "" : "-") + formatBand(b.band);
    return text;
}

// one filter that makes no sense refuses it all, because a sound with a part missing would be a surprise
inline std::optional<Draft> parseDraft(const std::string& text) {
    Draft draft;
    for (size_t at = 0; at < text.size();) {
        const size_t end = (std::min)(text.find('|', at), text.size());
        const bool on = text[at] != '-';
        const auto bands = parseText("Filter 1: " + text.substr(at + !on, end - at - !on)).bands;
        if (bands.size() != 1 || draft.size() == kUserBands) return std::nullopt;
        draft.push_back({withinLimits(bands[0]), on});
        at = end + 1;
    }
    return draft;
}

inline bool sameDraft(const std::optional<Draft>& a, const std::optional<Draft>& b) {
    return a.has_value() == b.has_value() && (!a || formatDraft(*a) == formatDraft(*b));
}

}  // namespace afino
