// what the person chose, and the text it is kept in
#pragma once
#include <map>
#include <string>

namespace afino {

// the numbers are saved in the file of each person, so the order stays
enum class Shortcut { CtrlAltE, CtrlAltF9, None, Count };

struct Preferences {
    bool on = true;
    Shortcut shortcut = Shortcut::CtrlAltF9;  // windows reads AltGr as Ctrl + Alt, and AltGr + E types a sign on brazilian keyboards
    std::map<std::string, std::string> presets;  // output, in upper case -> preset
};

// a line that makes no sense is left out and the rest still counts
inline Preferences parsePreferences(const std::string& text) {
    Preferences p;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t split = line.find('=');
        if (split == std::string::npos || split == 0) continue;
        std::string name = line.substr(0, split);
        const std::string value = line.substr(split + 1);
        if (name == "ligado") p.on = value != "0";
        else if (name == "atalho") {
            if (value.size() == 1 && value[0] >= '0' && value[0] < '0' + static_cast<int>(Shortcut::Count)) p.shortcut = static_cast<Shortcut>(value[0] - '0');
        } else if (name[0] == '{') {
            for (char& c : name) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
            p.presets[name] = value;
        }
    }
    return p;
}

inline std::string formatPreferences(const Preferences& p) {
    std::string text = std::string("ligado=") + (p.on ? "1" : "0") + "\natalho=" + std::to_string(static_cast<int>(p.shortcut)) + "\n";
    for (const auto& [output, preset] : p.presets) text += output + "=" + preset + "\n";
    return text;
}

}  // namespace afino
