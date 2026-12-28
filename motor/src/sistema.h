// everything that touches windows: registry, audio service, outputs and the engine's place in them
#pragma once
#include "apo.h"
#include "ligacao.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <propidl.h>
#include <tlhelp32.h>
#include <functional>
#include <string>
#include <vector>

using std::wstring;

inline constexpr wchar_t kRender[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render";
inline constexpr wchar_t kAudio[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Audio";
inline constexpr wchar_t kProtected[] = L"DisableProtectedAudioDG";
inline constexpr wchar_t kOldState[] = L"SOFTWARE\\EqualizadorPrototipo";
inline constexpr wchar_t kFx[] = L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},";
inline constexpr wchar_t kModes[] = L"{d3993a3f-99c2-4402-b5ec-a92a0367664b},";
// places where windows takes effects: end of the output, mix of the programs, each program
inline constexpr int kStages[] = {7, 6, 5};
inline constexpr wchar_t kDefaultMode[] = L"{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}";
inline constexpr wchar_t kSysFxOff[] = L"{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5";
inline const wstring kClassKey = wstring(L"SOFTWARE\\Classes\\CLSID\\") + kClsidText;
inline const wstring kApoKey = wstring(L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\") + kClsidText;

inline std::string utf8(const wstring& w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

struct Key {
    HKEY h = nullptr;
    Key() = default;
    Key(const Key&) = delete;
    Key& operator=(const Key&) = delete;
    ~Key() { close(); }
    void close() { if (h) RegCloseKey(h); h = nullptr; }
    bool read(const wstring& path) { return RegOpenKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &h) == ERROR_SUCCESS; }
    // backup mode writes to device keys without changing who owns them
    LSTATUS write(const wstring& path, bool* created = nullptr, bool backup = false) {
        DWORD how = 0;
        const LSTATUS e = RegCreateKeyExW(HKEY_LOCAL_MACHINE, path.c_str(), 0, nullptr, backup ? REG_OPTION_BACKUP_RESTORE : 0,
                                          KEY_READ | KEY_WRITE | KEY_WOW64_64KEY, nullptr, &h, &how);
        if (created) *created = e == ERROR_SUCCESS && how == REG_CREATED_NEW_KEY;
        return e;
    }
    bool value(const wstring& name, DWORD& type, std::vector<BYTE>& data) const {
        DWORD size = 0;
        if (RegQueryValueExW(h, name.c_str(), nullptr, &type, nullptr, &size) != ERROR_SUCCESS) return false;
        data.assign(size + 4, 0);
        if (RegQueryValueExW(h, name.c_str(), nullptr, &type, data.data(), &size) != ERROR_SUCCESS) return false;
        data.resize(size);
        return true;
    }
    bool has(const wstring& name) const { return RegQueryValueExW(h, name.c_str(), nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS; }
    bool number(const wstring& name, DWORD& v) const {
        DWORD size = sizeof v, type = 0;
        return RegQueryValueExW(h, name.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(&v), &size) == ERROR_SUCCESS && type == REG_DWORD;
    }
    // reads both a single text and a list of texts
    std::vector<wstring> texts(const wstring& name) const {
        DWORD type = 0;
        std::vector<BYTE> d;
        std::vector<wstring> list;
        if (!value(name, type, d) || (type != REG_SZ && type != REG_MULTI_SZ)) return list;
        wstring cur;
        for (size_t i = 0; i + 1 < d.size(); i += 2) {
            const wchar_t c = static_cast<wchar_t>(d[i] | (d[i + 1] << 8));
            if (c) cur += c;
            else if (!cur.empty()) { list.push_back(cur); cur.clear(); }
        }
        if (!cur.empty()) list.push_back(cur);
        return list;
    }
    LSTATUS setRaw(const wstring& name, DWORD type, const std::vector<BYTE>& d) { return RegSetValueExW(h, name.c_str(), 0, type, d.data(), static_cast<DWORD>(d.size())); }
    LSTATUS setText(const wstring& name, const wstring& v) { return RegSetValueExW(h, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(v.c_str()), static_cast<DWORD>((v.size() + 1) * 2)); }
    LSTATUS setNumber(const wstring& name, DWORD v) { return RegSetValueExW(h, name.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&v), sizeof v); }
    LSTATUS setList(const wstring& name, const std::vector<wstring>& list) {
        wstring all;
        for (const auto& s : list) { all += s; all += L'\0'; }
        all += L'\0';
        return RegSetValueExW(h, name.c_str(), 0, REG_MULTI_SZ, reinterpret_cast<const BYTE*>(all.data()), static_cast<DWORD>(all.size() * 2));
    }
    std::vector<wstring> children() const {
        std::vector<wstring> list;
        wchar_t name[256];
        for (DWORD i = 0;; ++i) {
            DWORD n = 256;
            if (RegEnumKeyExW(h, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return list;
            list.push_back(name);
        }
    }
};

inline wstring upper(wstring s) {
    CharUpperBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}
inline bool sameText(const wstring& a, const wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
inline bool contains(const std::vector<wstring>& list, const wstring& s) {
    for (const auto& x : list) if (sameText(x, s)) return true;
    return false;
}

// what changes between the test tool and the installed app
struct Place {
    wstring state, folder;
    std::vector<wstring> files;
    std::function<void(const std::string&)> say;
    bool wholeFolder = true;  // false when the program that is removing everything lives in the folder
};
inline Place place;

inline wstring programFiles() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"ProgramW6432", p, MAX_PATH);
    return n && n < MAX_PATH ? wstring(p) : wstring(L"C:\\Program Files");
}
inline bool isAdmin() {
    HANDLE t;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false;
    TOKEN_ELEVATION e{};
    DWORD n = 0;
    const BOOL ok = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n);
    CloseHandle(t);
    return ok && e.TokenIsElevated;
}

inline bool enablePrivilege(const wchar_t* name) {
    HANDLE t;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) return false;
    TOKEN_PRIVILEGES p{};
    p.PrivilegeCount = 1;
    p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    const bool ok = LookupPrivilegeValueW(nullptr, name, &p.Privileges[0].Luid) && AdjustTokenPrivileges(t, FALSE, &p, 0, nullptr, nullptr) &&
                    GetLastError() == ERROR_SUCCESS;
    CloseHandle(t);
    return ok;
}

// ---- audio services
inline bool waitFor(SC_HANDLE s, DWORD wanted) {
    SERVICE_STATUS st{};
    for (int i = 0; i < 100; ++i) {
        if (!QueryServiceStatus(s, &st)) return false;
        if (st.dwCurrentState == wanted) return true;
        Sleep(200);
    }
    return false;
}

struct AudioServices {
    SC_HANDLE manager = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    std::vector<wstring> stopped;
    ~AudioServices() {
        start();
        if (manager) CloseServiceHandle(manager);
    }
    bool stopOne(const wstring& name) {
        SC_HANDLE s = OpenServiceW(manager, name.c_str(), SERVICE_STOP | SERVICE_QUERY_STATUS | SERVICE_ENUMERATE_DEPENDENTS);
        if (!s) return false;
        bool ok = true;
        DWORD need = 0, count = 0;
        EnumDependentServicesW(s, SERVICE_ACTIVE, nullptr, 0, &need, &count);
        if (need) {
            std::vector<BYTE> buf(need);
            auto* list = reinterpret_cast<ENUM_SERVICE_STATUSW*>(buf.data());
            if (EnumDependentServicesW(s, SERVICE_ACTIVE, list, need, &need, &count))
                for (DWORD i = 0; i < count && ok; ++i) ok = stopOne(list[i].lpServiceName);
        }
        SERVICE_STATUS st{};
        QueryServiceStatus(s, &st);
        if (ok && st.dwCurrentState != SERVICE_STOPPED) {
            ok = ControlService(s, SERVICE_CONTROL_STOP, &st) || GetLastError() == ERROR_SERVICE_NOT_ACTIVE;
            stopped.push_back(name);
            ok = ok && waitFor(s, SERVICE_STOPPED);
        }
        CloseServiceHandle(s);
        return ok;
    }
#ifdef AFINO_SIMULA  // lets the tests run where there is no windows audio service
    bool stop() { return true; }
    bool start() { return true; }
};
#else
    bool stop() { return manager && stopOne(L"Audiosrv") && stopOne(L"AudioEndpointBuilder"); }
    bool start() {
        bool ok = true;
        while (!stopped.empty()) {
            const wstring name = stopped.back();
            stopped.pop_back();
            SC_HANDLE s = OpenServiceW(manager, name.c_str(), SERVICE_START | SERVICE_QUERY_STATUS);
            if (!s) { ok = false; continue; }
            if (!StartServiceW(s, 0, nullptr) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) ok = false;
            else ok = waitFor(s, SERVICE_RUNNING) && ok;
            CloseServiceHandle(s);
        }
        // also covers a run that was closed halfway and left them stopped
        for (const wchar_t* name : {L"AudioEndpointBuilder", L"Audiosrv"}) {
            SC_HANDLE s = OpenServiceW(manager, name, SERVICE_START | SERVICE_QUERY_STATUS);
            if (!s) { ok = false; continue; }
            StartServiceW(s, 0, nullptr);
            ok = waitFor(s, SERVICE_RUNNING) && ok;
            CloseServiceHandle(s);
        }
        return ok;
    }
};
#endif

