// finds another equalizer in the computer; two of them in the same output add up
#pragma once
#include "registry.h"

namespace afino {

inline constexpr wchar_t kEqualizerApo[] = L"SOFTWARE\\EqualizerAPO";

// a key that cannot be read still means that it is there
inline bool hasEqualizerApo(const Registry& registry) { return registry.probe(kEqualizerApo) != KeyState::Missing; }

}  // namespace afino
