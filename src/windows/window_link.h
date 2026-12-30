// carries short texts between the window and the tray, with messages that only reach programs of the same person
#pragma once
#include "system.h"
#include <optional>

inline constexpr ULONG_PTR kRequestText = 0x41465231, kStatusText = 0x41465331, kLibraryText = 0x41464C31, kDevicesText = 0x41464F31, kLevelsText = 0x41464D31;  // AFR1, AFS1, AFL1, AFO1 and AFM1
inline constexpr size_t kLongestText = 4096, kLongestLibrary = 256 * 1024;
inline constexpr wchar_t kReceiverClass[] = L"AfinoJanelaRecado";

enum class Sent { Accepted, Refused, NoAnswer };

inline Sent sendText(HWND to, HWND from, ULONG_PTR kind, const std::string& text) {
    COPYDATASTRUCT data{kind, static_cast<DWORD>(text.size()), const_cast<char*>(text.data())};
    DWORD_PTR answer = 0;
    // a stuck program must not hold this one
    if (!SendMessageTimeoutW(to, WM_COPYDATA, reinterpret_cast<WPARAM>(from), reinterpret_cast<LPARAM>(&data), SMTO_ABORTIFHUNG, 500, &answer)) return Sent::NoAnswer;
    return answer ? Sent::Accepted : Sent::Refused;
}

// windows blocks messages from a normal program to one running as administrator, and either side may be that one
// only this message is let in, and the text is checked on arrival as any other
inline bool hearEveryone(HWND w) { return ChangeWindowMessageFilterEx(w, WM_COPYDATA, MSGFLT_ALLOW, nullptr); }

inline std::optional<std::string> receivedText(LPARAM message, ULONG_PTR kind) {
    const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(message);
    if (!data || data->dwData != kind || !data->lpData || data->cbData > (kind == kLibraryText || kind == kDevicesText ? kLongestLibrary : kLongestText)) return std::nullopt;
    return std::string(static_cast<const char*>(data->lpData), data->cbData);
}

inline bool isReceiver(HWND w) {
    wchar_t name[ARRAYSIZE(kReceiverClass) + 1] = {};
    return GetClassNameW(w, name, ARRAYSIZE(name)) && !wcscmp(name, kReceiverClass);
}
