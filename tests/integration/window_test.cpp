#include "../../src/application/devices.h"
#include "../../src/core/library.h"
#include "../../src/windows/window_link.h"
#include <catch2/catch_test_macros.hpp>
#include <psapi.h>

namespace {

// the tests may run side by side, so each process has its own
const wstring kPretendTray = L"AfinoBandejaDeTeste" + std::to_wstring(GetCurrentProcessId());
constexpr UINT kTell = WM_APP + 1;

struct Pretend {
    afino::TrayStatus status{true, true, false, "Fones de teste", "Rock"};
    std::vector<afino::WindowRequest> asked;
    std::vector<afino::Device> devices{{"{A}", "Fones de teste", "Rock", true, true, true}, {"{B}", "TV", "Rock"}};
    HWND window = nullptr;
    afino::Library library;
    bool speaks = true;
    int ownFiles = 0, installedFiles = 0;  // where the window loaded the windows app sdk from
} g_tray;

void lookAtFiles(HWND window) {
    DWORD pid = 0, size = 0;
    GetWindowThreadProcessId(window, &pid);
    const HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    HMODULE all[1024];
    if (!process || !EnumProcessModules(process, all, sizeof all, &size)) size = 0;
    const wstring own = upper(std::filesystem::path(TEXT(AFINO_WINDOW)).make_preferred().parent_path().wstring());
    for (DWORD i = 0; i < size / sizeof(HMODULE); ++i) {
        wchar_t path[MAX_PATH];
        const wstring file = upper(wstring(path, GetModuleFileNameExW(process, all[i], path, MAX_PATH)));
        if (file.starts_with(own)) ++g_tray.ownFiles;
        if (file.find(L"\\WINDOWSAPPS\\") != wstring::npos) ++g_tray.installedFiles;
    }
    if (process) CloseHandle(process);
}

LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m == WM_COPYDATA && g_tray.speaks) {
        const auto text = receivedText(b, kRequestText);
        const auto request = text ? afino::parseRequest(*text) : std::nullopt;
        if (!request || !isReceiver(reinterpret_cast<HWND>(a))) return FALSE;
        g_tray.window = reinterpret_cast<HWND>(a);
        g_tray.asked.push_back(*request);
        if (request->kind == afino::WindowRequest::Kind::Save) lookAtFiles(g_tray.window);
        if (request->kind == afino::WindowRequest::Kind::Choose) g_tray.status.preset = request->preset;
        if (request->kind == afino::WindowRequest::Kind::Change || request->kind == afino::WindowRequest::Kind::Edit) g_tray.status.mix = request->mix;
        if (request->kind == afino::WindowRequest::Kind::Edit) { g_tray.status.draft = request->draft; g_tray.status.preGain = request->preGain; }
        if (request->kind == afino::WindowRequest::Kind::Save) {
            for (const auto& p : afino::factoryPresets())
                if (p.name == g_tray.status.preset) g_tray.library.save(request->preset, afino::frozen(p.bands, g_tray.status.mix));
            g_tray.status.preset = request->preset;
            g_tray.status.mix = {};
        }
        if (request->kind == afino::WindowRequest::Kind::Duplicate) g_tray.library.duplicate(request->preset, request->newName);
        if (request->kind == afino::WindowRequest::Kind::Import) g_tray.library.add(request->preset, afino::playing(*request->draft));
        if (request->kind == afino::WindowRequest::Kind::StartUp) g_tray.status.startUp = request->on;
        if (request->kind == afino::WindowRequest::Kind::Keys) g_tray.status.shortcut = request->shortcut;
        for (auto& d : g_tray.devices) {
            if (d.id != request->output) continue;
            if (request->kind == afino::WindowRequest::Kind::SwitchAt) d.on = request->on;
            if (request->kind == afino::WindowRequest::Kind::ChooseAt) d.preset = request->preset;
        }
        PostMessageW(w, kTell, 0, 0);
        return TRUE;
    }
    // as the real tray does, what a busy window missed is said again
    if (m == WM_TIMER) return PostMessageW(w, kTell, 0, 0);
    if (m == kTell) {
        KillTimer(w, 1);
        const bool heard = sendText(g_tray.window, w, kLibraryText, afino::formatLibrary(g_tray.library)) == Sent::Accepted
        && sendText(g_tray.window, w, kDevicesText, afino::formatDevices(g_tray.devices)) == Sent::Accepted
        && sendText(g_tray.window, w, kStatusText, afino::formatStatus(g_tray.status)) == Sent::Accepted;
        if (!heard) SetTimer(w, 1, 300, nullptr);
        return heard;
    }
    return DefWindowProcW(w, m, a, b);
}

