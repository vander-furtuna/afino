// the tray icon: turns the equalizer on and off, changes presets and keeps the engine informed that the app is open
#include "visual.h"
#include "../application/devices.h"
#include "../application/preset_tiles.h"
#include "../application/simple_mode.h"
#include "../application/window_messages.h"
#include "../core/presets.h"
#include "../windows/destructive.h"
#include "../windows/windows_preferences.h"
#include "../windows/resources.h"
#include "../windows/window_link.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <windowsx.h>
#include <wtsapi32.h>
#include <memory>

namespace {

constexpr UINT kIconMessage = WM_APP + 1, kRefreshMessage = WM_APP + 2, kShowMessage = WM_APP + 3, kTellMessage = WM_APP + 4, kLevelsMessage = WM_APP + 5;
constexpr UINT_PTR kBeatTimer = 1, kRefreshTimer = 2, kSaveTimer = 3;
enum : UINT { kToggle = 1, kRepair, kStartUp, kOutputs, kUninstall, kQuit, kWindow, kShortcutFirst = 20, kPresetFirst = 100 };

struct Door { Link link; bool sent = false; };

HINSTANCE g_instance;
HWND g_main, g_panel;
HWND g_window;                                 // where the big window listens, while it is open
std::string g_told, g_devicesTold;  // g_told is empty while something still has to reach the window
UINT g_taskbarCreated;
afino::Preferences g_prefs;
Output g_output;                               // where the sound plays now
std::vector<std::pair<wstring, int>> g_installed;
std::vector<std::pair<Output, bool>> g_devices;  // the same ones as windows knows them, and whether each needs repair
std::map<wstring, std::unique_ptr<Door>> g_doors;
bool g_ready = false, g_repair = false, g_comparing = false, g_present = true, g_shortcutOk = true;
HICON g_icon;
Theme g_theme;

// the factory presets and then the ones of the person
std::optional<afino::Library> g_library;       // empty when the file could not be read, and then nothing is written over it
std::vector<afino::Preset> g_presets = afino::factoryPresets();
int g_presetsVersion = 0, g_presetsTold = -1;
bool g_unsaved = false;

const std::vector<afino::Preset>& presets() { return g_presets; }
void loadLibrary() {
    if (const auto text = readText(userFolder() + kLibraryFile)) g_library = afino::parseLibrary(*text);
    if (g_library) g_presets = g_library->all();
    ++g_presetsVersion;
}
bool keep(const afino::Library& fresh) {
    g_unsaved = !g_library || !writeText(userFolder() + kLibraryFile, afino::formatLibrary(fresh));
    if (g_unsaved) return false;
    g_library = fresh;
    g_presets = fresh.all();
    ++g_presetsVersion;
    return true;
}

int presetOf(const wstring& output) {
    const auto it = g_prefs.presets.find(utf8(upper(output)));
    if (it != g_prefs.presets.end())
        for (size_t i = 0; i < presets().size(); ++i) if (it->second == presets()[i].name) return static_cast<int>(i);
    return 0;
}

// the ones the person is changing count before the ones of the preset
std::vector<afino::Band> bandsOf(const wstring& output) {
    const afino::Draft* draft = g_prefs.draftOf(utf8(upper(output)));
    return draft ? afino::playing(*draft) : presets()[presetOf(output)].bands;
}

// ---- talking to the engine
afino::Settings settingsFor(const wstring& output) {
    afino::Settings s = afino::build(bandsOf(output), g_prefs.mixOf(utf8(upper(output))), g_prefs.plays(utf8(upper(output))), g_prefs.preGainOf(utf8(upper(output))));
    if (g_comparing && sameText(output, g_output.guid)) s = afino::originalAtSameVolume(s);
    s.owned = 1;
    return s;
}

// the engine creates the memory when the sound starts, so keep trying
void beat() {
    if (!g_present) return;
    std::vector<wstring> names{L"GERAL"};
    for (const auto& o : g_installed) names.push_back(upper(o.first));
    for (const auto& name : names) {
        auto& door = g_doors[name];
        if (!door) door = std::make_unique<Door>();
        if (!door->link.open(name, false)) continue;
        door->link->heartbeat = awakeTime();
        if (door->sent) continue;
        door->link->settings.write(settingsFor(name == L"GERAL" ? g_output.guid : name));
        door->sent = true;
    }
}

void sendAll() {
    for (auto& d : g_doors) if (d.second) d.second->sent = false;
    beat();
}

void sayGoodbye() {
    if (!g_present) return;
    for (auto& d : g_doors) {
        if (!d.second || !d.second->link.get()) continue;
        afino::Settings s;
        s.on = 0;
        s.owned = 1;
        d.second->link->settings.write(s);
    }
}

bool playsHere() { return g_prefs.plays(utf8(upper(g_output.guid))); }

std::vector<afino::Device> devicesNow() {
    std::vector<afino::Device> all;
    for (const auto& [output, repair] : g_devices) {
        const auto shape = output.form == Speakers ? afino::Device::Shape::Speakers : output.form == Headphones || output.form == Headset ? afino::Device::Shape::Headphones
            : output.form == DigitalAudioDisplayDevice ? afino::Device::Shape::Display : afino::Device::Shape::Other;
        const std::string id = utf8(upper(output.guid));
        all.push_back({id, utf8(output.name), presets()[presetOf(output.guid)].name, !g_prefs.silent.count(id), output.connected, output.isDefault, repair, shape});
    }
    afino::sortDevices(all);
    return all;
}

bool startsWithWindows();
void startWithWindows(bool yes);
void pickShortcut(Shortcut shortcut);

// ---- the big window only asks; the tray decides, saves and talks to the engine
void tellWindow(bool always = false) {
    if (!g_window) return;
    if (!IsWindow(g_window)) { g_window = nullptr; return; }
    const afino::Draft* draft = g_prefs.draftOf(utf8(upper(g_output.guid)));
    const std::string text = afino::formatStatus({playsHere(), g_ready, g_repair, g_output.guid.empty() ? "" : utf8(g_output.name), presets()[presetOf(g_output.guid)].name, g_prefs.mixOf(utf8(upper(g_output.guid))), g_comparing, g_unsaved,
        startsWithWindows(), g_prefs.shortcut, g_shortcutOk, g_prefs.on, draft ? std::optional(*draft) : std::nullopt, g_prefs.preGainOf(utf8(upper(g_output.guid)))});
    bool lost = false;
    if (g_presetsTold != g_presetsVersion) {
        lost = sendText(g_window, g_main, kLibraryText, afino::formatLibrary(g_library.value_or(afino::Library{}))) == Sent::NoAnswer;
        if (!lost) g_presetsTold = g_presetsVersion;
        always = true;
    }
    if (const std::string devices = afino::formatDevices(devicesNow()); devices != g_devicesTold) {
        if (sendText(g_window, g_main, kDevicesText, devices) == Sent::NoAnswer) lost = true;
        else g_devicesTold = devices;
        always = true;
    }
    if (!always && text == g_told) return;
    g_told = sendText(g_window, g_main, kStatusText, text) == Sent::Accepted && !lost ? text : "";
}

// the window asks many times a second while the meters are on the screen
void tellLevels() {
    static ULONGLONG last = 0;
    afino::Levels levels;
    const auto own = g_doors.find(upper(g_output.guid)), general = g_doors.find(L"GERAL");
    Shared* s = nullptr;
    // the general one is for when windows does not say to the engine which output it is in
    for (const auto& door : {own, general}) if (!s && door != g_doors.end() && door->second->link.get() && door->second->link->version) s = door->second->link.get();
    if (s) {
        levels = {afino::peakToDb(s->peakLeft.exchange(0)), afino::peakToDb(s->peakRight.exchange(0)), -afino::peakToDb(1 - s->held.exchange(0))};
        if (GetTickCount64() - last > 1000) levels = {};  // the highest since who knows when
    }
    last = GetTickCount64();
    if (g_window) sendText(g_window, g_main, kLevelsText, afino::formatLevels(levels));
}

// ---- which output is playing
struct Watcher final : IMMNotificationClient {
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        static const GUID mine = {0x7991EEC9, 0x7E89, 0x4D85, {0x83, 0x90, 0x6C, 0x70, 0x3C, 0xEC, 0x60, 0xC0}}, unknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
        const bool ok = !memcmp(&iid, &mine, sizeof iid) || !memcmp(&iid, &unknown, sizeof iid);
        *out = ok ? this : nullptr;
        return ok ? S_OK : E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT changed() { PostMessageW(g_main, kRefreshMessage, 0, 0); return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override { return changed(); }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return changed(); }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return changed(); }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override { return flow == eRender && role == eMultimedia ? changed() : S_OK; }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

