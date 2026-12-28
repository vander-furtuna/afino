// command line tool for the engine: test, install, measure and remove
#include "apo.h"
#include "presets.h"
#include "ligacao.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <conio.h>
#include <propsys.h>
#include <propidl.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

namespace {

using std::wstring;

constexpr wchar_t kRender[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\MMDevices\\Audio\\Render";
constexpr wchar_t kAudio[] = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Audio";
constexpr wchar_t kProtected[] = L"DisableProtectedAudioDG";
constexpr wchar_t kOldState[] = L"SOFTWARE\\EqualizadorPrototipo";
constexpr wchar_t kFx[] = L"{d04e05a6-594b-4fb6-a80d-01af5eed7d1d},";
constexpr wchar_t kModes[] = L"{d3993a3f-99c2-4402-b5ec-a92a0367664b},";
// places where windows takes effects: end of the output, mix of the programs, each program
constexpr int kStages[] = {7, 6, 5};
constexpr wchar_t kDefaultMode[] = L"{C18E2F7E-933D-4965-B7D1-1EEF228D2AF3}";
constexpr wchar_t kSysFxOff[] = L"{1da5d803-d492-4edd-8c23-e0c0ffee7f0e},5";
const wstring kClassKey = wstring(L"SOFTWARE\\Classes\\CLSID\\") + kClsidText;
const wstring kApoKey = wstring(L"SOFTWARE\\Classes\\AudioEngine\\AudioProcessingObjects\\") + kClsidText;

std::string utf8(const wstring& w) {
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

wstring upper(wstring s) {
    CharUpperBuffW(s.data(), static_cast<DWORD>(s.size()));
    return s;
}
bool sameText(const wstring& a, const wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
bool contains(const std::vector<wstring>& list, const wstring& s) {
    for (const auto& x : list) if (sameText(x, s)) return true;
    return false;
}

wstring installFolder() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"ProgramW6432", p, MAX_PATH);
    return (n && n < MAX_PATH ? wstring(p) : wstring(L"C:\\Program Files")) + L"\\Afino teste";
}
wstring toolFolder() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, p, MAX_PATH);
    const wstring s(p, n);
    return s.substr(0, s.find_last_of(L'\\'));
}

bool isAdmin() {
    HANDLE t;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) return false;
    TOKEN_ELEVATION e{};
    DWORD n = 0;
    const BOOL ok = GetTokenInformation(t, TokenElevation, &e, sizeof e, &n);
    CloseHandle(t);
    return ok && e.TokenIsElevated;
}

