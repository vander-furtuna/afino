#include "../../src/windows/window_link.h"
#include <catch2/catch_test_macros.hpp>
#include <sddl.h>

namespace {

constexpr wchar_t kTarget[] = L"AFINO_TEST_TARGET";
constexpr DWORD kNobodyAsked = 9;
std::string g_heard;

LRESULT CALLBACK procedure(HWND w, UINT m, WPARAM a, LPARAM b) {
    if (m != WM_COPYDATA) return DefWindowProcW(w, m, a, b);
    g_heard = receivedText(b, kStatusText).value_or("");
    return TRUE;
}

// starts this same program with fewer rights than the window that listens, as a normal program and an administrator would be
DWORD sendFromBelow(HWND to) {
    SetEnvironmentVariableW(kTarget, std::to_wstring(reinterpret_cast<ULONG_PTR>(to)).c_str());
    HANDLE own = nullptr, low = nullptr;
    REQUIRE(OpenProcessToken(GetCurrentProcess(), TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_DEFAULT, &own));
    REQUIRE(DuplicateTokenEx(own, 0, nullptr, SecurityImpersonation, TokenPrimary, &low));
    TOKEN_MANDATORY_LABEL label{};
    label.Label.Attributes = SE_GROUP_INTEGRITY;
    REQUIRE(ConvertStringSidToSidW(L"S-1-16-4096", &label.Label.Sid));
    REQUIRE(SetTokenInformation(low, TokenIntegrityLevel, &label, sizeof label + GetLengthSid(label.Label.Sid)));
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    wstring line = L"tests \"sends from below\"";
    STARTUPINFOW start{sizeof start};
    PROCESS_INFORMATION p{};
    REQUIRE(CreateProcessAsUserW(low, path, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &p));
    const ULONGLONG limit = GetTickCount64() + 15000;
    while (GetTickCount64() < limit && MsgWaitForMultipleObjects(1, &p.hProcess, FALSE, 500, QS_ALLINPUT) != WAIT_OBJECT_0)
        for (MSG m; PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE);) DispatchMessageW(&m);
    DWORD code = STILL_ACTIVE;
    GetExitCodeProcess(p.hProcess, &code);
    if (code == STILL_ACTIVE) TerminateProcess(p.hProcess, 1);
    for (HANDLE h : {p.hThread, p.hProcess, low, own}) CloseHandle(h);
    LocalFree(label.Label.Sid);
    SetEnvironmentVariableW(kTarget, nullptr);
    return code;
}

}  // namespace

// only runs inside the program started above
TEST_CASE("sends from below", "[.]") {
    wchar_t text[32] = {};
    if (!GetEnvironmentVariableW(kTarget, text, ARRAYSIZE(text))) ExitProcess(kNobodyAsked);
    ExitProcess(static_cast<DWORD>(sendText(reinterpret_cast<HWND>(_wcstoui64(text, nullptr, 10)), nullptr, kStatusText, "preset=Rock\n")));
}

TEST_CASE("a window with more rights hears a program with fewer") {
    WNDCLASSW c{};
    c.hInstance = GetModuleHandleW(nullptr);
    c.lpszClassName = L"AfinoRecadoDeTeste";
    c.lpfnWndProc = procedure;
    RegisterClassW(&c);
    const HWND w = CreateWindowExW(0, c.lpszClassName, nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, c.hInstance, nullptr);
    REQUIRE(w);
    g_heard.clear();
    // without permission windows drops the message, or this test would prove nothing
    CHECK(sendFromBelow(w) == static_cast<DWORD>(Sent::NoAnswer));
    CHECK(g_heard.empty());
    REQUIRE(hearEveryone(w));
    CHECK(sendFromBelow(w) == static_cast<DWORD>(Sent::Accepted));
    CHECK(g_heard == "preset=Rock\n");
    DestroyWindow(w);
}