    IMMDeviceEnumerator* source = nullptr;
    void stop() {
        if (!source) return;
        source->UnregisterEndpointNotificationCallback(this);
        source->Release();
        source = nullptr;
    }
    // asked again now and then, because the audio service may have restarted
    void start() {
        stop();
        if (SUCCEEDED(CoCreateInstance(kEnumeratorClass, nullptr, CLSCTX_ALL, kEnumeratorIid, reinterpret_cast<void**>(&source)))) source->RegisterEndpointNotificationCallback(this);
    }
} g_watcher;

void showIcon(bool fresh);

void refresh() {
    g_watcher.start();
    const wstring before = g_output.guid;
    g_output = {};
    const auto all = outputs(DEVICE_STATEMASK_ALL);
    for (const auto& o : all) if (o.isDefault) g_output = o;
    g_devices.clear();
    g_installed = installedOutputs();
    g_ready = g_repair = false;
    for (const auto& o : g_installed) {
        g_ready = g_ready || sameText(o.first, g_output.guid);
        const bool lost = needsRepair(o.first, o.second);
        g_repair = g_repair || lost;
        for (const auto& output : all) if (sameText(output.guid, o.first)) g_devices.emplace_back(output, lost);
    }
    if (sameText(before, g_output.guid)) beat();
    else sendAll();
    showIcon(false);
    tellWindow();
    if (g_panel) InvalidateRect(g_panel, nullptr, FALSE);
}

// ---- tray icon
IconState iconState() { return g_repair ? IconState::Repair : playsHere() && g_ready ? IconState::On : IconState::Off; }

wstring stateText() {
    if (g_output.guid.empty()) return L"Nenhuma saída de som";
    if (g_repair) return L"Uma saída precisa de reparo";
    if (!g_ready) return L"Fora desta saída de som";
    return playsHere() ? L"Ligado" : g_prefs.on ? L"Desligado nesta saída" : L"Desligado";
}

int smallIconSize() {
    const HWND bar = FindWindowW(L"Shell_TrayWnd", nullptr);
    const UINT dpi = bar ? GetDpiForWindow(bar) : GetDpiForSystem();
    return GetSystemMetricsForDpi(SM_CXSMICON, dpi ? dpi : 96);
}

void showIcon(bool fresh) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof n;
    n.hWnd = g_main;
    n.uID = 1;
    n.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    n.uCallbackMessage = kIconMessage;
    const HICON old = g_icon;
    n.hIcon = g_icon = trayIcon(iconState(), smallIconSize());
    wstring tip = L"Afino: " + stateText();
    if (g_ready && playsHere() && !g_repair) tip += L", " + wide(presets()[presetOf(g_output.guid)].name);
    lstrcpynW(n.szTip, tip.c_str(), ARRAYSIZE(n.szTip));
    if (fresh || !Shell_NotifyIconW(NIM_MODIFY, &n)) {
        Shell_NotifyIconW(NIM_ADD, &n);
        n.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &n);
    }
    if (old) DestroyIcon(old);
}

