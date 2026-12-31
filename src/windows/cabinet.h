// opens the compressed file that the installer carries
#pragma once
#include "system.h"
#include <setupapi.h>

struct Unpacking {
    std::filesystem::path folder;
    bool ok = true;
};

// true when every file of the cabinet is in the folder
inline bool unpackCabinet(const wstring& cabinet, const wstring& folder) {
    Unpacking job{folder};
    // asked for by its place, so a file with the same name beside the installer is never loaded
    const HMODULE reader = LoadLibraryExW(L"cabinet.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    const auto each = [](PVOID context, UINT what, UINT_PTR first, UINT_PTR) -> UINT {
        auto& unpacking = *static_cast<Unpacking*>(context);
        if (what == SPFILENOTIFY_FILEINCABINET) {
            auto* file = reinterpret_cast<FILE_IN_CABINET_INFO_W*>(first);
            const std::filesystem::path name = file->NameInCabinet;
            std::error_code e;
            bool inside = name.is_relative() && !name.has_root_path();
            for (const auto& part : name) inside = inside && part != L"..";
            const std::filesystem::path target = unpacking.folder / name;
            if (inside) std::filesystem::create_directories(target.parent_path(), e);
            if (!inside || e || target.native().size() >= ARRAYSIZE(file->FullTargetName)) { unpacking.ok = false; return FILEOP_ABORT; }
            wcscpy_s(file->FullTargetName, target.c_str());
            return FILEOP_DOIT;
        }
        if (what == SPFILENOTIFY_FILEEXTRACTED) {
            const DWORD error = reinterpret_cast<const FILEPATHS_W*>(first)->Win32Error;
            if (error != NO_ERROR) unpacking.ok = false;
            return error;
        }
        // everything is in a single file, so there is never another one to ask for
        return what == SPFILENOTIFY_NEEDNEWCABINET ? ERROR_FILE_NOT_FOUND : NO_ERROR;
    };
    const bool done = SetupIterateCabinetW(cabinet.c_str(), 0, each, &job);
    if (reader) FreeLibrary(reader);
    return done && job.ok;
}
