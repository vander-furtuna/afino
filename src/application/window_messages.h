// what the window and the tray say to each other: the window asks, the tray decides and answers how things are
#pragma once
#include "../core/preferences.h"
#include <optional>
#include <string>

namespace afino {

struct TrayStatus {
    bool on = false;
    bool ready = false;   // the engine is in the output that is playing
    bool repair = false;
    std::string output;   // its name, or empty when there is none
    std::string preset;
    Mix mix;
    bool comparing = false;
    bool unsaved = false;  // the last change to the presets did not reach the disk
};

struct WindowRequest {
    enum class Kind { Hello, Choose, Switch, Change, Compare, Save, Rename, Remove } kind = Kind::Hello;
    std::string preset;   // for Choose, Save, Rename and Remove
    bool on = false;      // for Switch and Compare
    Mix mix;              // for Change
    std::string newName;  // for Rename
};

namespace detail {
// one "name=value" at a time; the text is changed as it is read
inline bool nextLine(std::string& text, std::string& name, std::string& value) {
    while (!text.empty()) {
        const size_t end = text.find('\n');
        const std::string line = text.substr(0, end);
        text = end == std::string::npos ? "" : text.substr(end + 1);
        const size_t split = line.find('=');
        if (split == std::string::npos) continue;
        name = line.substr(0, split);
        value = line.substr(split + 1);
        return true;
    }
    return false;
}
inline std::string oneLine(std::string s) {
    for (char& c : s) if (c == '\n' || c == '\r') c = ' ';
    return s;
}
}  // namespace detail

inline std::string formatStatus(const TrayStatus& s) {
    const auto flag = [](bool b) { return b ? "1\n" : "0\n"; };
    return std::string("on=") + flag(s.on) + "ready=" + flag(s.ready) + "repair=" + flag(s.repair) + "output=" + detail::oneLine(s.output) + "\nmix=" + formatMix(s.mix) + "\ncomparing=" + flag(s.comparing) + "unsaved=" + flag(s.unsaved) + "preset=" + detail::oneLine(s.preset) + "\n";
}

inline std::optional<TrayStatus> parseStatus(std::string text) {
    TrayStatus s;
    bool complete = false;
    for (std::string name, value; detail::nextLine(text, name, value);) {
        if (name == "on") s.on = value == "1";
        else if (name == "ready") s.ready = value == "1";
        else if (name == "repair") s.repair = value == "1";
        else if (name == "output") s.output = value;
        else if (name == "mix") s.mix = parseMix(value).value_or(Mix{});
        else if (name == "comparing") s.comparing = value == "1";
        else if (name == "unsaved") s.unsaved = value == "1";
        else if (name == "preset") { s.preset = value; complete = true; }
    }
    return complete ? std::optional(s) : std::nullopt;
}

inline std::string formatRequest(const WindowRequest& r) {
    switch (r.kind) {
        case WindowRequest::Kind::Choose: return "choose=" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::Switch: return std::string("switch=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Compare: return std::string("compare=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Change: return "mix=" + formatMix(r.mix) + "\n";
        case WindowRequest::Kind::Save: return "save=" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::Rename: return "rename=" + detail::oneLine(r.preset) + "\t" + detail::oneLine(r.newName) + "\n";
        case WindowRequest::Kind::Remove: return "remove=" + detail::oneLine(r.preset) + "\n";
        default: return "hello=1\n";
    }
}

inline std::optional<WindowRequest> parseRequest(std::string text) {
    std::string name, value;
    if (!detail::nextLine(text, name, value)) return std::nullopt;
    if (name == "hello") return WindowRequest{};
    if (name == "choose" && !value.empty()) return WindowRequest{WindowRequest::Kind::Choose, value};
    if (name == "save" && !value.empty()) return WindowRequest{WindowRequest::Kind::Save, value};
    if (name == "remove" && !value.empty()) return WindowRequest{WindowRequest::Kind::Remove, value};
    if (name == "rename") {
        const size_t tab = value.find('\t');  // names never have one
        if (tab == std::string::npos || tab == 0 || tab + 1 == value.size()) return std::nullopt;
        return WindowRequest{WindowRequest::Kind::Rename, value.substr(0, tab), false, {}, value.substr(tab + 1)};
    }
    if ((name == "switch" || name == "compare") && (value == "0" || value == "1"))
        return WindowRequest{name == "switch" ? WindowRequest::Kind::Switch : WindowRequest::Kind::Compare, "", value == "1"};
    if (name == "mix")
        if (const auto mix = parseMix(value)) return WindowRequest{WindowRequest::Kind::Change, "", false, *mix};
    return std::nullopt;
}

enum class TrayLink { Missing, OtherVersion, Connected };

// what the window explains to the person; empty when there is nothing wrong
inline std::string windowNotice(TrayLink link, const TrayStatus& s) {
    if (link == TrayLink::Missing) return "O Afino está fechado, e o som está sem ajuste.";
    if (link == TrayLink::OtherVersion) return "O Afino perto do relógio é de outra versão. Saia por ele e abra o Afino de novo.";
    if (s.output.empty()) return "Nenhuma saída de som foi encontrada.";
    if (s.repair) return "Uma saída de som precisa de reparo. Clique no ícone do Afino perto do relógio.";
    if (!s.ready) return "O Afino não está nesta saída de som. Para adicioná-la, clique no ícone do Afino perto do relógio.";
    if (s.unsaved) return "Não consegui gravar os seus presets. Confira o espaço livre no disco e tente de novo.";
    return "";
}

}  // namespace afino