// ---- outputs
struct Output { wstring name, guid; bool isDefault = false; };

inline const GUID kEnumeratorClass = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
inline const GUID kEnumeratorIid = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
inline const PROPERTYKEY kFriendlyName = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

inline wstring guidOf(IMMDevice* d) {
    LPWSTR id = nullptr;
    if (!d || FAILED(d->GetId(&id))) return L"";
    const wstring s = id;
    CoTaskMemFree(id);
    const size_t p = s.find_last_of(L'{');
    return p == wstring::npos ? L"" : s.substr(p);
}

inline std::vector<Output> outputs() {
    std::vector<Output> list;
    IMMDeviceEnumerator* e = nullptr;
    if (FAILED(CoCreateInstance(kEnumeratorClass, nullptr, CLSCTX_ALL, kEnumeratorIid, reinterpret_cast<void**>(&e)))) return list;
    wstring def;
    IMMDevice* d = nullptr;
    if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eMultimedia, &d))) { def = guidOf(d); d->Release(); }
    IMMDeviceCollection* c = nullptr;
    if (SUCCEEDED(e->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &c))) {
        UINT n = 0;
        c->GetCount(&n);
        for (UINT i = 0; i < n; ++i) {
            if (FAILED(c->Item(i, &d))) continue;
            Output o;
            o.guid = guidOf(d);
            o.isDefault = sameText(o.guid, def);
            IPropertyStore* ps = nullptr;
            if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &ps))) {
                PROPVARIANT v;
                PropVariantInit(&v);
                if (SUCCEEDED(ps->GetValue(kFriendlyName, &v)) && v.vt == VT_LPWSTR) o.name = v.pwszVal;
                PropVariantClear(&v);
                ps->Release();
            }
            d->Release();
            if (!o.guid.empty()) list.push_back(o);
        }
        c->Release();
    }
    e->Release();
    return list;
}

