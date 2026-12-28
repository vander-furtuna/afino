// adapter: the application's registry port over the real windows registry
#pragma once
#include "../application/registry.h"
#include <windows.h>

class WindowsRegistry final : public afino::Registry {
public:
    // base goes before every key, so the tests can work inside a corner of their own
    explicit WindowsRegistry(HKEY root = HKEY_LOCAL_MACHINE, std::wstring base = L"") : root_(root), base_(std::move(base)) {}

    afino::KeyState probe(const std::wstring& key) const override {
        Handle k;
        const LSTATUS e = openRead(key, k);
        return e == ERROR_SUCCESS ? afino::KeyState::Found : e == ERROR_FILE_NOT_FOUND ? afino::KeyState::Missing : afino::KeyState::Denied;
    }
    std::vector<std::wstring> children(const std::wstring& key) const override {
        std::vector<std::wstring> list;
        Handle k;
        if (openRead(key, k) != ERROR_SUCCESS) return list;
        wchar_t name[256];
        for (DWORD i = 0;; ++i) {
            DWORD n = 256;
            if (RegEnumKeyExW(k.h, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return list;
            list.emplace_back(name);
        }
    }
    std::vector<std::wstring> names(const std::wstring& key) const override {
        std::vector<std::wstring> list;
        Handle k;
        if (openRead(key, k) != ERROR_SUCCESS) return list;
        wchar_t name[256];
        for (DWORD i = 0;; ++i) {
            DWORD n = 256;
            if (RegEnumValueW(k.h, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return list;
            list.emplace_back(name);
        }
    }
    std::optional<afino::RegistryValue> value(const std::wstring& key, const std::wstring& name) const override {
        Handle k;
        DWORD type = 0, size = 0;
        if (openRead(key, k) != ERROR_SUCCESS || RegQueryValueExW(k.h, name.c_str(), nullptr, &type, nullptr, &size) != ERROR_SUCCESS) return std::nullopt;
        afino::RegistryValue v;
        v.data.resize(size + 4);
        size = static_cast<DWORD>(v.data.size());
        if (RegQueryValueExW(k.h, name.c_str(), nullptr, &type, v.data.data(), &size) != ERROR_SUCCESS) return std::nullopt;
        v.type = type;
        v.data.resize(size);
        return v;
    }
    bool open(const std::wstring& key, bool* created = nullptr) override {
        Handle k;
        DWORD how = 0;
        const LSTATUS e = RegCreateKeyExW(root_, (base_ + key).c_str(), 0, nullptr, option(key), KEY_READ | KEY_WRITE | KEY_WOW64_64KEY, nullptr, &k.h, &how);
        if (created) *created = e == ERROR_SUCCESS && how == REG_CREATED_NEW_KEY;
        return e == ERROR_SUCCESS;
    }
    bool set(const std::wstring& key, const std::wstring& name, const afino::RegistryValue& v) override {
        Handle k;
        return openWrite(key, k) && RegSetValueExW(k.h, name.c_str(), 0, v.type, v.data.data(), static_cast<DWORD>(v.data.size())) == ERROR_SUCCESS;
    }
    bool erase(const std::wstring& key, const std::wstring& name) override {
        Handle k;
        return openWrite(key, k) && RegDeleteValueW(k.h, name.c_str()) == ERROR_SUCCESS;
    }
    bool removeIfEmpty(const std::wstring& key) override {
        Handle k;
        DWORD values = 0, keys = 0;
        if (!openWrite(key, k, DELETE)) return false;
        if (RegQueryInfoKeyW(k.h, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return false;
        return values || keys || deleteOpenKey(k.h);
    }

private:
    struct Handle {
        HKEY h = nullptr;
        Handle() = default;
        Handle(const Handle&) = delete;
        Handle& operator=(const Handle&) = delete;
        ~Handle() { if (h) RegCloseKey(h); }
    };

    // backup mode writes to device keys without changing who owns them; only the real ones need it
    DWORD option(const std::wstring& key) const {
        static const std::wstring devices = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\";
        return root_ == HKEY_LOCAL_MACHINE && key.compare(0, devices.size(), devices) == 0 ? REG_OPTION_BACKUP_RESTORE : 0;
    }
    LSTATUS openRead(const std::wstring& key, Handle& k) const { return RegOpenKeyExW(root_, (base_ + key).c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &k.h); }
    // never makes a key: writing to one that is gone is a failure, not a new key.
    // it still goes through create, the only call where windows documents backup mode
    bool openWrite(const std::wstring& key, Handle& k, REGSAM more = 0) const {
        if (probe(key) == afino::KeyState::Missing) return false;
        return RegCreateKeyExW(root_, (base_ + key).c_str(), 0, nullptr, option(key), KEY_READ | KEY_WRITE | KEY_WOW64_64KEY | more, nullptr, &k.h, nullptr) == ERROR_SUCCESS;
    }
    // the usual way to delete opens the key again without backup mode, and windows refuses it
    static bool deleteOpenKey(HKEY h) {
        using Fn = LONG(WINAPI*)(HANDLE);
        const auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtDeleteKey")));
        return fn && fn(h) >= 0;
    }

    HKEY root_;
    std::wstring base_;
};