// runs the window until it leaves by itself and gives its exit code
DWORD runWindow() {
    WNDCLASSW c{};
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = kPretendTray.c_str();
    c.lpfnWndProc = procedure;
    RegisterClassW(&c);
    const HWND tray = CreateWindowExW(0, kPretendTray.c_str(), nullptr, WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, c.hInstance, nullptr);
    REQUIRE(tray);
    wstring line = L"window /verificar " + kPretendTray;
    STARTUPINFOW start{sizeof start};
    PROCESS_INFORMATION p{};
    REQUIRE(CreateProcessW(TEXT(AFINO_WINDOW), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &start, &p));
    const ULONGLONG limit = GetTickCount64() + 40000;
    DWORD code = STILL_ACTIVE;
    while (GetTickCount64() < limit && MsgWaitForMultipleObjects(1, &p.hProcess, FALSE, 1000, QS_ALLINPUT) != WAIT_OBJECT_0)
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    GetExitCodeProcess(p.hProcess, &code);
    if (code == STILL_ACTIVE) TerminateProcess(p.hProcess, 1);
    CloseHandle(p.hThread);
    CloseHandle(p.hProcess);
    DestroyWindow(tray);
    return code;
}

}  // namespace

TEST_CASE("the window asks the tray for the preset and the tone and shows what it answers") {
    g_tray = {};
    const DWORD code = runWindow();
    CHECK(code == 0);
    REQUIRE(g_tray.asked.size() == 20);
    CHECK(g_tray.asked[0].kind == afino::WindowRequest::Kind::Hello);
    CHECK(g_tray.asked[1].kind == afino::WindowRequest::Kind::Choose);
    CHECK(g_tray.asked[1].preset == "Voz clara");
    CHECK(g_tray.asked[2].kind == afino::WindowRequest::Kind::Change);
    CHECK(afino::sameMix(g_tray.asked[2].mix, {100, 3, 0, 0}));
    CHECK(g_tray.asked[3].kind == afino::WindowRequest::Kind::Save);
    CHECK(g_tray.asked[3].preset == "Teste & cia");
    CHECK(g_tray.asked[4].kind == afino::WindowRequest::Kind::StartUp);
    CHECK(g_tray.status.startUp);
    CHECK(g_tray.asked[5].kind == afino::WindowRequest::Kind::Keys);
    CHECK(g_tray.status.shortcut == afino::Shortcut::None);
    // the output that is away, and only that one
    CHECK(g_tray.asked[6].kind == afino::WindowRequest::Kind::SwitchAt);
    CHECK_FALSE(g_tray.devices[1].on);
    CHECK(g_tray.asked[7].kind == afino::WindowRequest::Kind::ChooseAt);
    CHECK(g_tray.devices[1].preset == "Plano");
    CHECK(g_tray.devices[0].on);
    CHECK(g_tray.devices[0].preset == "Rock");
    CHECK(g_tray.asked[8].kind == afino::WindowRequest::Kind::Choose);
    CHECK(g_tray.asked[8].preset == "Jazz");
    // a copy, which does not change what plays, and then a new preset, which starts from the flat one
    CHECK(g_tray.asked[9].kind == afino::WindowRequest::Kind::Duplicate);
    CHECK(g_tray.library.find("Jazz (cópia)"));
    CHECK(g_tray.asked[10].kind == afino::WindowRequest::Kind::Import);
    REQUIRE(g_tray.library.find("Importado"));
    CHECK(g_tray.library.find("Importado")->bands[0].gainDb == -2.5f);
    CHECK(g_tray.asked[11].kind == afino::WindowRequest::Kind::Choose);
    CHECK(g_tray.asked[11].preset == "Plano");
    CHECK(g_tray.asked[12].preset == "Jazz");
    // the ten bands: one of them moves, and undoing it brings the preset back as it was
    CHECK(g_tray.asked[13].kind == afino::WindowRequest::Kind::Edit);
    REQUIRE(g_tray.asked[13].draft);
    REQUIRE(g_tray.asked[13].draft->size() == 10);
    CHECK((*g_tray.asked[13].draft)[5].band.gainDb == 3);
    CHECK(g_tray.asked[14].kind == afino::WindowRequest::Kind::Edit);
    CHECK_FALSE(g_tray.asked[14].draft);
    // the advanced mode: a new filter, a typed gain and its undo
    for (const int i : {15, 16, 17}) {
        CHECK(g_tray.asked[i].kind == afino::WindowRequest::Kind::Edit);
        CHECK(g_tray.asked[i].preset == "Jazz");
        REQUIRE(g_tray.asked[i].draft);
        REQUIRE(g_tray.asked[i].draft->size() == 6);
        CHECK(g_tray.asked[i].draft->back().band.gainDb == (i == 16 ? -2.5f : 0));
    }
    // the volume by hand starts where the automatic one was
    CHECK(afino::samePreGain(g_tray.asked[18].preGain, afino::build(afino::playing(*g_tray.asked[18].draft), g_tray.asked[18].mix).preDb));
    CHECK(afino::samePreGain(g_tray.asked[19].preGain, -3.0f));
    // everything comes from its own folder, so it opens on a computer without the windows app runtime
    CHECK(g_tray.ownFiles > 10);
    CHECK(g_tray.installedFiles == 0);
}

TEST_CASE("a tray of an older version does not confuse the window") {
    g_tray = {};
    g_tray.speaks = false;
    const DWORD code = runWindow();
    CHECK(code == 1);
    CHECK(g_tray.asked.empty());
}
