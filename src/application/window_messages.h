// what the window and the tray say to each other: the window asks, the tray decides and answers how things are
#pragma once
#include "../core/preferences.h"
#include "meters.h"
#include <optional>
#include <string>

namespace afino {

struct TrayStatus {
    bool on = false;      // in the output that is playing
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
    bool everywhere = true;     // the main switch; when only the output is off, this one stays on
    std::optional<Draft> draft; // the filters, when they are no longer the ones of the preset
    std::optional<float> preGain;  // the volume chosen by hand; none while it is automatic
};

struct WindowRequest {
    enum class Kind { Hello, Choose, Switch, Change, Compare, Save, Rename, Remove, StartUp, Keys, ChooseAt, SwitchAt, Edit, Duplicate, Import, Levels } kind = Kind::Hello;
    std::string preset;   // for Choose, ChooseAt, Save, Rename, Remove, Edit, Duplicate and Import
    bool on = false;      // for Switch, SwitchAt, Compare and StartUp
    Mix mix;              // for Change and Edit
    std::string newName;  // for Rename and Duplicate
    Shortcut shortcut = Shortcut::None;  // for Keys
    std::string output;   // for ChooseAt and SwitchAt
    std::optional<Draft> draft;  // for Edit and Import; in Edit, none goes back to the filters of the preset
    std::optional<float> preGain;  // for Edit; none is the automatic volume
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
        + "startup=" + flag(s.startUp) + "keys=" + std::to_string(static_cast<int>(s.shortcut)) + "\nkeyswork=" + flag(s.shortcutWorks) + "everywhere=" + flag(s.everywhere) + (s.draft ? "draft=" + formatDraft(*s.draft) + "\n" : "") + (s.preGain ? "pregain=" + formatPreGain(*s.preGain) + "\n" : "") + "preset=" + detail::oneLine(s.preset) + "\n";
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
        else if (name == "everywhere") s.everywhere = value == "1";
        else if (name == "draft") s.draft = parseDraft(value);
        else if (name == "pregain") s.preGain = parsePreGain(value);
        else if (name == "preset") { s.preset = value; complete = true; }
    }
    return complete ? std::optional(s) : std::nullopt;
}

inline constexpr char kNoDraft[] = "none", kAutomatic[] = "auto";  // an empty text is a list without filters

