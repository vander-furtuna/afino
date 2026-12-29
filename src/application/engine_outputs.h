// use cases: puts the engine in an output, takes it out and leaves everything as it was
#pragma once
#include "registry.h"
#include <utility>

namespace afino {

inline constexpr wchar_t kEngineClsid[] = L"{5DE68C57-4CDD-49FB-BAF7-BE72DCC82C9B}";
inline constexpr wchar_t kRender[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render";
inline constexpr wchar_t kEffects[] = L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects";
inline constexpr wchar_t kFx[] = L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},";
inline constexpr wchar_t kModes[] = L"{d3993a3f-99c2-4402-b5ec-a92a0367664b},";
inline constexpr wchar_t kDefaultMode[] = L"{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}";
// places where windows takes effects: end of the output, mix of the programs, each program
inline constexpr int kStages[] = {7, 6, 5};

inline std::wstring fxPath(const std::wstring& guid) { return std::wstring(kRender) + L"\\" + guid + L"\\FxProperties"; }
inline std::wstring fx(int n) { return kFx + std::to_wstring(n); }

enum class Slot { Single, List, OldEffects, Busy, Ours };

class EngineOutputs {
public:
    // stateKey is where the way back is written down
    EngineOutputs(Registry& registry, std::wstring stateKey) : registry_(registry), state_(std::move(stateKey)) {}

    // decides where the effect fits without pushing out the maker's effects
    Slot findSlot(const std::wstring& guid, int stage) const {
        const std::wstring key = fxPath(guid);
        if (registry_.probe(key) != KeyState::Found) return Slot::Single;
        if (hasEngine(key)) return Slot::Ours;
        if ((has(key, fx(13)) || has(key, fx(14)) || has(key, fx(15))) && !deadLists(key)) return Slot::List;
        if (!has(key, fx(5)) && !has(key, fx(6)) && !has(key, fx(7)) && (has(key, fx(1)) || has(key, fx(2)))) return Slot::OldEffects;
        return has(key, fx(stage)) ? Slot::Busy : Slot::Single;
    }
    Slot bestSlot(const std::wstring& guid) const {
        Slot s = Slot::Busy;
        for (const int n : kStages) if (s == Slot::Busy) s = findSlot(guid, n);
        return s;
    }

    bool attach(const std::wstring& guid, Slot slot, int stage) {
        const std::wstring key = fxPath(guid), one = fx(stage), list = fx(stage + 8), modes = kModes + std::to_wstring(stage);
        bool created = false;
        if (!registry_.open(state_) || !registry_.open(key, &created)) return false;
        const bool addModes = !has(key, modes), hadList = has(key, list);
        // a list hides the single value, so the maker's effect there joins the list
        auto many = texts(key, hadList ? list : one);
        if (slot == Slot::List) {
            if (hadList) {
                const auto original = registry_.value(key, list);
                if (!original || !registry_.set(state_, L"Original " + guid, *original)) return false;
            }
            if (!registry_.set(state_, L"Lista " + guid, listValue(many))) return false;
        }
        const uint32_t flags = (addModes ? kAddedModes : 0u) | (created ? kCreatedKey : 0u) | (hadList ? kHadList : 0u) | (slot == Slot::List ? kJoinedList : 0u) | static_cast<uint32_t>(stage) << kStageShift;
        // the way back is on record before anything of the output changes
        if (!registry_.set(state_, guid, numberValue(flags))) return false;
        if (slot == Slot::List) many.push_back(kEngineClsid);
        // the engine goes before the modes: seeing it there is how removing knows that the modes are ours
        if (!registry_.set(key, slot == Slot::Single ? one : list, slot == Slot::Single ? textValue(kEngineClsid) : listValue(many))) return false;
        return !addModes || registry_.set(key, modes, listValue({kDefaultMode}));
    }

    // takes the effect out of every output, connected or not, or out of just one
    bool detachAll(const std::wstring& only = L"") {
        if (registry_.probe(kRender) != KeyState::Found) return false;
        bool ok = true;
        for (const auto& guid : registry_.children(kRender))
            if (only.empty() || sameName(guid, only)) ok = detach(guid) && ok;
        return ok;
    }

    void forget(const std::wstring& guid) {
        for (const std::wstring& name : {guid, L"Lista " + guid, L"Original " + guid}) registry_.erase(state_, name);
    }

