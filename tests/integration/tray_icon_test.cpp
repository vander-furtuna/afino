// draws the tray icon as the taskbar asks for it and looks at the pixels
#include "../../src/tray/visual.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstdlib>
#include <vector>

namespace {
struct Drawing {
    Drawing() { Gdiplus::GdiplusStartupInput in; Gdiplus::GdiplusStartup(&token, &in, nullptr); }
    ~Drawing() { Gdiplus::GdiplusShutdown(token); }
    ULONG_PTR token = 0;
};

// how see-through each pixel of one row is, from 0 to 255
std::vector<int> row(HICON icon, int size, int y) {
    ICONINFO info{};
    REQUIRE(GetIconInfo(icon, &info));
    BITMAPINFO b{};
    b.bmiHeader = {sizeof(BITMAPINFOHEADER), size, -size, 1, 32, BI_RGB, 0, 0, 0, 0, 0};
    std::vector<DWORD> pixels(size * size);
    HDC dc = GetDC(nullptr);
    const int lines = GetDIBits(dc, info.hbmColor, 0, size, pixels.data(), &b, DIB_RGB_COLORS);
    ReleaseDC(nullptr, dc);
    DeleteObject(info.hbmColor);
    DeleteObject(info.hbmMask);
    REQUIRE(lines == size);
    std::vector<int> alpha;
    for (int x = 0; x < size; ++x) alpha.push_back(pixels[y * size + x] >> 24);
    return alpha;
}
}  // namespace

TEST_CASE("the prongs of the tray icon are solid and at least two pixels thick") {
    const Drawing drawing;
    const int size = GENERATE(16, 20, 24, 28, 32, 40, 48);
    CAPTURE(size);
    const HICON icon = trayIcon(IconState::On, size);
    REQUIRE(icon);
    const auto alpha = row(icon, size, size * 3 / 10);
    DestroyIcon(icon);
    // windows rounds an edge pixel by up to an eighth in some sizes, which nobody sees
    int solid = 0, half = 0;
    for (const int a : alpha) { solid += a >= 220; half += a > 35 && a < 220; }
    CHECK(solid >= 4);
    CHECK(solid >= size / 5);
    CHECK(half == 0);
    for (int x = 0; x < size; ++x) CHECK(std::abs(alpha[x] - alpha[size - 1 - x]) <= 35);  // both sides look the same
    CHECK(alpha[size / 2] == 0);  // and there is still a gap between them
}