inline wstring fxPath(const wstring& guid) { return wstring(kRender) + L"\\" + guid + L"\\FxProperties"; }
inline wstring fx(int n) { return kFx + std::to_wstring(n); }

enum class Slot { Single, List, OldEffects, Busy, Ours };

// decides where the effect fits without pushing out the maker's effects
inline Slot findSlot(const wstring& guid, int stage) {
    Key k;
    if (!k.read(fxPath(guid))) return Slot::Single;
    for (int n : kStages) if (contains(k.texts(fx(n)), kClsidText) || contains(k.texts(fx(n + 8)), kClsidText)) return Slot::Ours;
    if (k.has(fx(13)) || k.has(fx(14)) || k.has(fx(15))) return Slot::List;
    if (!k.has(fx(5)) && !k.has(fx(6)) && !k.has(fx(7)) && (k.has(fx(1)) || k.has(fx(2)))) return Slot::OldEffects;
    return k.has(fx(stage)) ? Slot::Busy : Slot::Single;
}
inline Slot bestSlot(const wstring& guid) {
    Slot s = Slot::Busy;
    for (int n : kStages) if (s == Slot::Busy) s = findSlot(guid, n);
    return s;
}
inline const char* slotText(Slot s) {
    switch (s) {
        case Slot::Single: return "pode receber o motor";
        case Slot::List: return "pode receber o motor, junto dos efeitos do fabricante";
        case Slot::OldEffects: return "não mexer: usa efeitos antigos do fabricante, que sairiam";
        case Slot::Busy: return "não mexer: o fabricante já usa todas as etapas";
        default: return "motor instalado aqui";
    }
}

