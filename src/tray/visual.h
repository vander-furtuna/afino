// colours, fonts and the tuning fork, following the person's windows theme
#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
using std::min;
using std::max;
#include <objidl.h>
#include <gdiplus.h>
#include <string>

inline DWORD userNumber(const wchar_t* path, const wchar_t* name, DWORD fallback) {
    DWORD v = 0, size = sizeof v;
    return RegGetValueW(HKEY_CURRENT_USER, path, name, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS ? v : fallback;
}

struct Theme {
    COLORREF back, border, text, soft, selected, hover, accent, onAccent, line, fill, control, track, warning;
    bool dark = false;
};

inline constexpr wchar_t kPersonalize[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";

// windows keeps seven shades of the accent colour; its own controls use one for each theme
inline COLORREF accentFor(bool dark) {
    BYTE shades[32] = {};
    DWORD size = sizeof shades;
    const LSTATUS e = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette", RRF_RT_REG_BINARY, nullptr, shades, &size);
    if (e != ERROR_SUCCESS || size != sizeof shades) return dark ? RGB(0x60, 0xCD, 0xFF) : RGB(0x00, 0x5F, 0xB8);
    const BYTE* c = shades + (dark ? 1 : 4) * 4;
    return RGB(c[0], c[1], c[2]);
}

inline COLORREF mix(COLORREF a, COLORREF b, int percentOfA) {
    const auto one = [&](int x, int y) { return static_cast<BYTE>((x * percentOfA + y * (100 - percentOfA)) / 100); };
    return RGB(one(GetRValue(a), GetRValue(b)), one(GetGValue(a), GetGValue(b)), one(GetBValue(a), GetBValue(b)));
}

inline bool highContrast() {
    HIGHCONTRASTW h{};
    h.cbSize = sizeof h;
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof h, &h, 0) && (h.dwFlags & HCF_HIGHCONTRASTON);
}

inline Theme readTheme() {
    Theme t{};
    if (highContrast()) {
        const COLORREF back = GetSysColor(COLOR_WINDOW), text = GetSysColor(COLOR_WINDOWTEXT), strong = GetSysColor(COLOR_HIGHLIGHT);
        return {back, text, text, text, mix(strong, back, 30), mix(strong, back, 30), strong, GetSysColor(COLOR_HIGHLIGHTTEXT), text, back, back, text, text, false};
    }
    t.dark = !userNumber(kPersonalize, L"AppsUseLightTheme", 1);
    t.accent = accentFor(t.dark);
    if (t.dark) {
        t.back = RGB(0x2C, 0x2C, 0x2C); t.border = RGB(0x3A, 0x3A, 0x3A); t.text = RGB(255, 255, 255); t.soft = RGB(0xC8, 0xC8, 0xC8);
        t.selected = RGB(0x3A, 0x3A, 0x3A); t.hover = RGB(0x34, 0x34, 0x34); t.onAccent = RGB(0, 0, 0); t.line = RGB(0x4A, 0x4A, 0x4A);
        t.control = RGB(0x37, 0x37, 0x37); t.track = RGB(0x9A, 0x9A, 0x9A); t.warning = RGB(0xFC, 0xE1, 0x00);
    } else {
        t.back = RGB(0xFC, 0xFC, 0xFC); t.border = RGB(0xE5, 0xE5, 0xE5); t.text = RGB(0x1B, 0x1B, 0x1B); t.soft = RGB(0x5D, 0x5D, 0x5D);
        t.selected = RGB(0xE9, 0xE9, 0xE9); t.hover = RGB(0xF2, 0xF2, 0xF2); t.onAccent = RGB(255, 255, 255); t.line = RGB(0xD1, 0xD1, 0xD1);
        t.control = RGB(255, 255, 255); t.track = RGB(0x86, 0x86, 0x86); t.warning = RGB(0x9D, 0x5D, 0x00);
    }
    t.fill = mix(t.accent, t.back, t.dark ? 22 : 14);
    return t;
}

inline Gdiplus::Color solid(COLORREF c, BYTE alpha = 255) { return Gdiplus::Color(alpha, GetRValue(c), GetGValue(c), GetBValue(c)); }

inline void roundRect(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r) {
    const float d = r * 2;
    p.AddArc(x, y, d, d, 180, 90);
    p.AddArc(x + w - d, y, d, d, 270, 90);
    p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    p.AddArc(x, y + h - d, d, d, 90, 90);
    p.CloseFigure();
}

enum class IconState { On, Off, Repair };

// the tray icon is drawn at the exact size the taskbar asks for
inline HICON trayIcon(IconState state, int size) {
    using namespace Gdiplus;
    const bool contrast = highContrast(), dark = !contrast && !userNumber(kPersonalize, L"SystemUsesLightTheme", 0);
    const COLORREF plain = contrast ? GetSysColor(COLOR_WINDOWTEXT) : dark ? RGB(255, 255, 255) : RGB(0x1B, 0x1B, 0x1B);
    const COLORREF ink = state == IconState::On ? (contrast ? GetSysColor(COLOR_HIGHLIGHT) : accentFor(dark)) : plain;
    Bitmap picture(size, size, PixelFormat32bppARGB);
    HICON icon = nullptr;
    {
        Graphics g(&picture);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        // whole pixels keep the prongs solid; a stroke that falls between two pixels looks thin and pale
        const float s = size / 20.0f, w = max(2.0f, std::round(2.8f * s)), half = w / 2, middle = size / 2.0f;
        const float side = std::round(4.5f * s - half) + half, top = std::round(2.4f * s - half) + half, bend = 8 * s;
        Pen pen(solid(ink), w);
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        GraphicsPath fork;
        fork.AddLine(middle - side, top, middle - side, bend);
        fork.AddArc(middle - side, bend - side, 2 * side, 2 * side, 180, -180);
        fork.AddLine(middle + side, bend, middle + side, top);
        g.DrawPath(&pen, &fork);
        g.DrawLine(&pen, middle, bend + side, middle, 17.7f * s);
        if (state == IconState::Off) {
            // a gap around the slash keeps it readable at 16 pixels
            const float slash = max(1.5f, 2 * s);
            Pen gap(Color(0, 0, 0, 0), slash + 2 * s);
            g.SetCompositingMode(CompositingModeSourceCopy);
            g.DrawLine(&gap, 2.5f * s, 17.5f * s, 17.5f * s, 2.5f * s);
            g.SetCompositingMode(CompositingModeSourceOver);
            pen.SetWidth(slash);
            g.DrawLine(&pen, 2.8f * s, 17.2f * s, 17.2f * s, 2.8f * s);
        } else if (state == IconState::Repair) {
            const float d = 10.5f * s, x = size - d, y = size - d;
            SolidBrush clear(Color(0, 0, 0, 0)), badge(solid(RGB(0xFF, 0xC8, 0x3D)));
            g.SetCompositingMode(CompositingModeSourceCopy);
            g.FillEllipse(&clear, x - 1.3f * s, y - 1.3f * s, d + 2.6f * s, d + 2.6f * s);
            g.SetCompositingMode(CompositingModeSourceOver);
            g.FillEllipse(&badge, x, y, d, d);
            Pen mark(Color(255, 0x1B, 0x1B, 0x1B), max(1.3f, 1.7f * s));
            g.DrawLine(&mark, x + d / 2, y + d * 0.2f, x + d / 2, y + d * 0.58f);
            g.DrawLine(&mark, x + d / 2, y + d * 0.68f, x + d / 2, y + d * 0.84f);
        }
    }
    picture.GetHICON(&icon);
    return icon;
}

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

inline HFONT makeFont(int pixels, int weight) {
    static const wchar_t* const name = haveFont(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    return CreateFontW(-pixels, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, name);
}