bool enablePrivilege(const wchar_t* name) {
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
bool waitFor(SC_HANDLE s, DWORD wanted) {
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

// ---- outputs
struct Output { wstring name, guid; bool isDefault = false; };

const GUID kEnumeratorClass = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
const GUID kEnumeratorIid = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
const PROPERTYKEY kFriendlyName = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};

wstring guidOf(IMMDevice* d) {
    LPWSTR id = nullptr;
    if (!d || FAILED(d->GetId(&id))) return L"";
    const wstring s = id;
    CoTaskMemFree(id);
    const size_t p = s.find_last_of(L'{');
    return p == wstring::npos ? L"" : s.substr(p);
}

std::vector<Output> outputs() {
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

wstring fxPath(const wstring& guid) { return wstring(kRender) + L"\\" + guid + L"\\FxProperties"; }
wstring fx(int n) { return kFx + std::to_wstring(n); }

enum class Slot { Single, List, OldEffects, Busy, Ours };

// decides where the effect fits without pushing out the maker's effects
Slot findSlot(const wstring& guid, int stage) {
    Key k;
    if (!k.read(fxPath(guid))) return Slot::Single;
    for (int n : kStages) if (contains(k.texts(fx(n)), kClsidText) || contains(k.texts(fx(n + 8)), kClsidText)) return Slot::Ours;
    if (k.has(fx(13)) || k.has(fx(14)) || k.has(fx(15))) return Slot::List;
    if (!k.has(fx(5)) && !k.has(fx(6)) && !k.has(fx(7)) && (k.has(fx(1)) || k.has(fx(2)))) return Slot::OldEffects;
    return k.has(fx(stage)) ? Slot::Busy : Slot::Single;
}
Slot bestSlot(const wstring& guid) {
    Slot s = Slot::Busy;
    for (int n : kStages) if (s == Slot::Busy) s = findSlot(guid, n);
    return s;
}
const char* slotText(Slot s) {
    switch (s) {
        case Slot::Single: return "pode receber o motor";
        case Slot::List: return "pode receber o motor, junto dos efeitos do fabricante";
        case Slot::OldEffects: return "não mexer: usa efeitos antigos do fabricante, que sairiam";
        case Slot::Busy: return "não mexer: o fabricante já usa todas as etapas";
        default: return "motor instalado aqui";
    }
}

int list() {
    const auto all = outputs();
    if (all.empty()) { puts("Nenhuma saída de som ativa."); return 1; }
    for (size_t i = 0; i < all.size(); ++i) {
        printf("%zu. %s%s\n   %s\n", i + 1, utf8(all[i].name).c_str(), all[i].isDefault ? "  (padrão)" : "", slotText(bestSlot(all[i].guid)));
        Key k;
        DWORD v = 0;
        if (k.read(fxPath(all[i].guid)) && k.number(kSysFxOff, v) && v) puts("   Atenção: os aprimoramentos de áudio desta saída estão desligados no Windows.");
    }
    return 0;
}

bool deleteOpenKey(HKEY h) {
    using Fn = LONG(WINAPI*)(HANDLE);
    auto fn = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtDeleteKey")));
    return fn && fn(h) >= 0;
}

// takes the effect out of every output, connected or not
bool detachAll() {
    bool ok = true;
    Key root, state;
    if (!root.read(kRender)) return false;
    const bool haveState = state.read(kState);
    for (const auto& guid : root.children()) {
        Key peek;
        if (!peek.read(fxPath(guid))) continue;
        DWORD flags = 0;
        const bool known = haveState && state.number(guid, flags);
        bool ours = known;
        for (int n : kStages) ours = ours || contains(peek.texts(fx(n)), kClsidText) || contains(peek.texts(fx(n + 8)), kClsidText);
        if (!ours) continue;
        Key k;
        if (k.write(fxPath(guid), nullptr, true) != ERROR_SUCCESS) { ok = false; continue; }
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
        const wstring modes = kModes + std::to_wstring(flags >> 8);
        if (known && (flags & 1) && k.has(modes)) ok = RegDeleteValueW(k.h, modes.c_str()) == ERROR_SUCCESS && ok;
        if (known && (flags & 2)) {
            DWORD values = 0, keys = 0;
            RegQueryInfoKeyW(k.h, nullptr, nullptr, nullptr, &keys, nullptr, nullptr, &values, nullptr, nullptr, nullptr, nullptr);
            if (!values && !keys) ok = deleteOpenKey(k.h) && ok;
        }
    }
    return ok;
}

bool anotherEffectNeedsSwitch() {
    Key k;
    return k.read(L"SOFTWARE\\EqualizerAPO");
}

// true when nothing of ours is left
bool cleanUp() {
    bool ok = detachAll();
    if (!ok) puts("Não consegui soltar o motor de todas as saídas.");
    Key state;
    DWORD before = 0;
    if (state.read(kState) && state.number(L"ProtecaoAntes", before) && before != 1) {
        if (anotherEffectNeedsSwitch()) {
            puts("O Equalizer APO também usa a chave DisableProtectedAudioDG, então ela ficou ligada.");
        } else {
            Key audio;
            LSTATUS e = audio.write(kAudio);
            if (e == ERROR_SUCCESS) e = before == 2 ? RegDeleteValueW(audio.h, kProtected) : audio.setNumber(kProtected, before);
            if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) { ok = false; puts("Não consegui religar a proteção de áudio do Windows."); }
        }
    }
    state.close();
    const LSTATUS a = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kClassKey.c_str()), b = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kApoKey.c_str());
    if ((a != ERROR_SUCCESS && a != ERROR_FILE_NOT_FOUND) || (b != ERROR_SUCCESS && b != ERROR_FILE_NOT_FOUND)) { ok = false; puts("Não consegui apagar o registro do efeito."); }
    const wstring dll = installFolder() + L"\\motor.dll";
    bool gone = false;
    for (int i = 0; i < 50 && !gone; ++i) {
        gone = DeleteFileW(dll.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
        if (!gone) Sleep(200);
    }
    if (gone) gone = RemoveDirectoryW(installFolder().c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND;
    if (!gone) { ok = false; printf("Ficou para tras: %s\n", utf8(installFolder()).c_str()); }
    // the record goes last, so a failed removal can be tried again
    if (ok) {
        const LSTATUS e = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kState);
        ok = e == ERROR_SUCCESS || e == ERROR_FILE_NOT_FOUND;
    }
    return ok;
}