inline bool deleteOpenKey(HKEY h) {
    using Fn = LONG(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtDeleteKey")));
    return fn && fn(h) >= 0;
}

// takes the effect out of every output, connected or not, or out of just one
inline bool detachAll(const wstring& only = L"") {
    bool ok = true;
    Key root, state;
    if (!root.read(kRender)) return false;
    const bool haveState = state.read(place.state);
    for (const auto& guid : root.children()) {
        if (!only.empty() && !sameText(guid, only)) continue;
        Key peek;
        if (!peek.read(fxPath(guid))) continue;
        DWORD flags = 0;
        const bool known = haveState && state.number(guid, flags);
        bool ours = known;
        for (int n : kStages) ours = ours || contains(peek.texts(fx(n)), kClsidText) || contains(peek.texts(fx(n + 8)), kClsidText);
        if (!ours) continue;
        Key k;
        if (k.write(fxPath(guid), nullptr, true) != ERROR_SUCCESS) { ok = false; continue; }
        const int stage = flags >> 8;
        const bool still = contains(k.texts(fx(stage)), kClsidText) || contains(k.texts(fx(stage + 8)), kClsidText);
        for (int n : kStages) {
            if (contains(k.texts(fx(n)), kClsidText)) ok = RegDeleteValueW(k.h, fx(n).c_str()) == ERROR_SUCCESS && ok;
            const auto many = k.texts(fx(n + 8));
            if (!contains(many, kClsidText)) continue;
            std::vector<wstring> rest;
            for (const auto& s : many) if (!sameText(s, kClsidText)) rest.push_back(s);
            DWORD type = 0;
            std::vector<BYTE> original;
            // put back the exact original when nobody changed the list meanwhile
            const bool untouched = known && (flags & 8) && rest == state.texts(L"Lista " + guid);
            LSTATUS e;
            if (untouched && (flags & 4) && state.value(L"Original " + guid, type, original)) e = k.setRaw(fx(n + 8), type, original);
            else if (rest.empty() || (untouched && !(flags & 4))) e = RegDeleteValueW(k.h, fx(n + 8).c_str());
            else e = k.setList(fx(n + 8), rest);
            ok = e == ERROR_SUCCESS && ok;
        }
        const wstring modes = kModes + std::to_wstring(stage);
        // a driver that rewrote the output after us may need the modes for its own effect
        bool theirs = false;
        for (int n : kStages) theirs = theirs || (!still && (k.has(fx(n)) || k.has(fx(n + 8))));
        if (known && (flags & 1) && !theirs && k.texts(modes) == std::vector<wstring>{kDefaultMode}) ok = RegDeleteValueW(k.h, modes.c_str()) == ERROR_SUCCESS && ok;
        if (known && (flags & 2)) {
            DWORD values = 0, keys = 0;
            RegQueryInfoKeyW(k.h, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr);
            if (!values && !keys) ok = deleteOpenKey(k.h) && ok;
        }
    }
    return ok;
}

inline bool anotherEffectNeedsSwitch() {
    Key k;
    return k.read(L"SOFTWARE\\EqualizerAPO");
}

// true when nothing of ours is left
inline bool cleanUp() {
    bool ok = detachAll();
    if (!ok) place.say("Não consegui soltar o motor de todas as saídas.");
    Key state;
    DWORD before = 0;
    if (state.read(place.state) && state.number(L"ProtecaoAntes", before) && before != 1) {
        if (anotherEffectNeedsSwitch()) {
            place.say("O Equalizer APO também usa a chave DisableProtectedAudioDG, então ela ficou ligada.");
        } else {
            Key audio;
            LSTATUS e = audio.write(kAudio);
            if (e == ERROR_SUCCESS) e = before == 2 ? RegDeleteValueW(audio.h, kProtected) : audio.setNumber(kProtected, before);
            if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) { ok = false; place.say("Não consegui religar a proteção de áudio do Windows."); }
        }
    }
    state.close();
    const LSTATUS a = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kClassKey.c_str()), b = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kApoKey.c_str());
    if ((a != ERROR_SUCCESS && a != ERROR_FILE_NOT_FOUND) || (b != ERROR_SUCCESS && b != ERROR_FILE_NOT_FOUND)) { ok = false; place.say("Não consegui apagar o registro do efeito."); }
    bool gone = true;
    for (const auto& name : place.files) {
        const wstring file = place.folder + L"\\" + name;
        bool out = false;
        for (int i = 0; i < 50 && !out; ++i) {
            out = DeleteFileW(file.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
            if (!out) Sleep(200);
        }
        gone = gone && out;
    }
    if (gone && place.wholeFolder) gone = RemoveDirectoryW(place.folder.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
    if (!gone) { ok = false; place.say("Ficou para trás: " + utf8(place.folder)); }
    // the record goes last, so a failed removal can be tried again
    if (ok) {
        const LSTATUS e = RegDeleteTreeW(HKEY_LOCAL_MACHINE, place.state.c_str());
        ok = e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND;
    }
    return ok;
}

inline bool registerEffect(const wstring& dll) {
    Key c, p, a;
    bool ok = c.write(kClassKey) == ERROR_SUCCESS && c.setText(L"", kEffectName) == ERROR_SUCCESS;
    ok = ok && p.write(kClassKey + L"\\InprocServer32") == ERROR_SUCCESS && p.setText(L"", dll) == ERROR_SUCCESS && p.setText(L"ThreadingModel", L"Both") == ERROR_SUCCESS;
    ok = ok && a.write(kApoKey) == ERROR_SUCCESS && a.setText(L"FriendlyName", kEffectName) == ERROR_SUCCESS && a.setText(L"Copyright", L"") == ERROR_SUCCESS;
    const struct { const wchar_t* name; DWORD v; } numbers[] = {{L"MajorVersion", 0}, {L"MinorVersion", 4}, {L"Flags", 15}, {L"MinInputConnections", 1}, {L"MaxInputConnections", 1},
        {L"MinOutputConnections", 1}, {L"MaxOutputConnections", 1}, {L"MaxInstances", 0xffffffff}, {L"NumAPOInterfaces", 1}};
    for (const auto& n : numbers) ok = ok && a.setNumber(n.name, n.v) == ERROR_SUCCESS;
    return ok && a.setText(L"APOInterface0", L"{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}") == ERROR_SUCCESS;
}

inline DWORD audioProcess() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    DWORD pid = 0;
    for (BOOL more = Process32FirstW(snap, &e); more; more = Process32NextW(snap, &e))
        if (sameText(e.szExeFile, L"audiodg.exe")) pid = e.th32ProcessID;
    CloseHandle(snap);
    return pid;
}