// ---- what the person can do
void changed() {
    savePreferences(g_prefs);
    sendAll();
    showIcon(false);
    tellWindow();
    if (g_panel) InvalidateRect(g_panel, nullptr, FALSE);
}
void toggle() { g_prefs.toggle(utf8(upper(g_output.guid))); changed(); }
void choose(int preset) {
    if (g_output.guid.empty()) return;
    g_prefs.choose(utf8(upper(g_output.guid)), presets()[preset].name);
    changed();
}
// a slider moves many times in a row: the sound follows at once and the file waits for it to stop
void changedAgain() {
    sendAll();
    SetTimer(g_main, kSaveTimer, 500, nullptr);
    if (g_panel) InvalidateRect(g_panel, nullptr, FALSE);
}
void change(const afino::Mix& mix) {
    if (g_output.guid.empty()) return;
    const bool wasOn = playsHere();
    g_prefs.adjust(utf8(upper(g_output.guid)), mix);
    if (!wasOn) return changed();
    changedAgain();
}
// a point of the curve moves as many times as a slider
void edit(const std::string& preset, const afino::Mix& mix, const std::optional<afino::Draft>& draft, const std::optional<float>& preGain) {
    if (g_output.guid.empty() || !afino::presetNamed(preset, presets())) return;
    const bool seen = !playsHere() || presets()[presetOf(g_output.guid)].name != preset;  // the icon speaks about these two
    g_prefs.edit(utf8(upper(g_output.guid)), preset, mix, draft, preGain);
    if (seen) return changed();
    changedAgain();
}
void saveNow() {
    if (KillTimer(g_main, kSaveTimer)) savePreferences(g_prefs);
}
void compare(bool now) {
    if (g_comparing == now) return;
    g_comparing = now;
    sendAll();
    tellWindow();
    if (g_panel) InvalidateRect(g_panel, nullptr, FALSE);
}
// ---- the presets of the person
void savePreset(const std::string& wanted) {
    if (g_output.guid.empty()) return;
    const std::string output = utf8(upper(g_output.guid)), name = afino::cleanName(wanted);
    afino::Library fresh = g_library.value_or(afino::Library{});
    const std::string before = fresh.find(name) ? fresh.find(name)->name : name;
    if (!fresh.save(name, afino::frozen(bandsOf(g_output.guid), g_prefs.mixOf(output))) || !keep(fresh)) return;
    g_prefs.renamed(before, name);
    g_prefs.saved(output, name);
    changed();
}
void renamePreset(const std::string& now, const std::string& wanted) {
    afino::Library fresh = g_library.value_or(afino::Library{});
    if (!fresh.rename(now, wanted) || !keep(fresh)) return;
    g_prefs.renamed(now, afino::cleanName(wanted));
    changed();
}
// the sound stays as it is
void duplicatePreset(const std::string& from, const std::string& wanted) {
    afino::Library fresh = g_library.value_or(afino::Library{});
    if (!fresh.duplicate(from, wanted) || !keep(fresh)) return;
    changed();
}
void importPreset(const std::string& name, const afino::Draft& bands) {
    afino::Library fresh = g_library.value_or(afino::Library{});
    if (!fresh.add(name, afino::playing(bands)) || !keep(fresh)) return;
    changed();
}
void removePreset(const std::string& name) {
    afino::Library fresh = g_library.value_or(afino::Library{});
    if (!fresh.remove(name) || !keep(fresh)) return;
    g_prefs.removed(name);
    changed();
}
bool hasEngine(const std::string& id) {
    for (const auto& d : g_devices) if (utf8(upper(d.first.guid)) == id) return true;
    return false;
}
bool answer(HWND from, LPARAM message) {
    const auto text = receivedText(message, kRequestText);
    const auto request = text && isReceiver(from) ? afino::parseRequest(*text) : std::nullopt;
    if (!request) return false;
    if (g_window != from || request->kind == afino::WindowRequest::Kind::Hello) { g_presetsTold = -1; g_devicesTold = "?"; }
    g_window = from;
    if (request->kind == afino::WindowRequest::Kind::Levels) { PostMessageW(g_main, kLevelsMessage, 0, 0); return true; }
    // even a request that changes nothing gets the real state back, so the window never shows a wrong one
    PostMessageW(g_main, kTellMessage, 0, 0);
    if (request->kind == afino::WindowRequest::Kind::Switch && request->on != playsHere()) toggle();
    if (request->kind == afino::WindowRequest::Kind::SwitchAt && hasEngine(request->output)) { g_prefs.switchAt(request->output, request->on); changed(); }
    if (request->kind == afino::WindowRequest::Kind::ChooseAt && hasEngine(request->output) && afino::presetNamed(request->preset, presets())) { g_prefs.chooseAt(request->output, request->preset); changed(); }
    if (request->kind == afino::WindowRequest::Kind::Compare) compare(request->on && g_ready);
    if (request->kind == afino::WindowRequest::Kind::Change && g_ready) change(request->mix);
    if (request->kind == afino::WindowRequest::Kind::Edit && g_ready) edit(request->preset, request->mix, request->draft, request->preGain);
    if (request->kind == afino::WindowRequest::Kind::Save && g_ready) savePreset(request->preset);
    if (request->kind == afino::WindowRequest::Kind::Rename) renamePreset(request->preset, request->newName);
    if (request->kind == afino::WindowRequest::Kind::Duplicate) duplicatePreset(request->preset, request->newName);
    if (request->kind == afino::WindowRequest::Kind::Import) importPreset(request->preset, *request->draft);
    if (request->kind == afino::WindowRequest::Kind::Remove) removePreset(request->preset);
    if (request->kind == afino::WindowRequest::Kind::StartUp && request->on != startsWithWindows()) startWithWindows(request->on);
    if (request->kind == afino::WindowRequest::Kind::Keys) pickShortcut(request->shortcut);
    if (request->kind == afino::WindowRequest::Kind::Choose && g_ready)
        for (size_t i = 0; i < presets().size(); ++i) if (request->preset == presets()[i].name) { choose(static_cast<int>(i)); break; }
    return true;
}

wstring ownPath() {
    wchar_t p[MAX_PATH];
    return wstring(p, GetModuleFileNameW(nullptr, p, MAX_PATH));
}

bool startsWithWindows() {
    BYTE allowed[16] = {};
    DWORD size = sizeof allowed;
    if (RegGetValueW(HKEY_CURRENT_USER, kRun, kAppName, RRF_RT_REG_SZ, nullptr, nullptr, nullptr) != ERROR_SUCCESS) return false;
    // the task manager can switch it off without removing it
    return RegGetValueW(HKEY_CURRENT_USER, kRunAllowed, kAppName, RRF_RT_REG_BINARY, nullptr, allowed, &size) != ERROR_SUCCESS || !(allowed[0] & 1);
}
void startWithWindows(bool yes) {
    RegDeleteKeyValueW(HKEY_CURRENT_USER, kRunAllowed, kAppName);
    if (!yes) { RegDeleteKeyValueW(HKEY_CURRENT_USER, kRun, kAppName); return; }
    const wstring command = L"\"" + ownPath() + L"\" /bandeja";
    RegSetKeyValueW(HKEY_CURRENT_USER, kRun, kAppName, REG_SZ, command.c_str(), static_cast<DWORD>((command.size() + 1) * 2));
}