inline std::string formatRequest(const WindowRequest& r) {
    switch (r.kind) {
        case WindowRequest::Kind::Choose: return "choose=" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::Switch: return std::string("switch=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Compare: return std::string("compare=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Change: return "mix=" + formatMix(r.mix) + "\n";
        case WindowRequest::Kind::Save: return "save=" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::Rename: return "rename=" + detail::oneLine(r.preset) + "\t" + detail::oneLine(r.newName) + "\n";
        case WindowRequest::Kind::Duplicate: return "duplicate=" + detail::oneLine(r.preset) + "\t" + detail::oneLine(r.newName) + "\n";
        case WindowRequest::Kind::Import: return "import=" + detail::oneLine(r.preset) + "\t" + formatDraft(r.draft.value_or(Draft{})) + "\n";
        case WindowRequest::Kind::Remove: return "remove=" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::StartUp: return std::string("startup=") + (r.on ? "1\n" : "0\n");
        case WindowRequest::Kind::Keys: return "keys=" + std::to_string(static_cast<int>(r.shortcut)) + "\n";
        case WindowRequest::Kind::ChooseAt: return "chooseat=" + detail::oneLine(r.output) + "\t" + detail::oneLine(r.preset) + "\n";
        case WindowRequest::Kind::SwitchAt: return "switchat=" + detail::oneLine(r.output) + (r.on ? "\t1\n" : "\t0\n");
        case WindowRequest::Kind::Edit: return "edit=" + detail::oneLine(r.preset) + "\t" + formatMix(r.mix) + "\t" + (r.draft ? formatDraft(*r.draft) : kNoDraft) + "\t" + (r.preGain ? formatPreGain(*r.preGain) : kAutomatic) + "\n";
        case WindowRequest::Kind::Levels: return "levels=1\n";
        default: return "hello=1\n";
    }
}

inline std::optional<WindowRequest> parseRequest(std::string text) {
    std::string name, value;
    if (!detail::nextLine(text, name, value)) return std::nullopt;
    if (name == "hello") return WindowRequest{};
    if (name == "levels") return WindowRequest{WindowRequest::Kind::Levels};
    if (name == "choose" && !value.empty()) return WindowRequest{WindowRequest::Kind::Choose, value};
    if (name == "save" && !value.empty()) return WindowRequest{WindowRequest::Kind::Save, value};
    if (name == "remove" && !value.empty()) return WindowRequest{WindowRequest::Kind::Remove, value};
    if (name == "import") {
        const size_t tab = value.find('\t');
        if (tab == std::string::npos || tab == 0 || tab + 1 == value.size()) return std::nullopt;
        WindowRequest r{WindowRequest::Kind::Import, value.substr(0, tab)};
        r.draft = parseDraft(value.substr(tab + 1));
        return r.draft ? std::optional(r) : std::nullopt;
    }
    if (name == "rename" || name == "duplicate") {
        const size_t tab = value.find('\t');  // names never have one
        if (tab == std::string::npos || tab == 0 || tab + 1 == value.size()) return std::nullopt;
        return WindowRequest{name == "rename" ? WindowRequest::Kind::Rename : WindowRequest::Kind::Duplicate, value.substr(0, tab), false, {}, value.substr(tab + 1)};
    }
    if ((name == "switch" || name == "compare" || name == "startup") && (value == "0" || value == "1"))
        return WindowRequest{name == "switch" ? WindowRequest::Kind::Switch : name == "compare" ? WindowRequest::Kind::Compare : WindowRequest::Kind::StartUp, "", value == "1"};
    if (name == "keys")
        if (const auto keys = detail::parseShortcut(value)) return WindowRequest{WindowRequest::Kind::Keys, "", false, {}, "", *keys};
    if (name == "chooseat" || name == "switchat") {
        const size_t tab = value.find('\t');
        if (tab == std::string::npos || tab == 0 || tab + 1 == value.size()) return std::nullopt;
        const std::string rest = value.substr(tab + 1);
        if (name == "chooseat") return WindowRequest{WindowRequest::Kind::ChooseAt, rest, false, {}, "", Shortcut::None, value.substr(0, tab)};
        if (rest != "0" && rest != "1") return std::nullopt;
        return WindowRequest{WindowRequest::Kind::SwitchAt, "", rest == "1", {}, "", Shortcut::None, value.substr(0, tab)};
    }
    if (name == "edit") {
        const size_t first = value.find('\t'), second = first == std::string::npos ? first : value.find('\t', first + 1), third = second == std::string::npos ? second : value.find('\t', second + 1);
        if (third == std::string::npos || first == 0) return std::nullopt;
        WindowRequest r{WindowRequest::Kind::Edit, value.substr(0, first)};
        const auto mix = parseMix(value.substr(first + 1, second - first - 1));
        const std::string rest = value.substr(second + 1, third - second - 1), gain = value.substr(third + 1);
        if (gain != kAutomatic) r.preGain = parsePreGain(gain);
        if (rest != kNoDraft) r.draft = parseDraft(rest);
        if (!mix || (rest != kNoDraft && !r.draft) || (gain != kAutomatic && !r.preGain)) return std::nullopt;
        r.mix = *mix;
        return r;
    }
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
inline std::string shortcutAdvice(const TrayStatus& s) {
    if (s.shortcut == Shortcut::None) return "Sem atalho, use a chave do menu ou o ícone perto do relógio.";
    if (!s.shortcutWorks) return "Outro programa já usa este atalho. Escolha outro.";
    return "Funciona mesmo com a janela fechada.";
}

}  // namespace afino