inline int engineLoaded(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) return -1;
    MODULEENTRY32W m{};
    m.dwSize = sizeof m;
    int found = 0;
    const wstring ours = place.folder + L"\\motor.dll";
    for (BOOL more = Module32FirstW(snap, &m); more; more = Module32NextW(snap, &m))
        if (sameText(m.szExePath, ours)) found = 1;
    CloseHandle(snap);
    return found;
}

inline bool attach(const wstring& guid, Slot slot, int stage) {
    Key k, state;
    bool created = false;
    if (state.write(place.state) != ERROR_SUCCESS || k.write(fxPath(guid), &created, true) != ERROR_SUCCESS) return false;
    const wstring one = fx(stage), list = fx(stage + 8), modes = kModes + std::to_wstring(stage);
    const bool addModes = !k.has(modes), hadList = k.has(list);
    // a list hides the single value, so the maker's effect there joins the list
    auto many = hadList ? k.texts(list) : k.texts(one);
    if (slot == Slot::List) {
        DWORD type = 0;
        std::vector<BYTE> original;
        if (hadList && (!k.value(list, type, original) || state.setRaw(L"Original " + guid, type, original) != ERROR_SUCCESS)) return false;
        if (state.setList(L"Lista " + guid, many) != ERROR_SUCCESS) return false;
    }
    const DWORD flags = (addModes ? 1u : 0u) | (created ? 2u : 0u) | (hadList ? 4u : 0u) | (slot == Slot::List ? 8u : 0u) | static_cast<DWORD>(stage) << 8;
    if (state.setNumber(guid, flags) != ERROR_SUCCESS) return false;
    if (addModes && k.setList(modes, {kDefaultMode}) != ERROR_SUCCESS) return false;
    if (slot == Slot::Single) return k.setText(one, kClsidText) == ERROR_SUCCESS;
    many.push_back(kClsidText);
    return k.setList(list, many) == ERROR_SUCCESS;
}