void applyShortcut() {
    UnregisterHotKey(g_main, 1);
    const ShortcutInfo& s = shortcutInfo(g_prefs.shortcut);
    g_shortcutOk = !s.key || RegisterHotKey(g_main, 1, s.modifiers | MOD_NOREPEAT, s.key);
}

void pickShortcut(Shortcut shortcut) {
    g_prefs.shortcut = shortcut;
    savePreferences(g_prefs);
    applyShortcut();
}

// anything that changes windows is done by the other program, which asks for permission
void maintenance(const wchar_t* what) {
    ShellExecuteW(g_main, nullptr, (ownFolder() + L"\\manutencao.exe").c_str(), what, nullptr, SW_SHOWNORMAL);
}

// if it is already open, the second copy brings the first one to the front
void openWindow() {
    const wstring folder = ownFolder(), program = folder + L"\\" + kWindowFile;
    SHELLEXECUTEINFOW s{sizeof s};
    s.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS;
    s.lpFile = program.c_str();
    s.lpDirectory = folder.c_str();
    s.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&s)) {
        if (!s.hProcess) return;
        // whoever opened the tray is in front, and passes that on to the window
        AllowSetForegroundWindow(GetProcessId(s.hProcess));
        CloseHandle(s.hProcess);
    } else MessageBoxW(nullptr, L"Não consegui abrir a janela do Afino. Abra o instalador e escolha \"Atualizar ou reparar\".", L"Afino", MB_ICONWARNING | MB_SETFOREGROUND);
}

void command(UINT id) {
    if (id >= kPresetFirst && id < kPresetFirst + presets().size()) return choose(static_cast<int>(id - kPresetFirst));
    if (id >= kShortcutFirst && id < kShortcutFirst + static_cast<UINT>(Shortcut::Count)) {
        pickShortcut(static_cast<Shortcut>(id - kShortcutFirst));
        tellWindow();
        if (!g_shortcutOk) MessageBoxW(nullptr, L"Outro programa já usa este atalho. Escolha outro em Configurações.", L"Afino", MB_ICONINFORMATION | MB_SETFOREGROUND);
        return;
    }
    switch (id) {
        case kToggle: return toggle();
        case kRepair: return maintenance(L"/reparar");
        case kOutputs: return maintenance(L"/saidas");
        case kUninstall: return maintenance(L"/desinstalar");
        case kStartUp: startWithWindows(!startsWithWindows()); return tellWindow();
        case kWindow: return openWindow();
        case kQuit: DestroyWindow(g_main); return;
    }
}

