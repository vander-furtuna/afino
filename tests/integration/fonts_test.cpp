// the icons have to exist in the font of windows 11 and in the one of windows 10
#include "../../src/windows/destructive.h"
#include <catch2/catch_test_macros.hpp>
#include <iterator>

TEST_CASE("the icons drawn by hand exist in the icon fonts of windows 10 and 11") {
    HDC dc = CreateCompatibleDC(nullptr);
    int found = 0;
    for (const wchar_t* name : kIconFonts) {
        if (!haveFont(name)) continue;
        ++found;
        const HFONT font = CreateFontW(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, name);
        const HGDIOBJ old = SelectObject(dc, font);
        const wchar_t used[] = {kBinGlyph[0], kOpenGlyph[0]};
        WORD at[std::size(used)] = {};
        GetGlyphIndicesW(dc, used, static_cast<int>(std::size(used)), at, GGI_MARK_NONEXISTING_GLYPHS);
        for (const WORD one : at) CHECK(one != 0xFFFF);
        SelectObject(dc, old);
        DeleteObject(font);
    }
    CHECK(found > 0);
    DeleteDC(dc);
}

TEST_CASE("the icon font is one that this windows has") {
    const HFONT font = makeIconFont(16);
    LOGFONTW made{};
    REQUIRE(GetObjectW(font, sizeof made, &made));
    CHECK(haveFont(made.lfFaceName));
    CHECK_FALSE(haveFont(L"Afino has no font with this name"));
    DeleteObject(font);
}