bool registerEffect(const wstring& dll) {
    Key c, p, a;
    bool ok = c.write(kClassKey) == ERROR_SUCCESS && c.setText(L"", kEffectName) == ERROR_SUCCESS;
    ok = ok && p.write(kClassKey + L"\\InprocServer32") == ERROR_SUCCESS && p.setText(L"", dll) == ERROR_SUCCESS && p.setText(L"ThreadingModel", L"Both") == ERROR_SUCCESS;
    ok = ok && a.write(kApoKey) == ERROR_SUCCESS && a.setText(L"FriendlyName", kEffectName) == ERROR_SUCCESS && a.setText(L"Copyright", L"") == ERROR_SUCCESS;
    const struct { const wchar_t* name; DWORD v; } numbers[] = {{L"MajorVersion", 0}, {L"MinorVersion", 3}, {L"Flags", 15}, {L"MinInputConnections", 1}, {L"MaxInputConnections", 1},
        {L"MinOutputConnections", 1}, {L"MaxOutputConnections", 1}, {L"MaxInstances", 0xffffffff}, {L"NumAPOInterfaces", 1}};
    for (const auto& n : numbers) ok = ok && a.setNumber(n.name, n.v) == ERROR_SUCCESS;
    return ok && a.setText(L"APOInterface0", L"{FD7F2B29-24D0-4B5C-B177-592C39F9CA10}") == ERROR_SUCCESS;
}

DWORD audioProcess() {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    DWORD pid = 0;
    for (BOOL more = Process32FirstW(snap, &e); more; more = Process32NextW(snap, &e))
        if (sameText(e.szExeFile, L"audiodg.exe")) pid = e.th32ProcessID;
    CloseHandle(snap);
    return pid;
}

int engineLoaded(DWORD pid) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, pid);
    if (snap == INVALID_HANDLE_VALUE) return -1;
    MODULEENTRY32W m{};
    m.dwSize = sizeof m;
    int found = 0;
    const wstring ours = installFolder() + L"\\motor.dll";
    for (BOOL more = Module32FirstW(snap, &m); more; more = Module32NextW(snap, &m))
        if (sameText(m.szExePath, ours)) found = 1;
    CloseHandle(snap);
    return found;
}

