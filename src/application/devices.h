// the outputs that have the engine, as the tray tells them to the window
#pragma once
#include "window_messages.h"
#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

namespace afino {

struct Device {
    enum class Shape { Other, Speakers, Headphones, Display, Count };
    std::string id;       // from windows, in upper case
    std::string name, preset;
    bool on = true;       // its own switch
    bool connected = false, playing = false, repair = false;
    Shape shape = Shape::Other;
};

// what is playing comes first and what is away comes last
inline void sortDevices(std::vector<Device>& all) {
    const auto key = [](const Device& d) { return std::tuple(!d.playing, !d.connected, d.name, d.id); };
    std::sort(all.begin(), all.end(), [&](const Device& a, const Device& b) { return key(a) < key(b); });
}

namespace detail {
inline std::string oneField(std::string s) {
    s = oneLine(std::move(s));
    std::replace(s.begin(), s.end(), '\t', ' ');
    return s;
}
inline std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> all(1);
    for (const char c : line) if (c == '\t') all.emplace_back(); else all.back() += c;
    return all;
}
}  // namespace detail

inline std::string formatDevices(const std::vector<Device>& all) {
    std::string text;
    for (const auto& d : all) {
        const auto flag = [](bool b) { return b ? '1' : '0'; };
        text += "device=" + detail::oneField(d.id) + '\t' + detail::oneField(d.name) + '\t' + detail::oneField(d.preset) + '\t'
            + flag(d.on) + flag(d.connected) + flag(d.playing) + flag(d.repair) + static_cast<char>('0' + static_cast<int>(d.shape)) + '\n';
    }
    return text;
}

// a line that makes no sense is left out and the rest still counts
inline std::vector<Device> parseDevices(std::string text) {
    std::vector<Device> all;
    for (std::string name, value; detail::nextLine(text, name, value);) {
        const auto parts = detail::fields(value);
        if (name != "device" || parts.size() != 4 || parts[0].empty() || parts[3].size() != 5) continue;
        const std::string& f = parts[3];
        const int shape = f[4] - '0';
        all.push_back({parts[0], parts[1], parts[2], f[0] == '1', f[1] == '1', f[2] == '1', f[3] == '1',
            shape >= 0 && shape < static_cast<int>(Device::Shape::Count) ? static_cast<Device::Shape>(shape) : Device::Shape::Other});
    }
    return all;
}

inline std::string deviceState(const Device& d, bool everywhere) {
    if (d.repair) return "Precisa de reparo";
    if (!d.connected) return "Desconectado, ajuste guardado";
    const bool heard = d.on && everywhere;
    if (d.playing) return heard ? "Em uso agora" : "Em uso agora, com o som original";
    return heard ? "Conectado" : "Som original";
}

}  // namespace afino