    // output and stage, as they were written down when installing
    std::vector<std::pair<std::wstring, int>> installed() const {
        std::vector<std::pair<std::wstring, int>> list;
        for (const auto& name : registry_.names(state_))
            if (!name.empty() && name[0] == L'{')
                if (const auto flags = numberOf(registry_.value(state_, name))) list.emplace_back(name, static_cast<int>(*flags >> kStageShift));
        return list;
    }

    // a driver update can rewrite the output and take the engine out of it
    bool lostEngine(const std::wstring& guid, int stage) const {
        const std::wstring key = fxPath(guid);
        const KeyState state = registry_.probe(key);
        if (state == KeyState::Missing) return true;
        if (state == KeyState::Denied) return false;
        const bool listed = has(key, fx(stage + 8)) && !deadLists(key);
        return !containsName(texts(key, fx(listed ? stage + 8 : stage)), kEngineClsid);
    }

private:
    // what was done to an output; these numbers are already on people's computers
    static constexpr uint32_t kAddedModes = 1, kCreatedKey = 2, kHadList = 4, kJoinedList = 8;
    static constexpr int kStageShift = 8;

    bool has(const std::wstring& key, const std::wstring& name) const { return registry_.value(key, name).has_value(); }
    std::vector<std::wstring> texts(const std::wstring& key, const std::wstring& name) const { return textsOf(registry_.value(key, name)); }
    // windows finds an effect in its own list or through a device that the output points to
    bool known(const std::wstring& key, const std::wstring& effect) const {
        return registry_.probe(std::wstring(kEffects) + L"\\" + effect) != KeyState::Missing || has(key, effect + L",100");
    }
    // some drivers list effects that were never installed; windows then drops the whole list, with the engine in it,
    // and falls back to the single values
    bool deadLists(const std::wstring& key) const {
        bool any = false;
        for (const int n : kStages)
            for (const auto& effect : texts(key, fx(n + 8))) {
                if (sameName(effect, kEngineClsid)) continue;
                if (known(key, effect)) return false;
                any = true;
            }
        return any;
    }
    bool holdsEngine(const std::wstring& key, int n) const { return containsName(texts(key, fx(n)), kEngineClsid); }
    bool hasEngine(const std::wstring& key) const {
        for (const int n : kStages) if (holdsEngine(key, n) || holdsEngine(key, n + 8)) return true;
        return false;
    }

    bool detach(const std::wstring& guid) {
        const std::wstring key = fxPath(guid);
        if (registry_.probe(key) != KeyState::Found) return true;
        const auto record = numberOf(registry_.value(state_, guid));
        const bool known = record.has_value();
        const uint32_t flags = record.value_or(0);
        if (!known && !hasEngine(key)) return true;
        if (!registry_.open(key)) return false;
        bool ok = true;
        const int stage = static_cast<int>(flags >> kStageShift);
        const bool still = holdsEngine(key, stage) || holdsEngine(key, stage + 8);
        for (const int n : kStages) {
            if (holdsEngine(key, n)) ok = registry_.erase(key, fx(n)) && ok;
            if (holdsEngine(key, n + 8)) ok = leaveList(guid, key, fx(n + 8), known, flags) && ok;
        }
        const std::wstring modes = kModes + std::to_wstring(stage);
        // a driver that rewrote the output after us may need the modes for its own effect
        bool theirs = false;
        for (const int n : kStages) theirs = theirs || (!still && (has(key, fx(n)) || has(key, fx(n + 8))));
        if ((flags & kAddedModes) && !theirs && texts(key, modes) == std::vector<std::wstring>{kDefaultMode}) ok = registry_.erase(key, modes) && ok;
        if (flags & kCreatedKey) ok = registry_.removeIfEmpty(key) && ok;
        return ok;
    }

    bool leaveList(const std::wstring& guid, const std::wstring& key, const std::wstring& list, bool known, uint32_t flags) {
        std::vector<std::wstring> rest;
        for (const auto& s : texts(key, list)) if (!sameName(s, kEngineClsid)) rest.push_back(s);
        // put back the exact original when nobody changed the list meanwhile
        const bool untouched = known && (flags & kJoinedList) && rest == texts(state_, L"Lista " + guid);
        if (untouched && (flags & kHadList))
            if (const auto original = registry_.value(state_, L"Original " + guid)) return registry_.set(key, list, *original);
        if (rest.empty() || (untouched && !(flags & kHadList))) return registry_.erase(key, list);
        return registry_.set(key, list, listValue(rest));
    }

    Registry& registry_;
    std::wstring state_;
};

}  // namespace afino
