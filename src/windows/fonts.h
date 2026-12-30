// the fonts of windows, which change from version 10 to 11
#pragma once
#include <windows.h>

inline bool haveFont(const wchar_t* name) {
    HDC dc = GetDC(nullptr);
    LOGFONTW f{};
    f.lfCharSet = DEFAULT_CHARSET;
    lstrcpynW(f.lfFaceName, name, LF_FACESIZE);
    bool found = false;
    EnumFontFamiliesExW(dc, &f, [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM p) { *reinterpret_cast<bool*>(p) = true; return 0; }, reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, dc);
    return found;
}

// windows 10 has no fluent icons, and its own font draws the same symbols at the same codes
inline constexpr const wchar_t* kIconFonts[] = {L"Segoe Fluent Icons", L"Segoe MDL2 Assets"};

inline constexpr wchar_t kBinGlyph[] = L"\uE74D";
inline constexpr wchar_t kOpenGlyph[] = L"\uE8A7";  // a square with an arrow going out

inline HFONT makeIconFont(int pixels) {
    static const wchar_t* const name = haveFont(kIconFonts[0]) ? kIconFonts[0] : kIconFonts[1];
    return CreateFontW(-pixels, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, name);
}