inline void forget(const wstring& guid) {
    Key state;
    if (state.write(place.state) != ERROR_SUCCESS) return;
    for (const wstring& name : {guid, L"Lista " + guid, L"Original " + guid}) RegDeleteValueW(state.h, name.c_str());
}

inline const GUID kClientIid = {0x1CB9AD4C, 0xDBFA, 0x4c32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
inline const GUID kRenderIid = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

// plays two seconds of silence, enough for windows to load the effects of the output
inline bool playSilence(const wstring& guid) {
    IMMDeviceEnumerator* e = nullptr;
    IMMDevice* d = nullptr;
    IAudioClient* c = nullptr;
    IAudioRenderClient* out = nullptr;
    WAVEFORMATEX* f = nullptr;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(kEnumeratorClass, nullptr, CLSCTX_ALL, kEnumeratorIid, reinterpret_cast<void**>(&e))) &&
        SUCCEEDED(e->GetDevice((L"{0.0.0.00000000}." + guid).c_str(), &d)) && SUCCEEDED(d->Activate(kClientIid, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&c))) &&
        SUCCEEDED(c->GetMixFormat(&f)) && SUCCEEDED(c->Initialize(AUDCLNT_SHAREMODE_SHARED, 0, 5000000, 0, f, nullptr)) &&
        SUCCEEDED(c->GetService(kRenderIid, reinterpret_cast<void**>(&out)))) {
        UINT32 size = 0, waiting = 0;
        c->GetBufferSize(&size);
        ok = true;
        for (int i = 0; ok && i < 20; ++i) {
            BYTE* data = nullptr;
            ok = SUCCEEDED(c->GetCurrentPadding(&waiting));
            const UINT32 room = size - waiting;
            if (ok && room) {
                ok = SUCCEEDED(out->GetBuffer(room, &data));
                if (ok) {
                    memset(data, 0, static_cast<size_t>(room) * f->nBlockAlign);
                    ok = SUCCEEDED(out->ReleaseBuffer(room, 0));
                }
            }
            if (ok && i == 0) ok = SUCCEEDED(c->Start());
            Sleep(100);
        }
        c->Stop();
    }
    if (f) CoTaskMemFree(f);
    if (out) out->Release();
    if (c) c->Release();
    if (d) d->Release();
    if (e) e->Release();
    return ok;
}

