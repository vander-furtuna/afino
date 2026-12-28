// a registry in memory, with the same rules the application relies on
#pragma once
#include "../../src/application/registry.h"
#include <algorithm>
#include <map>

class FakeRegistry final : public afino::Registry {
public:
    using Values = std::map<std::wstring, afino::RegistryValue>;
    std::map<std::wstring, Values> keys;
    int failAfter = -1;  // how many writes still work; -1 never fails

    afino::KeyState probe(const std::wstring& key) const override { return keys.contains(key) ? afino::KeyState::Found : afino::KeyState::Missing; }
    std::vector<std::wstring> children(const std::wstring& key) const override {
        std::vector<std::wstring> list;
        const std::wstring start = key + L"\\";
        for (const auto& [name, values] : keys)
            if (name.starts_with(start) && name.find(L'\\', start.size()) == std::wstring::npos) list.push_back(name.substr(start.size()));
        return list;
    }
    std::vector<std::wstring> names(const std::wstring& key) const override {
        std::vector<std::wstring> list;
        if (const auto k = keys.find(key); k != keys.end()) for (const auto& [name, v] : k->second) list.push_back(name);
        return list;
    }
    std::optional<afino::RegistryValue> value(const std::wstring& key, const std::wstring& name) const override {
        const auto k = keys.find(key);
        if (k == keys.end()) return std::nullopt;
        const auto v = k->second.find(name);
        return v == k->second.end() ? std::nullopt : std::optional(v->second);
    }
    bool open(const std::wstring& key, bool* created = nullptr) override {
        if (created) *created = false;
        if (fails()) return false;
        if (created) *created = !keys.contains(key);
        for (size_t at = key.find(L'\\'); at != std::wstring::npos; at = key.find(L'\\', at + 1)) keys[key.substr(0, at)];
        keys[key];
        return true;
    }
    bool set(const std::wstring& key, const std::wstring& name, const afino::RegistryValue& v) override {
        if (fails() || !keys.contains(key)) return false;
        keys[key][name] = v;
        return true;
    }
    bool erase(const std::wstring& key, const std::wstring& name) override {
        const auto k = keys.find(key);
        return !fails() && k != keys.end() && k->second.erase(name) > 0;
    }
    bool removeIfEmpty(const std::wstring& key) override {
        const auto k = keys.find(key);
        if (fails() || k == keys.end()) return false;
        if (k->second.empty() && children(key).empty()) keys.erase(k);
        return true;
    }

private:
    bool fails() { return failAfter == 0 || (failAfter > 0 && failAfter-- == 0); }
};
