// what the person chose, kept in their own folder and never in the windows registry
#pragma once
#include "../../motor/src/sistema.h"
#include <shlobj.h>
#include <map>

inline wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

enum class Shortcut { CtrlAltE, CtrlAltF9, None, Count };
struct ShortcutInfo { const wchar_t* text; UINT modifiers, key; };
inline const ShortcutInfo& shortcutInfo(Shortcut s) {
    static const ShortcutInfo all[] = {{L"Ctrl + Alt + E", MOD_CONTROL | MOD_ALT, 'E'}, {L"Ctrl + Alt + F9", MOD_CONTROL | MOD_ALT, VK_F9}, {L"Nenhum", 0, 0}};
    return all[static_cast<int>(s)];
}

inline wstring userFolder(HANDLE token = nullptr) {
    PWSTR p = nullptr;
    wstring folder;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, token, &p)) && p) folder = wstring(p) + L"\\Afino";
    CoTaskMemFree(p);
    return folder;
}
inline constexpr wchar_t kPreferencesFile[] = L"\\preferencias.txt";

struct Preferences {
    bool on = true;
    Shortcut shortcut = Shortcut::CtrlAltE;
    std::map<wstring, std::string> presets;  // output -> preset

    void load() {
        FILE* f = _wfopen((userFolder() + kPreferencesFile).c_str(), L"rb");
        if (!f) return;
        char line[512];
        while (fgets(line, sizeof line, f)) {
            std::string s = line;
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            const size_t at = s.find('=');
            if (at == std::string::npos) continue;
            const std::string name = s.substr(0, at), value = s.substr(at + 1);
            if (name == "ligado") on = value != "0";
            else if (name == "atalho") { const int n = atoi(value.c_str()); if (n >= 0 && n < static_cast<int>(Shortcut::Count)) shortcut = static_cast<Shortcut>(n); }
            else if (name[0] == '{') presets[upper(wide(name))] = value;
        }
        fclose(f);
    }

    // written beside and then swapped, so a power cut never leaves half a file
    bool save() const {
        const wstring folder = userFolder(), file = folder + kPreferencesFile, fresh = file + L".novo";
        CreateDirectoryW(folder.c_str(), nullptr);
        FILE* f = _wfopen(fresh.c_str(), L"wb");
        if (!f) return false;
        fprintf(f, "ligado=%d\natalho=%d\n", on, static_cast<int>(shortcut));
        for (const auto& [output, preset] : presets) fprintf(f, "%s=%s\n", utf8(output).c_str(), preset.c_str());
        const bool ok = !ferror(f);
        return (fclose(f) == 0) && ok && MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    }
};

inline constexpr wchar_t kRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t kRunAllowed[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
inline constexpr wchar_t kAppName[] = L"Afino";
inline constexpr wchar_t kTrayClass[] = L"AfinoBandeja";