inline const char* stageText(int stage) { return stage == 7 ? "final da saída" : stage == 6 ? "mistura dos programas" : "cada programa"; }

// puts the engine in the last stage that windows really uses; 0 when none works
inline int tryStages(const wstring& guid, AudioServices& services, bool& ok) {
    enablePrivilege(L"SeDebugPrivilege");
    Link own, general;
    own.open(upper(guid));
    general.open(L"GERAL");
    const auto total = [&](auto member) {
        return (own.get() ? (own.get()->*member).load() : 0) + (general.get() ? (general.get()->*member).load() : 0);
    };
    for (int stage : kStages) {
        const std::string title = "Etapa \"" + std::string(stageText(stage)) + "\": ";
        const Slot slot = findSlot(guid, stage);
        if (slot != Slot::Single && slot != Slot::List) { place.say(title + "ocupada pelo fabricante"); continue; }
        const uint64_t frames = total(&Shared::frames);
        const uint32_t created = total(&Shared::created), prepared = total(&Shared::prepared), refused = total(&Shared::refused);
        ok = attach(guid, slot, stage) && services.start();
        if (!ok) { place.say(title + "falhou ao configurar"); return 0; }
#ifdef AFINO_SIMULA
        wchar_t fails[8] = {};
        GetEnvironmentVariableW(L"AFINO_FALHA", fails, 8);  // how many stages windows refuses
        if (7 - stage >= _wtoi(fails)) return stage;
#endif
        bool played = false;
        for (int i = 0; i < 10 && !played; ++i) {
            Sleep(1000);
            played = playSilence(guid);
        }
        const DWORD pid = audioProcess();
        const int loaded = pid ? engineLoaded(pid) : -1;
        const bool used = own.get() || general.get() ? total(&Shared::frames) != frames : loaded == 1;
        place.say(title + (used ? "o Windows usou o motor" : "o Windows não usou o motor"));
        place.say(std::string("  som de teste: ") + (played ? "tocou" : "não tocou") + ", DLL no audiodg: " + (loaded == 1 ? "sim" : loaded == 0 ? "não" : "não deu para ver") +
                  ", criado: " + std::to_string(total(&Shared::created) - created) + ", preparado: " + std::to_string(total(&Shared::prepared) - prepared) +
                  ", recusado: " + std::to_string(total(&Shared::refused) - refused));
        if (used) return stage;
        if (!services.stop() || !detachAll(guid)) { ok = false; return 0; }
        forget(guid);
    }
    return 0;
}

// ---- what an installation looks like from outside, without administrator
inline std::vector<std::pair<wstring, int>> installedOutputs() {
    std::vector<std::pair<wstring, int>> list;
    Key state;
    if (!state.read(place.state)) return list;
    for (DWORD i = 0;; ++i) {
        wchar_t name[256];
        DWORD n = 256, flags = 0;
        if (RegEnumValueW(state.h, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return list;
        if (name[0] == L'{' && state.number(name, flags)) list.emplace_back(name, flags >> 8);
    }
}

// a driver update can rewrite the output and take the engine out of it
inline bool needsRepair(const wstring& guid, int stage) {
    Key output, k, engine, audio;
    if (!output.read(wstring(kRender) + L"\\" + guid)) return false;  // the device was removed for good
    DWORD off = 0;
    if (!engine.read(kClassKey + L"\\InprocServer32") || (audio.read(kAudio) && !(audio.number(kProtected, off) && off == 1))) return true;
    HKEY raw = nullptr;
    const LSTATUS e = RegOpenKeyExW(HKEY_LOCAL_MACHINE, fxPath(guid).c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &raw);
    if (raw) RegCloseKey(raw);
    if (e == ERROR_FILE_NOT_FOUND) return true;
    if (e != ERROR_SUCCESS || !k.read(fxPath(guid))) return false;
    return !contains(k.texts(fx(k.has(fx(stage + 8)) ? stage + 8 : stage)), kClsidText);
}