bool attach(const wstring& guid, Slot slot, int stage) {
    Key k, state;
    bool created = false;
    if (state.write(kState) != ERROR_SUCCESS || k.write(fxPath(guid), &created, true) != ERROR_SUCCESS) return false;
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

void forget(const wstring& guid) {
    Key state;
    if (state.write(kState) != ERROR_SUCCESS) return;
    for (const wstring& name : {guid, L"Lista " + guid, L"Original " + guid}) RegDeleteValueW(state.h, name.c_str());
}

const GUID kClientIid = {0x1CB9AD4C, 0xDBFA, 0x4c32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
const GUID kRenderIid = {0xF294ACFC, 0x3146, 0x4483, {0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2}};

// plays two seconds of silence, enough for windows to load the effects of the output
bool playSilence(const wstring& guid) {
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

const char* stageText(int stage) { return stage == 7 ? "final da saída" : stage == 6 ? "mistura dos programas" : "cada programa"; }

int install(int number) {
    const auto all = outputs();
    if (number < 1 || number > static_cast<int>(all.size())) { puts("Escolha um número da lista. Veja com: afino listar"); return 1; }
    Key existing, old;
    if (existing.read(kState)) { puts("O motor já está instalado. Remova antes com: afino remover"); return 1; }
    if (old.read(kOldState)) { puts("A versão anterior ainda está instalada. Na pasta dela, rode antes: prototipo remover"); return 1; }
    const Output& o = all[number - 1];
    const Slot best = bestSlot(o.guid);
    if (best != Slot::Single && best != Slot::List) { printf("%s: %s\n", utf8(o.name).c_str(), slotText(best)); return 1; }
    Key protection;
    DWORD off = 0;
    const bool alreadyOff = protection.read(kAudio) && protection.number(kProtected, off) && off == 1;
    printf("Saída: %s\n\nIsto vai:\n - parar o som algumas vezes, por até um minuto no total\n%s - colocar o motor nesta saída e conferir se o Windows usa ele\n\nPara desfazer tudo: afino remover\n\nDigite SIM para continuar: ", utf8(o.name).c_str(),
           alreadyOff ? " - manter como está a proteção de áudio do Windows, que já estava desligada (DisableProtectedAudioDG)\n"
                      : " - desligar uma proteção de áudio do Windows (DisableProtectedAudioDG)\n   Programas com som protegido podem ficar sem som até você remover\n");
    char answer[16] = {};
    if (!fgets(answer, sizeof answer, stdin) || (strcmp(answer, "SIM\n") && strcmp(answer, "SIM\r\n"))) { puts("Nada foi alterado."); return 1; }

    AudioServices services;
    if (!services.stop()) {
        services.start();
        puts("Não consegui parar o serviço de som. Nada foi alterado.");
        return 1;
    }
    const wstring dll = installFolder() + L"\\motor.dll";
    bool ok = false;
    {
        Key state, audio;
        DWORD before = 2;
        ok = state.write(kState) == ERROR_SUCCESS && audio.write(kAudio) == ERROR_SUCCESS;
        if (ok) audio.number(kProtected, before);
        ok = ok && state.setNumber(L"ProtecaoAntes", before) == ERROR_SUCCESS;
        ok = ok && (CreateDirectoryW(installFolder().c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS);
        ok = ok && CopyFileW((toolFolder() + L"\\motor.dll").c_str(), dll.c_str(), FALSE);
        ok = ok && registerEffect(dll) && audio.setNumber(kProtected, 1) == ERROR_SUCCESS;
    }
    enablePrivilege(L"SeDebugPrivilege");
    Link own, general;
    own.open(upper(o.guid));
    general.open(L"GERAL");
    const auto total = [&](auto member) {
        return (own.get() ? (own.get()->*member).load() : 0) + (general.get() ? (general.get()->*member).load() : 0);
    };
    int working = 0;
    for (int stage : kStages) {
        if (!ok || working) break;
        const Slot slot = findSlot(o.guid, stage);
        if (slot != Slot::Single && slot != Slot::List) { printf("\nEtapa \"%s\": ocupada pelo fabricante\n", stageText(stage)); continue; }
        printf("\nEtapa \"%s\": ", stageText(stage));
        fflush(stdout);
        const uint64_t frames = total(&Shared::frames);
        const uint32_t created = total(&Shared::created), prepared = total(&Shared::prepared), refused = total(&Shared::refused);
        ok = attach(o.guid, slot, stage) && services.start();
        if (!ok) { puts("falhou ao configurar"); break; }
        bool played = false;
        for (int i = 0; i < 10 && !played; ++i) {
            Sleep(1000);
            played = playSilence(o.guid);
        }
        const DWORD pid = audioProcess();
        const int loaded = pid ? engineLoaded(pid) : -1;
        const bool used = own.get() || general.get() ? total(&Shared::frames) != frames : loaded == 1;
        printf("%s\n", used ? "o Windows usou o motor" : "o Windows não usou o motor");
        printf("  som de teste: %s, DLL no audiodg: %s", played ? "tocou" : "não tocou", loaded == 1 ? "sim" : loaded == 0 ? "não" : "não deu para ver");
        printf(", criado: %u, preparado: %u, recusado: %u", total(&Shared::created) - created, total(&Shared::prepared) - prepared, total(&Shared::refused) - refused);
        puts("");
        if (used) { working = stage; break; }
        if (!services.stop() || !detachAll()) { ok = false; break; }
        forget(o.guid);
    }
    if (!working) {
        puts(ok ? "\nNenhuma etapa funcionou. Desfazendo." : "\nAlgo falhou. Desfazendo.");
        services.stop();
        const bool clean = cleanUp();
        const bool back = services.start();
        puts(clean ? "Tudo voltou ao que era." : "Rode: afino remover");
        if (!back) puts("O serviço de som não voltou. Reinicie o computador.");
        return 1;
    }
    puts("\nInstalado, no preset Plano: o som não muda até você escolher outro.\nPara ouvir os presets: afino ouvir");
    return 0;
}

int removeAll() {
    AudioServices services;
    if (!services.stop()) { services.start(); puts("Não consegui parar o serviço de som. Nada foi alterado."); return 1; }
    const bool ok = cleanUp();
    const bool back = services.start();
    puts(ok ? "Removido. Nenhum arquivo ou chave do motor ficou." : "A remoção ficou incompleta. Rode o mesmo comando de novo.");
    if (!back) puts("O serviço de som não voltou sozinho. Reinicie o computador.");
    return ok && back ? 0 : 1;
}

// ---- test without installing
struct TestFormat final : IAudioMediaType {
    WAVEFORMATEXTENSIBLE f{};
    TestFormat(DWORD rate, WORD channels) {
        f.Format = {WAVE_FORMAT_EXTENSIBLE, channels, rate, rate * channels * 4, static_cast<WORD>(channels * 4), 32, 22};
        f.Samples.wValidBitsPerSample = 32;
        f.SubFormat = kSubtypeFloat;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE IsCompressedFormat(BOOL* b) override { *b = FALSE; return S_OK; }
    HRESULT STDMETHODCALLTYPE IsEqual(IAudioMediaType*, DWORD*) override { return E_NOTIMPL; }
    const WAVEFORMATEX* STDMETHODCALLTYPE GetAudioFormat() override { return &f.Format; }
    HRESULT STDMETHODCALLTYPE GetUncompressedAudioFormat(UncompressedAudioFormat*) override { return E_NOTIMPL; }
};

// stands in for the output that windows describes to the engine
struct TestOutput final : IPropertyStore {
    wstring name;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE GetCount(DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetAt(DWORD, PROPERTYKEY*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetValue(REFPROPERTYKEY, PROPVARIANT* v) override {
        v->pwszVal = static_cast<LPWSTR>(CoTaskMemAlloc((name.size() + 1) * 2));
        if (!v->pwszVal) return E_OUTOFMEMORY;
        memcpy(v->pwszVal, name.c_str(), (name.size() + 1) * 2);
        v->vt = VT_LPWSTR;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetValue(REFPROPERTYKEY, REFPROPVARIANT) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Commit() override { return E_NOTIMPL; }
};

double expectedDb(const afino::Settings& s, double hz, double rate) {
    double db = s.preDb;
    for (uint32_t i = 0; i < s.count; ++i) {
        afino::Band b = s.bands[i];
        if (afino::fit(b, rate)) db += afino::responseDb(afino::design(b, rate), hz, rate);
    }
    return db;
}

int test() {
    HMODULE dll = LoadLibraryW((toolFolder() + L"\\motor.dll").c_str());
    if (!dll) { puts("FALHOU: motor.dll não abriu. Ela precisa estar na mesma pasta."); return 1; }
    using Get = HRESULT(STDMETHODCALLTYPE*)(REFCLSID, REFIID, void**);
    auto get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(dll, "DllGetClassObject")));
    IClassFactory* factory = nullptr;
    if (!get || FAILED(get(CLSID_Motor, kIidClassFactory, reinterpret_cast<void**>(&factory)))) { puts("FALHOU: o motor não respondeu."); return 1; }
    TestOutput output;
    output.name = L"TESTE-" + std::to_wstring(GetCurrentProcessId());
    Link link;
    if (!link.open(output.name)) { puts("FALHOU: sem memória compartilhada."); return 1; }
    struct { UINT32 size; CLSID clsid; IPropertyStore* endpoint; void* rest[8]; } start{sizeof start, CLSID_Motor, &output, {}};
    static_assert(offsetof(decltype(start), endpoint) == 24);
    double worst = 0;
    int runs = 0;
    for (DWORD rate : {44100u, 48000u, 96000u}) {
        TestFormat format(rate, 2);
        const UINT32 block = rate / 100;
        std::vector<float> buffer(block * 2);
        IAudioProcessingObject* apo = nullptr;
        IAudioProcessingObjectConfiguration* config = nullptr;
        IAudioProcessingObjectRT* rt = nullptr;
        IAudioMediaType* supported = nullptr;
        ApoConnectionDescriptor d{0, reinterpret_cast<UINT_PTR>(buffer.data()), block, &format, 0};
        ApoConnectionDescriptor* pd = &d;
        if (FAILED(factory->CreateInstance(nullptr, kIidApo, reinterpret_cast<void**>(&apo))) || FAILED(apo->QueryInterface(kIidApoConfig, reinterpret_cast<void**>(&config))) ||
            FAILED(apo->QueryInterface(kIidApoRt, reinterpret_cast<void**>(&rt))) || FAILED(apo->Initialize(sizeof start, reinterpret_cast<BYTE*>(&start))) ||
            apo->IsInputFormatSupported(nullptr, &format, &supported) != S_OK || FAILED(config->LockForProcess(1, &pd, 1, &pd))) { puts("FALHOU: o motor recusou a preparação."); return 1; }
        // the presets change while the engine plays, as they will in the app
        for (const auto& preset : afino::factoryPresets()) {
            const afino::Settings s = afino::build(preset.bands, {});
            link->settings.write(s);
            for (double hz : {30.0, 105.0, 1000.0, 8000.0}) {
                double re = 0, im = 0;
                const UINT32 total = block * 40;
                for (UINT32 at = 0; at < total; at += block) {
                    for (UINT32 i = 0; i < block; ++i) buffer[i * 2] = buffer[i * 2 + 1] = static_cast<float>(0.25 * std::sin(2 * 3.14159265358979323846 * hz * (at + i) / rate));
                    ApoConnectionProperty p{reinterpret_cast<UINT_PTR>(buffer.data()), block, kBufferValid, 0};
                    ApoConnectionProperty* pp = &p;
                    rt->APOProcess(1, &pp, 1, &pp);
                    if (at >= total / 2)
                        for (UINT32 i = 0; i < block; ++i) {
                            const double w = 2 * 3.14159265358979323846 * hz * (at + i) / rate;
                            re += buffer[i * 2 + 1] * std::cos(w);
                            im += buffer[i * 2 + 1] * std::sin(w);
                        }
                }
                const double error = std::fabs(20 * std::log10(2 * std::sqrt(re * re + im * im) / (total / 2.0) / 0.25) - expectedDb(s, hz, rate));
                if (!(error <= worst)) worst = error;
                ++runs;
            }
        }
        config->UnlockForProcess();
        rt->Release(); config->Release(); apo->Release();
    }
    const bool ok = worst < 0.1;
    printf("%s: 17 presets, %d medidas, maior erro de %.3f dB (limite 0,1).\nNada foi instalado.\n", ok ? "PASSOU" : "FALHOU", runs, worst);
    return ok ? 0 : 1;
}

// ---- the output that has the engine
wstring installedOutput(int* stage = nullptr) {
    Key state;
    if (!state.read(kState)) return L"";
    for (DWORD i = 0;; ++i) {
        wchar_t name[256];
        DWORD n = 256, type = 0;
        if (RegEnumValueW(state.h, i, name, &n, nullptr, &type, nullptr, nullptr) != ERROR_SUCCESS) return L"";
        DWORD flags = 0;
        if (name[0] == L'{' && state.number(name, flags)) {
            if (stage) *stage = flags >> 8;
            return name;
        }
    }
}

// one door to the engine, whether or not windows told it which output it is on
struct Remote {
    wstring output = upper(installedOutput());
    Link own, general;
    bool open() { return !output.empty() && own.open(output) && general.open(L"GERAL"); }
    Shared* active() const { return own->version || !general->version ? own.get() : general.get(); }
    bool send(const afino::Settings& s) {
        Key state;
        if (state.write(kState) != ERROR_SUCCESS) return false;
        std::vector<BYTE> bytes(sizeof s);
        memcpy(bytes.data(), &s, sizeof s);
        const bool ok = state.setRaw(L"Ajuste " + output, REG_BINARY, bytes) == ERROR_SUCCESS && state.setRaw(L"Ajuste GERAL", REG_BINARY, bytes) == ERROR_SUCCESS;
        own->settings.write(s);
        general->settings.write(s);
        return ok;
    }
};

// ---- memory, processor and proof
double audioMemory(HANDLE p) {
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    return GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m) ? m.PrivateUsage / 1048576.0 : 0;
}

int measure(int seconds) {
    enablePrivilege(L"SeDebugPrivilege");
    const DWORD pid = audioProcess();
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid) : nullptr;
    if (!p) { puts("Toque uma música antes de medir."); return 1; }
    const auto cpu = [&] {
        FILETIME a, b, k, u;
        GetProcessTimes(p, &a, &b, &k, &u);
        const auto n = [](FILETIME t) { return (static_cast<ULONGLONG>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        return n(k) + n(u);
    };
    Remote remote;
    Shared* s = remote.open() ? remote.active() : nullptr;
    LARGE_INTEGER frequency, t0, t1;
    QueryPerformanceFrequency(&frequency);
    const uint64_t frames0 = s ? s->frames.load() : 0, busy0 = s ? s->busyTicks.load() : 0;
    const double in0 = s ? s->inputEnergy.load() : 0, out0 = s ? s->outputEnergy.load() : 0, memory0 = audioMemory(p);
    if (s) s->slowestMicros = 0;
    printf("Medindo por %d segundos. Deixe o som tocando.\n", seconds);
    const ULONGLONG cpu0 = cpu();
    QueryPerformanceCounter(&t0);
    double highest = memory0;
    DWORD exitCode = STILL_ACTIVE;
    for (int i = 0; i < seconds && exitCode == STILL_ACTIVE; ++i) {
        Sleep(1000);
        highest = std::fmax(highest, audioMemory(p));
        GetExitCodeProcess(p, &exitCode);
        if (seconds > 30) printf("\r%d de %d s ", i + 1, seconds);
    }
    if (seconds > 30) printf("\r                  \r");
    QueryPerformanceCounter(&t1);
    const double elapsed = static_cast<double>(t1.QuadPart - t0.QuadPart) / frequency.QuadPart;
    if (exitCode != STILL_ACTIVE) puts("ATENÇÃO: o serviço de som reiniciou no meio da medida.");
    printf("Memória do audiodg: %.1f MB no início, %.1f MB no fim, %.1f MB no máximo\n", memory0, audioMemory(p), highest);
    printf("Processador do audiodg: %.2f%% de um núcleo\n", (cpu() - cpu0) / (elapsed * 1e7) * 100);
    CloseHandle(p);
    if (!s) { puts("O motor não está instalado."); return 0; }
    printf("Motor: DLL %s, criado %u, preparado %u, recusado %u\n", engineLoaded(audioProcess()) == 1 ? "carregada" : "não encontrada", s->created.load(), s->prepared.load(), s->refused.load());
    if (s->refused) printf("Último formato recusado: tipo %u, %u bits\n", s->refusedTag.load(), s->refusedBits.load());
    if (!s->rate) { puts("Nenhum som passou pelo motor ainda."); return 1; }
    printf("Formato: %u Hz, %u canais, saída %s\n", s->rate.load(), s->channels.load(), s == remote.own.get() ? "reconhecida" : "não reconhecida");
    printf("Som que passou pelo motor: %.1f s de %.1f s\n", static_cast<double>(s->frames - frames0) / s->rate, elapsed);
    printf("Só o motor: %.3f%% de um núcleo, bloco mais lento de %.2f ms\n", static_cast<double>(s->busyTicks - busy0) / frequency.QuadPart / elapsed * 100, s->slowestMicros / 1000.0);
    const double in = s->inputEnergy - in0, out = s->outputEnergy - out0;
    if (in > 0 && out > 0) printf("Mudança de volume feita pelo motor: %+.1f dB\n", 10 * std::log10(out / in));
    if (s->lowestGainMilli && s->lowestGainMilli < 1000) printf("Limitador: segurou até %.1f dB\n", 20 * std::log10(s->lowestGainMilli / 1000.0));
    return 0;
}

int showState() {
    int stage = 0;
    const wstring guid = installedOutput(&stage);
    if (guid.empty()) { puts("O motor não está instalado."); return 1; }
    const int r = measure(5);
    for (const auto& o : outputs()) if (sameText(o.guid, guid)) printf("Saída: %s%s, etapa \"%s\"\n", utf8(o.name).c_str(), o.isDefault ? " (padrão)" : "", stageText(stage));
    Key k;
    if (k.read(fxPath(guid)))
        for (int n = 1; n <= 20; ++n)
            for (const auto& t : k.texts(fx(n))) printf("  %d: %s%s\n", n, utf8(t).c_str(), sameText(t, kClsidText) ? "  <- motor" : "");
    return r;
}

// ---- listening
int listen() {
    Remote remote;
    if (!remote.open()) { puts("O motor não está instalado. Use antes: afino instalar NUMERO"); return 1; }
    const auto& presets = afino::factoryPresets();
    const int count = static_cast<int>(presets.size());
    int chosen = 0;
    afino::Mix mix;
    bool on = true;
    puts("Deixe a música tocando.\n\n"
         "  cima e baixo         troca o preset\n"
         "  esquerda e direita   força do preset\n"
         "  1 2   graves    3 4   médios    5 6   agudos\n"
         "  0                    volta força e tom ao normal\n"
         "  ENTER                liga e desliga, para comparar\n"
         "  S                    sai\n");
    for (;;) {
        const afino::Settings s = afino::build(presets[chosen].bands, mix, on);
        if (!remote.send(s)) { puts("\nNão consegui guardar o ajuste."); return 1; }
        const uint64_t before = remote.active()->frames;
        printf("\r\x1b[K%2d. %s (%s)  força %.0f%%  graves %+.0f  médios %+.0f  agudos %+.0f  volume %.1f dB  %s", chosen + 1, presets[chosen].name, presets[chosen].use, mix.strength, mix.bass, mix.mid,
               mix.treble, s.preDb, on ? "LIGADO" : "DESLIGADO");
        fflush(stdout);
        Sleep(150);
        if (remote.active()->frames == before) printf("  [sem som no motor]");
        fflush(stdout);
        const auto step = [](float& v, float by, float low, float high) { v = std::fmin(high, std::fmax(low, v + by)); };
        const int key = _getwch();
        if (key == 0 || key == 0xE0) {
            const int arrow = _getwch();
            if (arrow == 72) chosen = (chosen + count - 1) % count;
            if (arrow == 80) chosen = (chosen + 1) % count;
            if (arrow == 75) step(mix.strength, -10, 0, 100);
            if (arrow == 77) step(mix.strength, 10, 0, 100);
        } else if (key == L'\r') on = !on;
        else if (key == L'1') step(mix.bass, -1, -12, 12);
        else if (key == L'2') step(mix.bass, 1, -12, 12);
        else if (key == L'3') step(mix.mid, -1, -12, 12);
        else if (key == L'4') step(mix.mid, 1, -12, 12);
        else if (key == L'5') step(mix.treble, -1, -12, 12);
        else if (key == L'6') step(mix.treble, 1, -12, 12);
        else if (key == L'0') mix = {};
        else if (key == L's' || key == L'S' || key == 3 || key == 27) break;
    }
    puts("\n\nO ajuste continua valendo.");
    return 0;
}

int importFile(const wchar_t* path) {
    Remote remote;
    if (!remote.open()) { puts("O motor não está instalado. Use antes: afino instalar NUMERO"); return 1; }
    FILE* f = _wfopen(path, L"rb");
    if (!f) { puts("Não achei esse arquivo."); return 1; }
    std::string text(65536, 0);
    text.resize(fread(text.data(), 1, text.size(), f));
    fclose(f);
    const afino::Imported r = afino::parseText(text);
    if (r.bands.empty()) { puts("Não achei nenhum filtro que eu entenda nesse arquivo."); return 1; }
    afino::Settings s = afino::build(r.bands, {});
    // the lower of the two volumes is the safe one
    if (r.hasPre) s.preDb = std::fmin(s.preDb, r.preDb);
    if (!remote.send(s)) { puts("Não consegui guardar o ajuste."); return 1; }
    printf("Aplicado: %zu filtros, volume %.1f dB.\n", r.bands.size(), s.preDb);
    if (r.skipped) printf("Linhas que não usei: %d\n", r.skipped);
    return 0;
}

// ---- picture of everything the prototype touches, to compare before and after
void dump(FILE* f, const wstring& path, int depth) {
    Key k;
    if (!k.read(path)) { fprintf(f, "[%s] não existe\n", utf8(path).c_str()); return; }
    fprintf(f, "[%s]\n", utf8(path).c_str());
    std::vector<wchar_t> name(16384);
    for (DWORD i = 0;; ++i) {
        DWORD n = static_cast<DWORD>(name.size());
        if (RegEnumValueW(k.h, i, name.data(), &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        // windows writes the time here whenever the sound service starts
        if (sameText(name.data(), L"{c4f6b0fa-fd32-4c99-8050-8f8a193a7e48},3")) continue;
        DWORD type = 0;
        std::vector<BYTE> d;
        k.value(name.data(), type, d);
        fprintf(f, "%s = %lu:", utf8(name.data()).c_str(), type);
        for (BYTE b : d) fprintf(f, "%02x", b);
        fputc('\n', f);
    }
    if (depth) for (const auto& c : k.children()) dump(f, path + L"\\" + c, depth - 1);
}
int snapshot(const wchar_t* file) {
    FILE* f = _wfopen(file, L"wb");
    if (!f) { puts("Não consegui criar o arquivo."); return 1; }
    dump(f, kAudio, 0);
    dump(f, kClassKey, 2);
    dump(f, kApoKey, 1);
    dump(f, kState, 1);
    Key root;
    if (root.read(kRender)) for (const auto& g : root.children()) dump(f, fxPath(g), 2);
    fprintf(f, "pasta: %s\n", GetFileAttributesW(installFolder().c_str()) == INVALID_FILE_ATTRIBUTES ? "não existe" : "existe");
    fclose(f);
    puts("Foto salva.");
    return 0;
}

int help() {
    puts("Motor do Afino, versão de teste 3\n\n"
         "  afino testar              confere os presets, sem instalar nada\n"
         "  afino listar              mostra as saídas de som\n"
         "  afino foto ARQUIVO        guarda o estado atual, para comparar depois\n\n"
         "Como administrador:\n"
         "  afino instalar NUMERO     coloca o motor numa saída\n"
         "  afino ouvir               troca presets e ajustes com a música tocando\n"
         "  afino importar ARQUIVO    usa um texto do Equalizer APO ou do AutoEq\n"
         "  afino estado              mostra se o Windows está usando o motor\n"
         "  afino medir [SEGUNDOS]    memória, processador e tempo do motor\n"
         "  afino remover             tira tudo");
    return 0;
}

}  // namespace

namespace {

int run(int argc, wchar_t** argv) {
    const wstring cmd = argc > 1 ? argv[1] : L"";
    if (cmd == L"testar") return test();
    if (cmd == L"listar") return list();
    if (cmd == L"foto" && argc > 2) return snapshot(argv[2]);
    bool known = false;
    for (const wchar_t* c : {L"instalar", L"ouvir", L"importar", L"estado", L"medir", L"remover"}) known = known || cmd == c;
    if (!known || (cmd == L"importar" && argc < 3)) return help();
    if (!isAdmin()) { puts("Abra o terminal como administrador e tente de novo."); return 1; }
    if (cmd == L"ouvir") return listen();
    if (cmd == L"importar") return importFile(argv[2]);
    if (cmd == L"estado") return showState();
    if (cmd == L"medir") {
        const int seconds = argc > 2 ? _wtoi(argv[2]) : 60;
        return measure(seconds >= 5 && seconds <= 7200 ? seconds : 60);
    }
    if (!enablePrivilege(L"SeBackupPrivilege") || !enablePrivilege(L"SeRestorePrivilege")) { puts("Sem as permissões necessárias. Nada foi alterado."); return 1; }
    return cmd == L"remover" ? removeAll() : install(argc > 2 ? _wtoi(argv[2]) : 0);
}

}  // namespace

extern "C" int wmain(int argc, wchar_t** argv) {
    const UINT before = GetConsoleOutputCP();
    SetConsoleOutputCP(CP_UTF8);
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    const bool console = GetConsoleMode(out, &mode);
    if (console) SetConsoleMode(out, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const int r = run(argc, argv);
    fflush(stdout);
    if (console) SetConsoleMode(out, mode);
    SetConsoleOutputCP(before);
    return r;
}
