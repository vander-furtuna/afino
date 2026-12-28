// command line tool for the engine prototype: test, install, measure and remove
#include "apo.h"
#include "filtros.h"
#include "prova.h"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <conio.h>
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
constexpr wchar_t kState[] = L"SOFTWARE\\EqualizadorPrototipo";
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

bool sameText(const wstring& a, const wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) == 0; }
bool contains(const std::vector<wstring>& list, const wstring& s) {
    for (const auto& x : list) if (sameText(x, s)) return true;
    return false;
}

wstring installFolder() {
    wchar_t p[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"ProgramW6432", p, MAX_PATH);
    return (n && n < MAX_PATH ? wstring(p) : wstring(L"C:\\Program Files")) + L"\\EqualizadorPrototipo";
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
        case Slot::OldEffects: return "nao mexer: usa efeitos antigos do fabricante, que sairiam";
        case Slot::Busy: return "nao mexer: o fabricante ja usa todas as etapas";
        default: return "motor instalado aqui";
    }
}

int list() {
    const auto all = outputs();
    if (all.empty()) { puts("Nenhuma saida de som ativa."); return 1; }
    for (size_t i = 0; i < all.size(); ++i) {
        printf("%zu. %s%s\n   %s\n", i + 1, utf8(all[i].name).c_str(), all[i].isDefault ? "  (padrao)" : "", slotText(bestSlot(all[i].guid)));
        Key k;
        DWORD v = 0;
        if (k.read(fxPath(all[i].guid)) && k.number(kSysFxOff, v) && v) puts("   Atencao: os aprimoramentos de audio desta saida estao desligados no Windows.");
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
    if (!ok) puts("Nao consegui soltar o motor de todas as saidas.");
    Key state;
    DWORD before = 0;
    if (state.read(kState) && state.number(L"ProtecaoAntes", before) && before != 1) {
        if (anotherEffectNeedsSwitch()) {
            puts("O Equalizer APO tambem usa a chave DisableProtectedAudioDG, entao ela ficou ligada.");
        } else {
            Key audio;
            LSTATUS e = audio.write(kAudio);
            if (e == ERROR_SUCCESS) e = before == 2 ? RegDeleteValueW(audio.h, kProtected) : audio.setNumber(kProtected, before);
            if (e != ERROR_SUCCESS && e != ERROR_FILE_NOT_FOUND) { ok = false; puts("Nao consegui religar a protecao de audio do Windows."); }
        }
    }
    state.close();
    const LSTATUS a = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kClassKey.c_str()), b = RegDeleteTreeW(HKEY_LOCAL_MACHINE, kApoKey.c_str());
    if ((a != ERROR_SUCCESS && a != ERROR_FILE_NOT_FOUND) || (b != ERROR_SUCCESS && b != ERROR_FILE_NOT_FOUND)) { ok = false; puts("Nao consegui apagar o registro do efeito."); }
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
    const struct { const wchar_t* name; DWORD v; } numbers[] = {{L"MajorVersion", 0}, {L"MinorVersion", 2}, {L"Flags", 15}, {L"MinInputConnections", 1}, {L"MaxInputConnections", 1},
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

const char* stageText(int stage) { return stage == 7 ? "final da saida" : stage == 6 ? "mistura dos programas" : "cada programa"; }

int install(int number) {
    const auto all = outputs();
    if (number < 1 || number > static_cast<int>(all.size())) { puts("Escolha um numero da lista. Veja com: prototipo listar"); return 1; }
    Key existing;
    if (existing.read(kState)) { puts("O prototipo ja esta instalado. Remova antes com: prototipo remover"); return 1; }
    const Output& o = all[number - 1];
    const Slot best = bestSlot(o.guid);
    if (best != Slot::Single && best != Slot::List) { printf("%s: %s\n", utf8(o.name).c_str(), slotText(best)); return 1; }
    printf("Saida: %s\n\nIsto vai:\n - parar o som algumas vezes, por ate um minuto no total\n - desligar uma protecao de audio do Windows (DisableProtectedAudioDG)\n   Programas com som protegido podem ficar sem som ate voce remover\n - colocar o motor nesta saida e conferir se o Windows usa ele\n - deixar o som abafado, sem agudos e um pouco mais baixo\n\nPara desfazer tudo: prototipo remover\n\nDigite SIM para continuar: ", utf8(o.name).c_str());
    char answer[16] = {};
    if (!fgets(answer, sizeof answer, stdin) || (strcmp(answer, "SIM\n") && strcmp(answer, "SIM\r\n"))) { puts("Nada foi alterado."); return 1; }

    AudioServices services;
    if (!services.stop()) {
        services.start();
        puts("Nao consegui parar o servico de som. Nada foi alterado.");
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
    ProofLink link;
    link.open(true);
    const Proof* proof = link.get();
    int working = 0;
    for (int stage : kStages) {
        if (!ok || working) break;
        const Slot slot = findSlot(o.guid, stage);
        if (slot != Slot::Single && slot != Slot::List) { printf("\nEtapa \"%s\": ocupada pelo fabricante\n", stageText(stage)); continue; }
        printf("\nEtapa \"%s\": ", stageText(stage));
        fflush(stdout);
        const UINT64 frames = proof ? proof->frames.load() : 0;
        const UINT32 created = proof ? proof->created.load() : 0, prepared = proof ? proof->prepared.load() : 0, refused = proof ? proof->refused.load() : 0;
        ok = attach(o.guid, slot, stage) && services.start();
        if (!ok) { puts("falhou ao configurar"); break; }
        bool played = false;
        for (int i = 0; i < 10 && !played; ++i) {
            Sleep(1000);
            played = playSilence(o.guid);
        }
        const DWORD pid = audioProcess();
        const int loaded = pid ? engineLoaded(pid) : -1;
        const bool used = proof ? proof->frames != frames : loaded == 1;
        printf("%s\n", used ? "o Windows usou o motor" : "o Windows nao usou o motor");
        printf("  som de teste: %s, DLL no audiodg: %s", played ? "tocou" : "nao tocou", loaded == 1 ? "sim" : loaded == 0 ? "nao" : "nao deu para ver");
        if (proof) printf(", criado: %u, preparado: %u, recusado: %u", proof->created - created, proof->prepared - prepared, proof->refused - refused);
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
        puts(clean ? "Tudo voltou ao que era." : "Rode: prototipo remover");
        if (!back) puts("O servico de som nao voltou. Reinicie o computador.");
        return 1;
    }
    puts("\nInstalado. Toque uma musica: o som deve ficar abafado, sem agudos.\nPara ligar e desligar o efeito: prototipo comparar");
    return 0;
}

int removeAll() {
    AudioServices services;
    if (!services.stop()) { services.start(); puts("Nao consegui parar o servico de som. Nada foi alterado."); return 1; }
    const bool ok = cleanUp();
    const bool back = services.start();
    puts(ok ? "Removido. Nenhum arquivo ou chave do prototipo ficou." : "A remocao ficou incompleta. Rode o mesmo comando de novo.");
    if (!back) puts("O servico de som nao voltou sozinho. Reinicie o computador.");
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

double expectedDb(double rate, double hz) {
    double db = 20 * std::log10(motor::Muffler::kGain);
    for (double q : {motor::Muffler::kQ1, motor::Muffler::kQ2}) {
        const motor::Coefficients k = motor::lowPass(rate, motor::Muffler::kHz, q);
        const double w = 2 * 3.14159265358979323846 * hz / rate;
        const auto mag = [&](double a, double b, double c) {
            const double re = a + b * std::cos(w) + c * std::cos(2 * w), im = b * std::sin(w) + c * std::sin(2 * w);
            return re * re + im * im;
        };
        db += 10 * std::log10(mag(k.b0, k.b1, k.b2) / mag(1, k.a1, k.a2));
    }
    return db;
}

int test() {
    HMODULE dll = LoadLibraryW((toolFolder() + L"\\motor.dll").c_str());
    if (!dll) { puts("FALHOU: motor.dll nao abriu. Ela precisa estar na mesma pasta."); return 1; }
    using Get = HRESULT(STDMETHODCALLTYPE*)(REFCLSID, REFIID, void**);
    auto get = reinterpret_cast<Get>(reinterpret_cast<void*>(GetProcAddress(dll, "DllGetClassObject")));
    IClassFactory* factory = nullptr;
    if (!get || FAILED(get(CLSID_Motor, kIidClassFactory, reinterpret_cast<void**>(&factory)))) { puts("FALHOU: o motor nao respondeu."); return 1; }
    double worst = 0;
    int runs = 0;
    for (DWORD rate : {44100u, 48000u, 96000u, 192000u}) {
        for (WORD channels : {WORD{1}, WORD{2}, WORD{6}, WORD{8}}) {
            for (double hz : {20.0, 50.0, 105.0, 300.0, 500.0, 1000.0, 2000.0}) {
                IAudioProcessingObject* apo = nullptr;
                IAudioProcessingObjectConfiguration* config = nullptr;
                IAudioProcessingObjectRT* rt = nullptr;
                IAudioSystemEffects* effects = nullptr;
                IAudioMediaType* supported = nullptr;
                TestFormat format(rate, channels);
                if (FAILED(factory->CreateInstance(nullptr, kIidApo, reinterpret_cast<void**>(&apo))) || FAILED(apo->QueryInterface(kIidApoConfig, reinterpret_cast<void**>(&config))) ||
                    FAILED(apo->QueryInterface(kIidApoRt, reinterpret_cast<void**>(&rt))) || FAILED(apo->QueryInterface(kIidEffects, reinterpret_cast<void**>(&effects))) ||
                    FAILED(apo->Initialize(0, nullptr)) || apo->IsInputFormatSupported(nullptr, &format, &supported) != S_OK) { puts("FALHOU: o motor recusou a preparacao."); return 1; }
                const UINT32 block = rate / 100, total = rate;
                std::vector<float> buffer(block * channels);
                ApoConnectionDescriptor d{0, reinterpret_cast<UINT_PTR>(buffer.data()), block, &format, 0};
                ApoConnectionDescriptor* pd = &d;
                if (FAILED(config->LockForProcess(1, &pd, 1, &pd))) { puts("FALHOU: o motor recusou o formato."); return 1; }
                double re = 0, im = 0;
                for (UINT32 at = 0; at < total; at += block) {
                    for (UINT32 i = 0; i < block; ++i)
                        for (WORD c = 0; c < channels; ++c) buffer[i * channels + c] = static_cast<float>(0.5 * std::sin(2 * 3.14159265358979323846 * hz * (at + i) / rate));
                    ApoConnectionProperty p{reinterpret_cast<UINT_PTR>(buffer.data()), block, kBufferValid, 0};
                    ApoConnectionProperty* pp = &p;
                    rt->APOProcess(1, &pp, 1, &pp);
                    if (at >= total / 2)
                        for (UINT32 i = 0; i < block; ++i) {
                            const double w = 2 * 3.14159265358979323846 * hz * (at + i) / rate, v = buffer[i * channels + channels - 1];
                            re += v * std::cos(w);
                            im += v * std::sin(w);
                        }
                }
                const double level = 20 * std::log10(2 * std::sqrt(re * re + im * im) / (total / 2.0) / 0.5);
                const double error = std::fabs(level - expectedDb(rate, hz));
                if (!(error <= worst)) worst = error;
                ++runs;
                config->UnlockForProcess();
                effects->Release(); rt->Release(); config->Release(); apo->Release();
            }
        }
    }
    const bool ok = worst < 0.1;
    printf("%s: %d combinacoes, maior erro de %.3f dB (limite 0,1).\nNada foi instalado.\n", ok ? "PASSOU" : "FALHOU", runs, worst);
    return ok ? 0 : 1;
}

// ---- memory, processor and proof
int measure(int seconds) {
    enablePrivilege(L"SeDebugPrivilege");
    const DWORD pid = audioProcess();
    HANDLE p = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid) : nullptr;
    if (!p && pid) p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!p) { puts("Toque uma musica antes de medir."); return 1; }
    const auto cpu = [&] {
        FILETIME a, b, k, u;
        GetProcessTimes(p, &a, &b, &k, &u);
        const auto n = [](FILETIME t) { return (static_cast<ULONGLONG>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        return n(k) + n(u);
    };
    ProofLink link;
    link.open(true);
    const Proof* proof = link.get();
    const UINT64 frames0 = proof ? proof->frames.load() : 0;
    const double in0 = proof ? proof->inputEnergy.load() : 0, out0 = proof ? proof->outputEnergy.load() : 0;
    printf("Medindo por %d segundos, com a musica tocando...\n", seconds);
    const ULONGLONG start = cpu();
    Sleep(seconds * 1000);
    const ULONGLONG used = cpu() - start;
    PROCESS_MEMORY_COUNTERS_EX m{};
    m.cb = sizeof m;
    if (GetProcessMemoryInfo(p, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&m), sizeof m)) printf("Memoria privada do audiodg: %.1f MB\n", m.PrivateUsage / 1048576.0);
    else puts("O Windows nao deixou ler a memoria do audiodg.");
    printf("Processador: %.2f%% de um nucleo\n", used / (seconds * 1e7) * 100);
    CloseHandle(p);
    const int loaded = engineLoaded(pid);
    printf("DLL no audiodg: %s\n", loaded == 1 ? "sim" : loaded == 0 ? "nao" : "nao deu para ver");
    if (!proof) { puts("Nao consegui abrir a contagem do motor."); return 1; }
    printf("Motor criado %u vezes, preparado %u, recusado %u\n", proof->created.load(), proof->prepared.load(), proof->refused.load());
    if (proof->refused) printf("Ultimo formato recusado: tipo %u, %u bits\n", proof->refusedTag.load(), proof->refusedBits.load());
    if (proof->rate) {
        printf("Formato: %u Hz, %u canais\n", proof->rate.load(), proof->channels.load());
        printf("Som que passou pelo motor: %.1f s de %d s\n", static_cast<double>(proof->frames - frames0) / proof->rate, seconds);
        const double in = proof->inputEnergy - in0, out = proof->outputEnergy - out0;
        if (in > 0 && out > 0) printf("Mudanca de volume feita pelo motor: %+.1f dB\n", 10 * std::log10(out / in));
    }
    return 0;
}

int compare() {
    ProofLink link;
    if (!link.open(true)) { puts("Nao consegui falar com o motor."); return 1; }
    Proof* proof = link.get();
    puts("Deixe a musica tocando.\nENTER troca entre abafado e original. S sai.\n");
    for (;;) {
        const UINT64 before = proof->frames;
        Sleep(400);
        printf("Agora: %s   %s\n", proof->original ? "ORIGINAL" : "ABAFADO ", proof->frames != before ? "(o motor esta recebendo som)" : "(o motor NAO esta recebendo som)");
        const int key = _getwch();
        if (key == L's' || key == L'S' || key == 3 || key == 27) break;
        if (key == L'\r') proof->original = !proof->original;
    }
    proof->original = 0;
    puts("Pronto. O efeito volta para abafado ate voce rodar: prototipo remover");
    return 0;
}

// what windows has registered for the output that got the engine
int showState() {
    const int r = measure(5);
    Key state;
    if (!state.read(kState)) { puts("O prototipo nao esta instalado."); return r; }
    for (const auto& o : outputs()) {
        DWORD flags = 0;
        if (!state.number(o.guid, flags)) continue;
        printf("Saida: %s%s, etapa \"%s\"\n", utf8(o.name).c_str(), o.isDefault ? " (padrao)" : "", stageText(flags >> 8));
        Key k;
        if (!k.read(fxPath(o.guid))) continue;
        for (int n = 1; n <= 20; ++n)
            for (const auto& t : k.texts(fx(n))) printf("  %d: %s%s\n", n, utf8(t).c_str(), sameText(t, kClsidText) ? "  <- motor" : "");
    }
    return r;
}

// ---- picture of everything the prototype touches, to compare before and after
void dump(FILE* f, const wstring& path, int depth) {
    Key k;
    if (!k.read(path)) { fprintf(f, "[%s] nao existe\n", utf8(path).c_str()); return; }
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
    if (!f) { puts("Nao consegui criar o arquivo."); return 1; }
    dump(f, kAudio, 0);
    dump(f, kClassKey, 2);
    dump(f, kApoKey, 1);
    dump(f, kState, 1);
    Key root;
    if (root.read(kRender)) for (const auto& g : root.children()) dump(f, fxPath(g), 2);
    fprintf(f, "pasta: %s\n", GetFileAttributesW(installFolder().c_str()) == INVALID_FILE_ATTRIBUTES ? "nao existe" : "existe");
    fclose(f);
    puts("Foto salva.");
    return 0;
}

int help() {
    puts("Prototipo do motor do equalizador\n\n"
         "  prototipo testar              confere os filtros, sem instalar nada\n"
         "  prototipo listar              mostra as saidas de som\n"
         "  prototipo foto ARQUIVO        guarda o estado atual, para comparar depois\n"
         "  prototipo instalar NUMERO     coloca o motor numa saida (administrador)\n"
         "  prototipo estado              mostra se o Windows esta usando o motor (administrador)\n"
         "  prototipo comparar            liga e desliga o efeito com a musica tocando (administrador)\n"
         "  prototipo medir [SEGUNDOS]    memoria e processador do servico de som (administrador)\n"
         "  prototipo remover             tira tudo (administrador)");
    return 0;
}

}  // namespace

extern "C" int wmain(int argc, wchar_t** argv) {
    SetConsoleOutputCP(CP_UTF8);
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const wstring cmd = argc > 1 ? argv[1] : L"";
    if (cmd == L"testar") return test();
    if (cmd == L"listar") return list();
    if (cmd == L"foto" && argc > 2) return snapshot(argv[2]);
    if (cmd != L"instalar" && cmd != L"medir" && cmd != L"estado" && cmd != L"comparar" && cmd != L"remover") return help();
    if (!isAdmin()) { puts("Abra o terminal como administrador e tente de novo."); return 1; }
    if (cmd == L"estado") return showState();
    if (cmd == L"comparar") return compare();
    if (cmd == L"medir") {
        const int s = argc > 2 ? _wtoi(argv[2]) : 60;
        return measure(s >= 5 && s <= 3600 ? s : 60);
    }
    if (!enablePrivilege(L"SeBackupPrivilege") || !enablePrivilege(L"SeRestorePrivilege")) { puts("Sem as permissoes necessarias. Nada foi alterado."); return 1; }
    return cmd == L"remover" ? removeAll() : install(argc > 2 ? _wtoi(argv[2]) : 0);
}
