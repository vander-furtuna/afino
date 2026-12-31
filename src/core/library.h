// the presets the person made, and the text they are kept in
#pragma once
#include "presets.h"
#include <algorithm>
#include <string>
#include <vector>

namespace afino {

inline constexpr size_t kMostOwnPresets = 50, kLongestName = 40;

// one line of text, without spaces around it
inline std::string cleanName(const std::string& text) {
    std::string name;
    for (const char c : text) name += static_cast<unsigned char>(c) < ' ' || c == 0x7f ? ' ' : c;
    const size_t first = name.find_first_not_of(' ');
    return first == std::string::npos ? "" : name.substr(first, name.find_last_not_of(' ') - first + 1);
}

// "Rock" and "rock" would be hard to tell apart on the screen
inline bool sameName(const std::string& a, const std::string& b) {
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&](char x, char y) { return low(x) == low(y); });
}

inline bool usesGain(Kind kind) { return kind == Kind::Bell || kind == Kind::LowShelf || kind == Kind::HighShelf; }

inline Band withinLimits(const Band& b) {
    Settings s;
    s.count = 1;
    s.bands[0] = b;
    sanitize(s);
    return s.bands[0];
}

// a filter in the text that equalizer apo reads and parseText understands
inline std::string formatBand(const Band& b) {
    const auto number = [](float v) {
        char text[32];
        std::snprintf(text, sizeof text, "%.6g", v);
        if (std::strtof(text, nullptr) != v) std::snprintf(text, sizeof text, "%.9g", v);
        return std::string(text);
    };
    const char* type[] = {"PK", "LSC", "HSC", "HP", "LP", "NO"};
    static_assert(std::size(type) == static_cast<size_t>(Kind::Count));
    const bool gain = usesGain(b.kind);
    // the q goes after HPQ and LPQ, the names that take one
    const std::string name = std::string(type[static_cast<int>(b.kind)]) + (b.kind == Kind::HighPass || b.kind == Kind::LowPass ? "Q" : "");
    return "ON " + name + " Fc " + number(b.hz) + " Hz" + (gain ? " Gain " + number(b.gainDb) + " dB" : "") + " Q " + number(b.q);
}

// what is playing as filters of its own, with strength and tone inside, so the new preset sounds the same
inline std::vector<Band> frozen(const std::vector<Band>& bands, const Mix& mix) {
    const Settings s = build(bands, mix);
    std::vector<Band> out;
    for (uint32_t i = 0; i < s.count; ++i) {
        Band b = s.bands[i];
        if (fit(b, 96000)) out.push_back(s.bands[i]);
    }
    return out;
}

enum class NameProblem { None, Empty, TooLong, Factory, Taken, NoRoom };

struct Library {
    std::vector<Preset> own;

    const Preset* find(const std::string& name) const {
        for (const auto& p : own) if (sameName(p.name, name)) return &p;
        return nullptr;
    }
    // renaming gives the name it has now, which it may keep with other capitals
    NameProblem problem(const std::string& wanted, const std::string& now = "") const {
        const std::string name = cleanName(wanted);
        if (name.empty()) return NameProblem::Empty;
        if (static_cast<size_t>(std::count_if(name.begin(), name.end(), [](char c) { return (c & 0xC0) != 0x80; })) > kLongestName) return NameProblem::TooLong;
        for (const auto& p : factoryPresets()) if (sameName(p.name, name)) return NameProblem::Factory;
        if (find(name) && !sameName(name, now)) return NameProblem::Taken;
        if (now.empty() && own.size() >= kMostOwnPresets) return NameProblem::NoRoom;
        return NameProblem::None;
    }
    // a name that is already there gets the new sound
    bool save(const std::string& wanted, const std::vector<Band>& bands) {
        const std::string name = cleanName(wanted);
        const NameProblem p = problem(name);
        if (bands.empty() || bands.size() > kUserBands || (p != NameProblem::None && p != NameProblem::Taken)) return false;
        for (auto& one : own) if (sameName(one.name, name)) { one = make(name, bands); return true; }
        own.push_back(make(name, bands));
        return true;
    }
    // a copy never takes the place of another preset
    bool duplicate(const std::string& from, const std::string& wanted) {
        if (problem(wanted) != NameProblem::None) return false;
        for (const auto& p : all()) if (sameName(p.name, from)) return save(wanted, p.bands);
        return false;
    }
    // the first free name for a copy, short enough to be accepted
    std::string copyName(const std::string& original) const {
        // the copy of a copy gets the next number
        const size_t mark = original.rfind(" (cópia");
        const std::string from = mark != 0 && mark != std::string::npos && original.back() == ')' ? original.substr(0, mark) : original;
        for (int n = 1;; ++n) {
            const std::string end = n == 1 ? " (cópia)" : " (cópia " + std::to_string(n) + ")";
            std::string start = from;
            while (problem(start + end) == NameProblem::TooLong) {
                while ((start.back() & 0xC0) == 0x80) start.pop_back();  // the rest of an accented letter
                start.pop_back();
            }
            if (problem(start + end) != NameProblem::Taken) return start + end;
        }
    }
    // what a file suggests, or the closest name that is free
    std::string freeName(const std::string& wanted) const {
        std::string name = cleanName(wanted);
        if (name.empty()) name = "Preset importado";
        while (problem(name) == NameProblem::TooLong) {
            while ((name.back() & 0xC0) == 0x80) name.pop_back();
            name.pop_back();
        }
        name = cleanName(name);
        const NameProblem p = problem(name);
        return p == NameProblem::Taken || p == NameProblem::Factory ? copyName(name) : name;
    }
    // from a file; it never takes the place of another preset either
    bool add(const std::string& wanted, const std::vector<Band>& bands) { return problem(wanted) == NameProblem::None && save(wanted, bands); }
    bool rename(const std::string& now, const std::string& wanted) {
        if (!find(now) || problem(wanted, now) != NameProblem::None) return false;
        for (auto& one : own) if (sameName(one.name, now)) one.name = cleanName(wanted);
        return true;
    }
    bool remove(const std::string& name) {
        return std::erase_if(own, [&](const Preset& p) { return sameName(p.name, name); }) != 0;
    }
    // the factory ones come first, so their positions never change
    std::vector<Preset> all() const {
        std::vector<Preset> list = factoryPresets();
        list.insert(list.end(), own.begin(), own.end());
        return list;
    }

    static Preset make(const std::string& name, const std::vector<Band>& bands) { return {name, "preset seu", bands, PresetKind::Own}; }
};

inline std::string formatLibrary(const Library& l) {
    std::string text;
    for (const auto& p : l.own) {
        text += "[" + p.name + "]\n";
        int n = 0;
        for (const auto& b : p.bands) text += "Filter " + std::to_string(++n) + ": " + formatBand(b) + "\n";
    }
    return text;
}

// a preset that makes no sense is left out and the others still count
inline Library parseLibrary(const std::string& text) {
    Library l;
    std::string name, body;
    const auto finish = [&] {
        auto bands = parseText(body).bands;
        for (Band& b : bands) b = withinLimits(b);
        if (l.problem(name) == NameProblem::None) l.save(name, bands);
        body.clear();
    };
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() > 1 && line.front() == '[' && line.back() == ']') {
            finish();
            name = line.substr(1, line.size() - 2);
        } else body += line + "\n";
    }
    finish();
    return l;
}

}  // namespace afino