void menu(int x, int y) {
    HMENU all = CreatePopupMenu(), list = CreatePopupMenu(), config = CreatePopupMenu(), keys = CreatePopupMenu();
    const ShortcutInfo& shortcut = shortcutInfo(g_prefs.shortcut);
    wstring first = playsHere() ? L"&Desligar equalizador" : L"&Ligar equalizador";
    if (shortcut.key && g_shortcutOk) first += wstring(L"\t") + shortcut.text;
    if (g_repair) {
        AppendMenuW(all, MF_STRING, kRepair, L"&Reparar saída de som...");
        AppendMenuW(all, MF_SEPARATOR, 0, nullptr);
    }
    AppendMenuW(all, MF_STRING, kToggle, first.c_str());
    for (const auto& group : afino::presetGroups(presets())) {
        if (GetMenuItemCount(list)) AppendMenuW(list, MF_SEPARATOR, 0, nullptr);
        for (const size_t i : group.presets) {
            // a & in the name would underline the next letter
            wstring label = wide(presets()[i].name);
            for (size_t at = 0; (at = label.find(L'&', at)) != wstring::npos; at += 2) label.insert(at, 1, L'&');
            AppendMenuW(list, MF_STRING, kPresetFirst + i, label.c_str());
        }
    }
    CheckMenuRadioItem(list, kPresetFirst, kPresetFirst + static_cast<UINT>(presets().size()) - 1, kPresetFirst + presetOf(g_output.guid), MF_BYCOMMAND);
    AppendMenuW(all, MF_POPUP | (g_ready ? 0 : MF_GRAYED), reinterpret_cast<UINT_PTR>(list), L"&Preset");
    AppendMenuW(all, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(all, MF_STRING, kWindow, L"Abrir &janela");
    AppendMenuW(config, MF_STRING | (startsWithWindows() ? MF_CHECKED : 0), kStartUp, L"&Iniciar com o Windows");
    for (int i = 0; i < static_cast<int>(Shortcut::Count); ++i) AppendMenuW(keys, MF_STRING, kShortcutFirst + i, shortcutInfo(static_cast<Shortcut>(i)).text);
    CheckMenuRadioItem(keys, kShortcutFirst, kShortcutFirst + static_cast<UINT>(Shortcut::Count) - 1, kShortcutFirst + static_cast<UINT>(g_prefs.shortcut), MF_BYCOMMAND);
    AppendMenuW(config, MF_POPUP, reinterpret_cast<UINT_PTR>(keys), L"&Atalho para ligar e desligar");
    AppendMenuW(config, MF_STRING, kOutputs, L"&Escolher saídas de som...");
    AppendMenuW(config, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(config, MF_STRING, kUninstall, L"&Desinstalar...");
    // the text stays as windows draws it, so it can be read in every theme
    const HBITMAP bin = glyphBitmap(kBinGlyph, GetSystemMetrics(SM_CXMENUCHECK), highContrast() ? GetSysColor(COLOR_MENUTEXT) : destructiveColor(g_theme.dark), true);
    MENUITEMINFOW picture{sizeof picture, MIIM_BITMAP};
    picture.hbmpItem = bin;
    if (bin) SetMenuItemInfoW(config, kUninstall, FALSE, &picture);
    AppendMenuW(all, MF_POPUP, reinterpret_cast<UINT_PTR>(config), L"&Configurações");
    AppendMenuW(all, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(all, MF_STRING, kQuit, L"&Sair e voltar ao som original");
    SetForegroundWindow(g_main);
    const UINT side = GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    const UINT id = TrackPopupMenuEx(all, side | TPM_BOTTOMALIGN | TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, x, y, g_main, nullptr);
    PostMessageW(g_main, WM_NULL, 0, 0);
    DestroyMenu(all);
    if (bin) DeleteObject(bin);
    if (id) command(id);
}

// ---- the panel that opens with a left click
namespace panel {

constexpr int kWidth = 340, kHeader = 70, kCurve = 88, kTile = 60, kGap = 6, kGroup = 24, kListTop = kHeader + kCurve + 10, kListHeight = 234, kFooterTop = kListTop + kListHeight + 8, kHeight = kFooterTop + 49;
enum Part { kNone = -1, kSwitch, kList, kCompareButton, kOther, kOpen, kParts };

int g_dpi = 96, g_scroll = 0, g_row = -1, g_hoverRow = -1;
Part g_focus = kNone, g_hover = kNone, g_down = kNone;
bool g_keyboard = false;
ULONGLONG g_closedAt = 0;
HFONT g_title, g_body, g_small, g_icons;
constexpr wchar_t kOpenGlyph[] = L"\uE8A7", kOpenHint[] = L"Abrir janela";  // a square with an arrow going out

int px(int v) { return MulDiv(v, g_dpi, 96); }
RECT area(Part p) {
    switch (p) {
        case kSwitch: return {px(kWidth - 60), px(27), px(kWidth - 20), px(47)};
        case kList: return {px(8), px(kListTop), px(kWidth - 8), px(kListTop + kListHeight)};
        case kCompareButton: return {px(12), px(kFooterTop + 9), px(188), px(kFooterTop + 41)};
        case kOther: return {px(196), px(kFooterTop + 9), px(288), px(kFooterTop + 41)};
        case kOpen: return {px(296), px(kFooterTop + 9), px(kWidth - 12), px(kFooterTop + 41)};
        default: return {};
    }
}
const wchar_t* otherText() { return g_repair ? L"Reparar" : g_ready ? L"Opções" : L"Adicionar"; }
// three buttons side by side, in the same groups as the big window
const afino::PresetTiles& tiles() {
    static afino::PresetTiles made;
    static int dpi = 0, version = -1;
    if (dpi != g_dpi || version != g_presetsVersion) {
        dpi = g_dpi;
        version = g_presetsVersion;
        made = afino::layOut(afino::presetGroups(presets()), {3, (px(kWidth - 24) - 2 * px(kGap)) / 3, px(kTile), px(kGap), px(kGroup)});
    }
    return made;
}
RECT tileArea(int i) {
    const auto& t = tiles().tiles[i];
    const int x = px(12) + t.x, y = px(kListTop) + t.y - g_scroll;
    return {x, y, x + (px(kWidth - 24) - 2 * px(kGap)) / 3, y + px(kTile)};
}
int maxScroll() { return max(0, tiles().height - px(kListHeight)); }
void scrollTo(int y) { g_scroll = max(0, min(maxScroll(), y)); InvalidateRect(g_panel, nullptr, FALSE); }
void reveal(int i) {
    const int top = tiles().tiles[i].y, room = px(kListHeight) - px(kTile);
    if (top - px(kGroup) < g_scroll) scrollTo(top - px(kGroup));
    else if (top > g_scroll + room) scrollTo(top - room);
}

void text(HDC dc, const wstring& s, RECT r, HFONT font, COLORREF color, UINT format = 0) {
    SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, s.c_str(), static_cast<int>(s.size()), &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | format);
}

void box(Gdiplus::Graphics& g, const RECT& r, float radius, COLORREF fill, const COLORREF* edge = nullptr) {
    Gdiplus::GraphicsPath p;
    const float in = edge ? 0.5f : 0;
    roundRect(p, r.left + in, r.top + in, r.right - r.left - 2 * in, r.bottom - r.top - 2 * in, radius);
    Gdiplus::SolidBrush b(solid(fill));
    g.FillPath(&b, &p);
    if (edge) { Gdiplus::Pen pen(solid(*edge)); g.DrawPath(&pen, &p); }
}

void curve(Gdiplus::Graphics& g) {
    using namespace Gdiplus;
    const afino::Settings s = settingsFor(g_output.guid);
    const float top = static_cast<float>(px(kHeader)), high = static_cast<float>(px(kCurve)), middle = top + high / 2;
    const bool plays = s.on && g_ready;
    Pen zero(solid(g_theme.line));
    g.DrawLine(&zero, 0.0f, middle, static_cast<float>(px(kWidth)), middle);
    constexpr int kPoints = 120;
    PointF line[kPoints + 3];
    for (int i = 0; i <= kPoints; ++i) {
        const double hz = 20 * std::pow(1000.0, i / static_cast<double>(kPoints));
        double db = plays ? afino::curveDb(s.bands, s.count, hz) : 0;
        db = max(-13.0, min(13.0, db));
        line[i] = PointF(px(kWidth) * i / static_cast<float>(kPoints), middle - static_cast<float>(db / 14) * high / 2);
    }
    const COLORREF ink = plays ? g_theme.accent : g_theme.track;
    if (plays) {
        line[kPoints + 1] = PointF(static_cast<float>(px(kWidth)), middle);
        line[kPoints + 2] = PointF(0, middle);
        SolidBrush under(solid(g_theme.fill));
        g.FillPolygon(&under, line, kPoints + 3);
    }
    Pen pen(solid(ink), static_cast<float>(px(2)));
    pen.SetLineJoin(LineJoinRound);
    g.DrawLines(&pen, line, kPoints + 1);
}

// the same small curve of the big window
void preview(Gdiplus::Graphics& g, const afino::Preset& preset, const RECT& r, COLORREF ink) {
    using namespace Gdiplus;
    PointF line[afino::kPreviewPoints + 1];
    const float middle = (r.top + r.bottom) / 2.0f, half = (r.bottom - r.top) / 2.0f;
    for (int i = 0; i <= afino::kPreviewPoints; ++i) {
        const double along = i / static_cast<double>(afino::kPreviewPoints);
        line[i] = {r.left + static_cast<float>((r.right - r.left) * along), middle - half * static_cast<float>(afino::previewLevel(preset, along))};
    }
    Pen pen(solid(ink), 1.5f * g_dpi / 96);
    pen.SetLineJoin(LineJoinRound);
    g.DrawLines(&pen, line, afino::kPreviewPoints + 1);
}

void focusRing(Gdiplus::Graphics& g, RECT r) {
    InflateRect(&r, px(2), px(2));
    Gdiplus::GraphicsPath p;
    roundRect(p, r.left + 1.0f, r.top + 1.0f, r.right - r.left - 2.0f, r.bottom - r.top - 2.0f, static_cast<float>(px(5)));
    Gdiplus::Pen pen(solid(g_theme.text), static_cast<float>(px(2)));
    g.DrawPath(&pen, &p);
}

void button(HDC dc, Gdiplus::Graphics& g, Part p, const wchar_t* label, bool pressed, HFONT font) {
    const RECT r = area(p);
    box(g, r, static_cast<float>(px(4)), pressed ? g_theme.selected : g_hover == p ? g_theme.hover : g_theme.control, &g_theme.line);
    g.Flush(Gdiplus::FlushIntentionSync);
    text(dc, label, r, font, g_theme.text, DT_CENTER);
}

void draw(HDC dc) {
    using namespace Gdiplus;
    const Theme& t = g_theme;
    RECT all{0, 0, px(kWidth), px(kHeight)};
    HBRUSH back = CreateSolidBrush(t.back);
    FillRect(dc, &all, back);
    SetBkMode(dc, TRANSPARENT);
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHalf);
    curve(g);

    // buttons first, so the parts above and below cover what scrolls past the edges
    const RECT list = area(kList);
    g.SetClip(Rect(list.left, list.top, list.right - list.left, list.bottom - list.top));
    const int saved = SaveDC(dc);
    IntersectClipRect(dc, list.left, list.top, list.right, list.bottom);
    const int current = tiles().find(presetOf(g_output.guid));
    for (const auto& title : tiles().titles) {
        const int y = list.top + title.y - g_scroll;
        text(dc, wide(title.name), {px(14), y, px(kWidth - 14), y + px(kGroup - 2)}, g_small, t.soft);
    }
    for (int i = 0; i < static_cast<int>(tiles().tiles.size()); ++i) {
        const RECT r = tileArea(i);
        if (r.bottom <= list.top || r.top >= list.bottom) continue;
        const auto& preset = presets()[tiles().tiles[i].preset];
        const bool chosen = i == current && g_ready;
        const COLORREF ink = chosen ? t.onAccent : g_ready ? t.text : t.track;
        box(g, r, static_cast<float>(px(4)), chosen ? t.accent : i == g_hoverRow && g_ready ? t.hover : t.control, chosen ? nullptr : &t.line);
        preview(g, preset, {r.left + px(12), r.top + px(8), r.right - px(12), r.top + px(32)}, ink);
        g.Flush(FlushIntentionSync);
        text(dc, wide(preset.name), {r.left + px(4), r.top + px(36), r.right - px(4), r.bottom - px(6)}, g_small, ink, DT_CENTER);
    }
    RestoreDC(dc, saved);
    g.ResetClip();
    if (maxScroll()) {
        const int rows = tiles().height, tall = px(kListHeight), size = max(px(24), tall * tall / rows), y = list.top + (tall - size) * g_scroll / maxScroll();
        const RECT bar{px(kWidth) - px(6), y, px(kWidth) - px(3), y + size};
        box(g, bar, px(3) / 2.0f, t.track);
    }

    g.Flush(FlushIntentionSync);
    const bool on = playsHere() && g_ready;
    text(dc, g_comparing ? L"Som original" : stateText(), {px(20), px(18), px(kWidth - 70), px(40)}, g_title, t.text);
    wstring under = g_output.name.empty() ? L"Ligue um fone ou uma caixa" : g_output.name;
    text(dc, under, {px(20), px(40), px(kWidth - 70), px(56)}, g_small, g_repair ? t.warning : t.soft);
    const RECT sw = area(kSwitch);
    if (on) box(g, sw, px(20) / 2.0f, t.accent);
    else box(g, sw, px(20) / 2.0f - 0.5f, t.back, &t.track);
    SolidBrush knob(solid(on ? t.onAccent : t.track));
    const float d = 12 * g_dpi / 96.0f, x = on ? sw.right - 4 * g_dpi / 96.0f - d : sw.left + 4 * g_dpi / 96.0f;
    g.FillEllipse(&knob, x, sw.top + (sw.bottom - sw.top - d) / 2.0f, d, d);

    Pen edge(solid(t.border));
    g.DrawLine(&edge, 0.0f, px(kFooterTop) + 0.5f, static_cast<float>(px(kWidth)), px(kFooterTop) + 0.5f);
    button(dc, g, kCompareButton, L"Segure para comparar", g_comparing, g_body);
    button(dc, g, kOther, otherText(), g_down == kOther && g_hover == kOther, g_body);
    button(dc, g, kOpen, kOpenGlyph, g_down == kOpen && g_hover == kOpen, g_icons);
    if (g_keyboard && g_focus != kNone) focusRing(g, area(g_focus));
    DeleteObject(back);
}

Part partAt(POINT p) {
    for (int i = 0; i < kParts; ++i) {
        const RECT r = area(static_cast<Part>(i));
        if (PtInRect(&r, p)) return static_cast<Part>(i);
    }
    return kNone;
}
int rowAt(POINT p) {
    if (partAt(p) != kList) return -1;
    for (int i = 0; i < static_cast<int>(tiles().tiles.size()); ++i) {
        const RECT r = tileArea(i);
        if (PtInRect(&r, p)) return i;
    }
    return -1;
}

void close() { if (g_panel) DestroyWindow(g_panel); }

void other() {
    if (g_repair || !g_ready) {
        const wchar_t* what = g_repair ? L"/reparar" : L"/saidas";
        close();
        maintenance(what);
        return;
    }
    POINT p{area(kOther).left, area(kOther).top};
    ClientToScreen(g_panel, &p);
    close();
    menu(p.x, p.y);
}

void press(Part p) {
    if (p == kSwitch && g_ready) toggle();
    else if (p == kOther) other();
    else if (p == kOpen) { close(); openWindow(); }
}

LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    const POINT at{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
    switch (m) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(w, &ps), memory = CreateCompatibleDC(dc);
            HBITMAP picture = CreateCompatibleBitmap(dc, px(kWidth), px(kHeight));
            HGDIOBJ before = SelectObject(memory, picture);
            draw(memory);
            BitBlt(dc, 0, 0, px(kWidth), px(kHeight), memory, 0, 0, SRCCOPY);
            SelectObject(memory, before);
            DeleteObject(picture);
            DeleteDC(memory);
            EndPaint(w, &ps);
            return 0;
        }
        case WM_ACTIVATE:
            if (LOWORD(a) == WA_INACTIVE) { g_closedAt = GetTickCount64(); PostMessageW(w, WM_CLOSE, 0, 0); }
            return 0;
        case WM_MOUSEMOVE: {
            const Part p = partAt(at);
            const int row = rowAt(at);
            if (p != g_hover || row != g_hoverRow) { g_hover = p; g_hoverRow = row; InvalidateRect(w, nullptr, FALSE); }
            TRACKMOUSEEVENT t{sizeof t, TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
            return 0;
        }
        case WM_MOUSELEAVE: g_hover = kNone; g_hoverRow = -1; InvalidateRect(w, nullptr, FALSE); return 0;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            g_keyboard = false;
            g_down = partAt(at);
            g_row = rowAt(at);
            if (g_down != kNone) g_focus = g_down;
            SetCapture(w);
            if (g_down == kCompareButton && g_ready) compare(true);
            InvalidateRect(w, nullptr, FALSE);
            return 0;
        case WM_LBUTTONUP: {
            const Part p = g_down;
            const int row = g_row;
            g_down = kNone;
            ReleaseCapture();
            if (p == kList && g_ready && row >= 0 && row == rowAt(at)) choose(static_cast<int>(tiles().tiles[row].preset));
            else if (p != kList && p != kNone && p == partAt(at)) press(p);
            if (g_panel) InvalidateRect(w, nullptr, FALSE);
            return 0;
        }
        case WM_CAPTURECHANGED: compare(false); return 0;
        case WM_MOUSEWHEEL: scrollTo(g_scroll - GET_WHEEL_DELTA_WPARAM(a) * px(kTile + kGap) / WHEEL_DELTA); return 0;
        case WM_GETDLGCODE: return DLGC_WANTALLKEYS;
        case WM_KEYDOWN: {
            const bool repeated = b & (1 << 30);
            g_keyboard = true;
            if (a == VK_ESCAPE) { close(); return 0; }
            if (a == VK_TAB) {
                const bool back = GetKeyState(VK_SHIFT) < 0;
                g_focus = static_cast<Part>(g_focus == kNone ? (back ? kParts - 1 : 0) : (g_focus + (back ? kParts - 1 : 1)) % kParts);
            }
            else if (g_focus == kList && g_ready && (a == VK_UP || a == VK_DOWN || a == VK_LEFT || a == VK_RIGHT || a == VK_HOME || a == VK_END)) {
                const auto& t = tiles();
                const int now = t.find(presetOf(g_output.guid)), last = static_cast<int>(t.tiles.size()) - 1;
                const int next = a == VK_HOME ? 0 : a == VK_END ? last : a == VK_LEFT ? t.beside(now, -1) : a == VK_RIGHT ? t.beside(now, 1) : t.below(now, a == VK_UP ? -1 : 1);
                if (next != now) choose(static_cast<int>(t.tiles[next].preset));
                reveal(next);
            } else if ((a == VK_SPACE || a == VK_RETURN) && !repeated) {
                if (g_focus == kCompareButton) { if (g_ready) compare(true); }
                else { press(g_focus); if (!g_panel) return 0; }
            }
            InvalidateRect(w, nullptr, FALSE);
            return 0;
        }
        case WM_KEYUP: if (a == VK_SPACE || a == VK_RETURN) compare(false); return 0;
        case WM_KILLFOCUS: compare(false); return 0;
        case WM_DESTROY:
            compare(false);
            for (HFONT* f : {&g_title, &g_body, &g_small, &g_icons}) { DeleteObject(*f); *f = nullptr; }
            g_panel = nullptr;
            return 0;
    }
    return DefWindowProcW(w, m, a, b);
}

// an icon alone needs its name when the mouse stops over it
void addHint() {
    InitCommonControls();
    const HWND hint = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, g_panel, nullptr, g_instance, nullptr);
    if (!hint) return;
    if (g_theme.dark) SetWindowTheme(hint, L"DarkMode_Explorer", nullptr);
    wchar_t words[std::size(kOpenHint)];
    wcscpy_s(words, kOpenHint);
    TTTOOLINFOW about{sizeof about, TTF_SUBCLASS, g_panel, 1, area(kOpen)};
    about.lpszText = words;
    SendMessageW(hint, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&about));
}

