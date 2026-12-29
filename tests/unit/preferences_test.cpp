#include "../../src/core/preferences.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("preferences survive being written and read") {
    Preferences p;
    p.on = false;
    p.shortcut = Shortcut::None;
    p.presets["{ABC-1}"] = "Clássica";
    const Preferences back = parsePreferences(formatPreferences(p));
    CHECK_FALSE(back.on);
    CHECK(back.shortcut == Shortcut::None);
    CHECK(back.presets == p.presets);
}

TEST_CASE("an empty file gives the defaults") {
    const Preferences p = parsePreferences("");
    CHECK(p.on);
    CHECK(p.shortcut == Shortcut::CtrlAltF9);
    CHECK(p.presets.empty());
}

TEST_CASE("a strange line is skipped and the rest counts") {
    const Preferences p = parsePreferences("sem igual\r\n=nada\r\natalho=9\r\natalho=x\r\nnovo=1\r\nligado=0\r\n{abc}=Rock");
    CHECK_FALSE(p.on);
    CHECK(p.shortcut == Shortcut::CtrlAltF9);
    REQUIRE(p.presets.size() == 1);
    CHECK(p.presets.at("{ABC}") == "Rock");
}

TEST_CASE("the shortcut each person already saved keeps its meaning") {
    CHECK(parsePreferences("atalho=0").shortcut == Shortcut::CtrlAltE);
    CHECK(parsePreferences("atalho=1").shortcut == Shortcut::CtrlAltF9);
    CHECK(parsePreferences("atalho=2").shortcut == Shortcut::None);
}
