// the red bin that marks what cannot be taken back, for the menus and dialogs that windows itself draws
#pragma once
#include "windows_preferences.h"
#include <commctrl.h>
#include <iterator>

inline constexpr wchar_t kBinGlyph[] = L"\uE74D";

// the critical color of windows 11
inline COLORREF destructiveColor(bool dark) { return dark ? RGB(0xFF, 0x99, 0xA4) : RGB(0xC4, 0x2B, 0x1C); }

// one glyph of the icon font of windows, in 32 bits; menus want the color already multiplied by the alpha, icons do not
inline HBITMAP glyphBitmap(const wchar_t* glyph, int size, COLORREF color, bool multiplied) {
    BITMAPINFO info{};
    info.bmiHeader = {sizeof info.bmiHeader, size, -size, 1, 32, BI_RGB};
    void* bits = nullptr;
    const HBITMAP made = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!made) return nullptr;
    const HDC dc = CreateCompatibleDC(nullptr);
    const HGDIOBJ oldBitmap = SelectObject(dc, made);
    const HFONT font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe Fluent Icons");
    const HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    RECT all{0, 0, size, size};
    DrawTextW(dc, glyph, 1, &all, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP | DT_NOPREFIX);
    GdiFlush();
    // white on black says how much of each pixel is covered
    auto* pixel = static_cast<DWORD*>(bits);
    for (int i = 0; i < size * size; ++i) {
        const DWORD alpha = pixel[i] & 0xFF;
        const auto part = [&](DWORD c) { return multiplied ? c * alpha / 255 : c; };
        pixel[i] = alpha << 24 | part(GetRValue(color)) << 16 | part(GetGValue(color)) << 8 | part(GetBValue(color));
    }
    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(font);
    DeleteDC(dc);
    return made;
}

inline HICON glyphIcon(const wchar_t* glyph, int size, COLORREF color) {
    const HBITMAP picture = glyphBitmap(glyph, size, color, false), mask = CreateBitmap(size, size, 1, 1, nullptr);
    ICONINFO info{TRUE, 0, 0, mask, picture};
    const HICON icon = picture && mask ? CreateIconIndirect(&info) : nullptr;
    if (picture) DeleteObject(picture);
    if (mask) DeleteObject(mask);
    return icon;
}

// the buttons of a task dialog are real ones and take an icon like any other; without it, the dialog works the same
inline void markDestructive(HWND dialog, HICON icon, const wchar_t* label) {
    struct Search { HICON icon; const wchar_t* label; } search{icon, label};
    EnumChildWindows(dialog, [](HWND child, LPARAM p) -> BOOL {
        const auto& s = *reinterpret_cast<const Search*>(p);
        wchar_t kind[16] = L"", text[64] = L"";
        GetClassNameW(child, kind, static_cast<int>(std::size(kind)));
        GetWindowTextW(child, text, static_cast<int>(std::size(text)));
        if (_wcsicmp(kind, L"Button") == 0 && wcsncmp(text + wcsspn(text, L" "), s.label, wcslen(s.label)) == 0) SendMessageW(child, BM_SETIMAGE, IMAGE_ICON, reinterpret_cast<LPARAM>(s.icon));
        return TRUE;
    }, reinterpret_cast<LPARAM>(&search));
}
