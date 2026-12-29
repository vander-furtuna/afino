// asks windows for the file of a preset, and reads what comes in it
#pragma once
#include "windows_preferences.h"
#include <shobjidl.h>
#include <wrl/client.h>

inline constexpr size_t kLongestPresetFile = 1024 * 1024;

// blocks until the person answers, so it needs a thread of its own; empty when they give up
inline std::optional<wstring> askPresetFile(HWND owner, bool saving, const wstring& name) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) return std::nullopt;
    std::optional<wstring> path;
    {
        Microsoft::WRL::ComPtr<IFileDialog> dialog;
        Microsoft::WRL::ComPtr<IShellItem> chosen;
        const COMDLG_FILTERSPEC kinds[] = {{L"Texto de equalizador (*.txt)", L"*.txt"}, {L"Todos os arquivos", L"*.*"}};
        FILEOPENDIALOGOPTIONS options = 0;
        if (SUCCEEDED(CoCreateInstance(saving ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))
            && SUCCEEDED(dialog->GetOptions(&options)) && SUCCEEDED(dialog->SetOptions(options | FOS_FORCEFILESYSTEM))
            && SUCCEEDED(dialog->SetFileTypes(saving ? 1 : 2, kinds)) && SUCCEEDED(dialog->SetDefaultExtension(L"txt"))) {
            dialog->SetTitle(saving ? L"Exportar preset" : L"Importar preset");
            if (saving) dialog->SetFileName((name + L".txt").c_str());
            wchar_t* file = nullptr;
            if (dialog->Show(owner) == S_OK && SUCCEEDED(dialog->GetResult(&chosen)) && SUCCEEDED(chosen->GetDisplayName(SIGDN_FILESYSPATH, &file))) path = file;
            CoTaskMemFree(file);
        }
    }
    CoUninitialize();
    return path;
}

// other programs also write utf-16 and the old code page of windows
inline std::string toUtf8(const std::string& bytes) {
    if (bytes.starts_with("\xEF\xBB\xBF")) return bytes.substr(3);
    if (bytes.starts_with("\xFF\xFE")) {
        wstring w((bytes.size() - 2) / 2, L'\0');
        memcpy(w.data(), bytes.data() + 2, w.size() * 2);
        return utf8(w);
    }
    const int size = static_cast<int>(bytes.size());
    if (!size || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), size, nullptr, 0)) return bytes;
    wstring w(MultiByteToWideChar(CP_ACP, 0, bytes.data(), size, nullptr, 0), L'\0');
    MultiByteToWideChar(CP_ACP, 0, bytes.data(), size, w.data(), static_cast<int>(w.size()));
    return utf8(w);
}

inline std::optional<std::string> readPresetFile(const wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA about{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &about) || about.nFileSizeHigh || about.nFileSizeLow > kLongestPresetFile) return std::nullopt;
    const auto bytes = readText(path);
    return bytes ? std::optional(toUtf8(*bytes)) : std::nullopt;
}

inline wstring stemOf(const wstring& path) {
    const wstring name = path.substr(path.find_last_of(L"\\/") + 1);
    return name.substr(0, name.find_last_of(L'.'));
}