void open() {
    if (g_panel) { SetForegroundWindow(g_panel); return; }
    refresh();
    RECT icon{};
    NOTIFYICONIDENTIFIER id{};
    id.cbSize = sizeof id;
    id.hWnd = g_main;
    id.uID = 1;
    if (FAILED(Shell_NotifyIconGetRect(&id, &icon))) SystemParametersInfoW(SPI_GETWORKAREA, 0, &icon, 0), icon.left = icon.right, icon.top = icon.bottom;
    MONITORINFO screen{};
    screen.cbSize = sizeof screen;
    const HMONITOR monitor = MonitorFromRect(&icon, MONITOR_DEFAULTTONEAREST);
    GetMonitorInfoW(monitor, &screen);
    // the window is created on the right screen first, so windows tells its real scale
    g_panel = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"AfinoPainel", L"Afino", WS_POPUP, screen.rcWork.left, screen.rcWork.top, 10, 10, g_main, nullptr, g_instance, nullptr);
    if (!g_panel) return;
    const UINT dpi = GetDpiForWindow(g_panel);
    g_dpi = dpi ? dpi : 96;
    g_title = makeFont(px(16), FW_SEMIBOLD);
    g_body = makeFont(px(14), FW_NORMAL);
    g_small = makeFont(px(12), FW_NORMAL);
    g_icons = CreateFontW(-px(16), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe Fluent Icons");
    g_hover = g_down = kNone;
    g_hoverRow = -1;
    g_focus = kNone;  // a space meant for the music player must not turn the equalizer off
    g_keyboard = false;
    g_scroll = 0;
    const int w = px(kWidth), h = px(kHeight), gap = px(12);
    const int x = max<int>(screen.rcWork.left + gap, min<int>(screen.rcWork.right - w - gap, (icon.left + icon.right) / 2 - w / 2));
    const bool above = icon.top > (screen.rcMonitor.top + screen.rcMonitor.bottom) / 2;
    const int y = above ? max<int>(screen.rcWork.top, screen.rcWork.bottom - h - gap) : screen.rcWork.top + gap;
    const DWORD round = 2, dark = g_theme.dark;
    const COLORREF border = g_theme.border;
    DwmSetWindowAttribute(g_panel, 33, &round, sizeof round);
    DwmSetWindowAttribute(g_panel, 34, &border, sizeof border);
    DwmSetWindowAttribute(g_panel, 20, &dark, sizeof dark);
    SetWindowPos(g_panel, HWND_TOPMOST, x, y, w, h, SWP_NOACTIVATE);
    addHint();
    reveal(tiles().find(presetOf(g_output.guid)));
    ShowWindow(g_panel, SW_SHOW);
    SetForegroundWindow(g_panel);
    SetFocus(g_panel);
}

}  // namespace panel

