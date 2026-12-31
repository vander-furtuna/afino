// port: what the application needs from a registry, without knowing it is the windows one
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace afino {

enum class ValueType : uint32_t { Text = 1, Binary = 3, Number = 4, List = 7 };  // same numbers windows uses

struct RegistryValue {
    uint32_t type = 0;
    std::vector<uint8_t> data;
    bool operator==(const RegistryValue&) const = default;
};

enum class KeyState { Found, Missing, Denied };

class Registry {
public:
    virtual ~Registry() = default;
    virtual KeyState probe(const std::wstring& key) const = 0;
    virtual std::vector<std::wstring> children(const std::wstring& key) const = 0;
    virtual std::vector<std::wstring> names(const std::wstring& key) const = 0;
    virtual std::optional<RegistryValue> value(const std::wstring& key, const std::wstring& name) const = 0;
    // makes the key when it is missing; created tells which of the two happened
    virtual bool open(const std::wstring& key, bool* created = nullptr) = 0;
    virtual bool set(const std::wstring& key, const std::wstring& name, const RegistryValue& value) = 0;
    virtual bool erase(const std::wstring& key, const std::wstring& name) = 0;
    // true when the key is gone or when it still holds something and so must stay
    virtual bool removeIfEmpty(const std::wstring& key) = 0;
};

// ---- values as windows stores them: utf-16, little endian
inline void appendText(std::vector<uint8_t>& data, const std::wstring& s) {
    for (const wchar_t c : s) {
        data.push_back(static_cast<uint8_t>(c & 0xff));
        data.push_back(static_cast<uint8_t>(c >> 8 & 0xff));
    }
    data.insert(data.end(), {0, 0});
}
inline RegistryValue textValue(const std::wstring& s) {
    RegistryValue v{static_cast<uint32_t>(ValueType::Text), {}};
    appendText(v.data, s);
    return v;
}
inline RegistryValue listValue(const std::vector<std::wstring>& list) {
    RegistryValue v{static_cast<uint32_t>(ValueType::List), {}};
    for (const auto& s : list) appendText(v.data, s);
    v.data.insert(v.data.end(), {0, 0});
    return v;
}
inline RegistryValue numberValue(uint32_t n) {
    RegistryValue v{static_cast<uint32_t>(ValueType::Number), {}};
    for (int shift = 0; shift < 32; shift += 8) v.data.push_back(static_cast<uint8_t>(n >> shift));
    return v;
}

// reads both a single text and a list of texts
inline std::vector<std::wstring> textsOf(const std::optional<RegistryValue>& v) {
    std::vector<std::wstring> list;
    if (!v || (v->type != static_cast<uint32_t>(ValueType::Text) && v->type != static_cast<uint32_t>(ValueType::List))) return list;
    std::wstring cur;
    for (size_t i = 0; i + 1 < v->data.size(); i += 2) {
        const auto c = static_cast<wchar_t>(v->data[i] | (v->data[i + 1] << 8));
        if (c) cur += c;
        else if (!cur.empty()) { list.push_back(cur); cur.clear(); }
    }
    if (!cur.empty()) list.push_back(cur);
    return list;
}
inline std::optional<uint32_t> numberOf(const std::optional<RegistryValue>& v) {
    if (!v || v->type != static_cast<uint32_t>(ValueType::Number) || v->data.size() != 4) return std::nullopt;
    return static_cast<uint32_t>(v->data[0]) | static_cast<uint32_t>(v->data[1]) << 8 | static_cast<uint32_t>(v->data[2]) << 16 | static_cast<uint32_t>(v->data[3]) << 24;
}

// guids and key names are plain ascii, and windows does not tell upper from lower case in them
inline wchar_t lowerAscii(wchar_t c) { return c >= L'A' && c <= L'Z' ? static_cast<wchar_t>(c + 32) : c; }
inline bool sameName(const std::wstring& a, const std::wstring& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (lowerAscii(a[i]) != lowerAscii(b[i])) return false;
    return true;
}
inline bool containsName(const std::vector<std::wstring>& list, const std::wstring& s) {
    for (const auto& x : list) if (sameName(x, s)) return true;
    return false;
}

}  // namespace afino
