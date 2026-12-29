// what the person chose, kept in their own folder and never in the windows registry
#pragma once
#include "../core/library.h"
#include "../core/preferences.h"
#include "system.h"
#include <shlobj.h>
#include <cerrno>
#include <optional>

inline wstring wide(const std::string& s) {
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

using afino::Shortcut;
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
inline constexpr wchar_t kPreferencesFile[] = L"\\preferencias.txt", kLibraryFile[] = L"\\meus-presets.txt";

// nothing when the file is there and cannot be read, so it is never replaced by an empty one
inline std::optional<std::string> readText(const wstring& file) {
    std::string text;
    FILE* f = _wfopen(file.c_str(), L"rb");
    if (!f) return errno == ENOENT ? std::optional(text) : std::nullopt;
    char part[512];
    for (size_t n = 0; (n = fread(part, 1, sizeof part, f)) > 0;) text.append(part, n);
    const bool ok = !ferror(f);
    fclose(f);
    return ok ? std::optional(text) : std::nullopt;
}

// written beside and then swapped, so a power cut never leaves half a file
inline bool writeText(const wstring& file, const std::string& text) {
    const wstring fresh = file + L".novo";
    CreateDirectoryW(file.substr(0, file.find_last_of(L'\\')).c_str(), nullptr);
    FILE* f = _wfopen(fresh.c_str(), L"wb");
    if (!f) return false;
    const bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    return (fclose(f) == 0) && ok && MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

inline afino::Preferences loadPreferences() { return afino::parsePreferences(readText(userFolder() + kPreferencesFile).value_or("")); }
inline bool savePreferences(const afino::Preferences& p) { return writeText(userFolder() + kPreferencesFile, afino::formatPreferences(p)); }

inline constexpr wchar_t kRun[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t kRunAllowed[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
inline constexpr wchar_t kAppName[] = L"Afino";
inline constexpr wchar_t kTrayClass[] = L"AfinoBandeja";