// lets the classic menus follow the dark theme, as the file explorer does
void themeMenus() {
    if (HMODULE ux = LoadLibraryExW(L"uxtheme.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        using Mode = int(WINAPI*)(int);
        using Flush = void(WINAPI*)();
        auto mode = reinterpret_cast<Mode>(reinterpret_cast<void*>(GetProcAddress(ux, MAKEINTRESOURCEA(135))));
        auto flush = reinterpret_cast<Flush>(reinterpret_cast<void*>(GetProcAddress(ux, MAKEINTRESOURCEA(136))));
        if (mode) mode(1);
        if (flush) flush();
    }
}

void themeChanged() {
    g_theme = readTheme();
    showIcon(false);
    if (g_panel) InvalidateRect(g_panel, nullptr, FALSE);
}

LRESULT CALLBACK mainProcedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == g_taskbarCreated && m) { showIcon(true); return 0; }
    switch (m) {
        case kIconMessage:
            switch (LOWORD(b)) {
                case NIN_SELECT:
                case NIN_KEYSELECT:
                    // the same click that closes the panel must not open it again
                    if (!g_panel && GetTickCount64() - panel::g_closedAt > 250) panel::open();
                    break;
                case WM_CONTEXTMENU: menu(GET_X_LPARAM(a), GET_Y_LPARAM(a)); break;
            }
            return 0;
        case kShowMessage: openWindow(); return 0;
        case kTellMessage: tellWindow(true); return 0;
        case kLevelsMessage: tellLevels(); return 0;
        case WM_COPYDATA: return answer(reinterpret_cast<HWND>(a), b);
        case kRefreshMessage: SetTimer(w, kRefreshTimer, 400, nullptr); return 0;
        case WM_TIMER: {
            static int beats = 0;
            if (a == kSaveTimer) { saveNow(); return 0; }
            // a window that closed in the middle of a comparison must not leave the sound without effect
            if (g_comparing && !g_panel && !IsWindow(g_window)) compare(false);
            if (a == kRefreshTimer) { KillTimer(w, kRefreshTimer); refresh(); }
            else if (++beats % 30 == 0) refresh();
            else beat();
            // a busy window may have missed the last news
            if (g_window && g_told.empty()) tellWindow();
            return 0;
        }
        case WM_HOTKEY: toggle(); return 0;
        case WM_SETTINGCHANGE:
        case WM_DWMCOLORIZATIONCOLORCHANGED:
        case WM_SYSCOLORCHANGE:
        case WM_DISPLAYCHANGE: themeChanged(); break;
        case WM_WTSSESSION_CHANGE:
            // with two people signed in, only the one using the computer controls the sound
            if (a == WTS_CONSOLE_DISCONNECT || a == WTS_REMOTE_DISCONNECT) { sayGoodbye(); g_present = false; }
            if (a == WTS_CONSOLE_CONNECT || a == WTS_REMOTE_CONNECT) { g_present = true; sendAll(); refresh(); }
            return 0;
        case WM_POWERBROADCAST: if (a == PBT_APMRESUMEAUTOMATIC) beat(); return TRUE;
        case WM_ENDSESSION: if (a) { saveNow(); sayGoodbye(); } return 0;
        case WM_DESTROY: {
            panel::close();
            saveNow();
            sayGoodbye();
            g_watcher.stop();
            NOTIFYICONDATAW n{};
            n.cbSize = sizeof n;
            n.hWnd = w;
            n.uID = 1;
            Shell_NotifyIconW(NIM_DELETE, &n);
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(w, m, a, b);
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR arguments, int) {
    g_instance = instance;
    place.state = kAppState;
    place.folder = programFiles() + L"\\Afino";
    // with windows, only the icon; the start menu and the installer bring the window too
    const bool quiet = wcsstr(arguments, L"/bandeja") != nullptr;
    HANDLE only = CreateMutexW(nullptr, FALSE, L"Local\\AfinoBandejaUnica");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND running = FindWindowW(kTrayClass, nullptr);
        // the other one may still be opening
        for (int i = 0; !running && !quiet && i < 30; ++i) { Sleep(100); running = FindWindowW(kTrayClass, nullptr); }
        if (running && !quiet) {
            DWORD pid = 0;
            GetWindowThreadProcessId(running, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(running, kShowMessage, 0, 0);
        }
        return 0;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR drawing = 0;
    Gdiplus::GdiplusStartupInput input;
    Gdiplus::GdiplusStartup(&drawing, &input, nullptr);
    themeMenus();
    g_theme = readTheme();
    g_prefs = loadPreferences();
    loadLibrary();
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.hInstance = instance;
    c.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_AFINO));
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.lpfnWndProc = mainProcedure;
    c.lpszClassName = kTrayClass;
    RegisterClassExW(&c);
    c.lpfnWndProc = panel::procedure;
    c.lpszClassName = L"AfinoPainel";
    c.style = CS_DROPSHADOW | CS_DBLCLKS;
    RegisterClassExW(&c);
    g_main = CreateWindowExW(0, kTrayClass, L"Afino", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!g_main) return 1;
    hearEveryone(g_main);
    WTSRegisterSessionNotification(g_main, NOTIFY_FOR_THIS_SESSION);
    applyShortcut();
    showIcon(true);
    refresh();
    SetCoalescableTimer(g_main, kBeatTimer, 2000, nullptr, 500);
    if (!quiet) openWindow();
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (g_icon) DestroyIcon(g_icon);
    g_doors.clear();
    Gdiplus::GdiplusShutdown(drawing);
    CoUninitialize();
    CloseHandle(only);
    return 0;
}
