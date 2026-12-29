#include "../../src/application/window_messages.h"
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
        if (request->kind == afino::WindowRequest::Kind::Change) g_tray.status.mix = request->mix;
        if (request->kind == afino::WindowRequest::Kind::Save) {
            for (const auto& p : afino::factoryPresets())
                if (p.name == g_tray.status.preset) g_tray.library.save(request->preset, afino::frozen(p.bands, g_tray.status.mix));
            g_tray.status.preset = request->preset;
            g_tray.status.mix = {};
        }
        if (request->kind == afino::WindowRequest::Kind::StartUp) g_tray.status.startUp = request->on;
        if (request->kind == afino::WindowRequest::Kind::Keys) g_tray.status.shortcut = request->shortcut;
        PostMessageW(w, kTell, 0, 0);
        return TRUE;
    }
    if (m == kTell) return sendText(g_tray.window, w, kLibraryText, afino::formatLibrary(g_tray.library)) == Sent::Accepted && sendText(g_tray.window, w, kStatusText, afino::formatStatus(g_tray.status)) == Sent::Accepted;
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
    REQUIRE(g_tray.asked.size() == 6);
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
