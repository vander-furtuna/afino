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
    bool startUp = false;  // opens with windows
    Shortcut shortcut = Shortcut::CtrlAltF9;
    bool shortcutWorks = true;  // false when another program already has it
    int outputs = 0;            // how many have the engine
};

struct WindowRequest {
    enum class Kind { Hello, Choose, Switch, Change, Compare, Save, Rename, Remove, StartUp, Keys } kind = Kind::Hello;
    std::string preset;   // for Choose, Save, Rename and Remove
    bool on = false;      // for Switch, Compare and StartUp
    Mix mix;              // for Change
    std::string newName;  // for Rename
    Shortcut shortcut = Shortcut::None;  // for Keys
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
inline std::optional<Shortcut> parseShortcut(const std::string& s) {
    if (s.size() != 1 || s[0] < '0' || s[0] >= '0' + static_cast<int>(Shortcut::Count)) return std::nullopt;
    return static_cast<Shortcut>(s[0] - '0');
}
}  // namespace detail

inline std::string formatStatus(const TrayStatus& s) {
    const auto flag = [](bool b) { return b ? "1\n" : "0\n"; };
    return std::string("on=") + flag(s.on) + "ready=" + flag(s.ready) + "repair=" + flag(s.repair) + "output=" + detail::oneLine(s.output) + "\nmix=" + formatMix(s.mix) + "\ncomparing=" + flag(s.comparing) + "unsaved=" + flag(s.unsaved)
        + "startup=" + flag(s.startUp) + "keys=" + std::to_string(static_cast<int>(s.shortcut)) + "\nkeyswork=" + flag(s.shortcutWorks) + "outputs=" + std::to_string(s.outputs) + "\npreset=" + detail::oneLine(s.preset) + "\n";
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
        else if (name == "startup") s.startUp = value == "1";
        else if (name == "keys") s.shortcut = detail::parseShortcut(value).value_or(s.shortcut);
        else if (name == "keyswork") s.shortcutWorks = value == "1";
        else if (name == "outputs") s.outputs = std::clamp(std::atoi(value.c_str()), 0, 999);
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
        case WindowRequest::Kind::StartUp: return std::string("startup=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Keys: return "keys=" + std::to_string(static_cast<int>(r.shortcut)) + "\n";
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
    if ((name == "switch" || name == "compare" || name == "startup") && (value == "0" || value == "1"))
        return WindowRequest{name == "switch" ? WindowRequest::Kind::Switch : name == "compare" ? WindowRequest::Kind::Compare : WindowRequest::Kind::StartUp, "", value == "1"};
    if (name == "keys")
        if (const auto keys = detail::parseShortcut(value)) return WindowRequest{WindowRequest::Kind::Keys, "", false, {}, "", *keys};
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
    if (s.repair) return "Uma saída de som precisa de reparo.";
    if (!s.ready) return "O Afino não está nesta saída de som.";
    if (s.unsaved) return "Não consegui gravar os seus presets. Confira o espaço livre no disco e tente de novo.";
    return "";
}

// what the button beside that explanation does
enum class NoticeAction { None, OpenTray, Repair, AddOutput };
inline NoticeAction noticeAction(TrayLink link, const TrayStatus& s) {
    if (link == TrayLink::Missing) return NoticeAction::OpenTray;
    if (link == TrayLink::OtherVersion || s.output.empty()) return NoticeAction::None;
    return s.repair ? NoticeAction::Repair : s.ready ? NoticeAction::None : NoticeAction::AddOutput;
}

// ---- the settings page
inline std::string outputsText(int count) {
    return count == 0 ? "O Afino não está em nenhuma saída de som." : count == 1 ? "O Afino funciona em 1 saída de som." : "O Afino funciona em " + std::to_string(count) + " saídas de som.";
}
inline std::string shortcutAdvice(const TrayStatus& s) {
    if (s.shortcut == Shortcut::None) return "Sem atalho, use a chave do menu ou o ícone perto do relógio.";
    if (!s.shortcutWorks) return "Outro programa já usa este atalho. Escolha outro.";
    return "Funciona mesmo com a janela fechada.";
}

}  // namespace afino
