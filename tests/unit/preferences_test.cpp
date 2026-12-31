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

TEST_CASE("tone and strength survive being written and read") {
    Preferences p;
    p.mixes["{ABC-1}"] = {85, 3.5f, 0, -12};
    p.mixes["{ABC-2}"] = {};
    const Preferences back = parsePreferences(formatPreferences(p));
    REQUIRE(back.mixes.size() == 1);
    CHECK(sameMix(back.mixOf("{ABC-1}"), {85, 3.5f, 0, -12}));
    CHECK(sameMix(back.mixOf("{ABC-2}"), {}));
    CHECK(back.presets.empty());
}

TEST_CASE("a strange tone is left out or brought back to the limits") {
    for (const char* text : {"", "1", "1;2;3", "1;2;3;x", "1;2;3;4;5", "a;b;c;d"}) {
        INFO(text);
        CHECK_FALSE(parseMix(text));
    }
    CHECK(sameMix(*parseMix("999;-999;5;400"), {100, 12, -12, 0.5f}));
}

TEST_CASE("a new preset clears the tone and keeps the strength") {
    Preferences p;
    p.mixes["{A}"] = {60, 3, 2, 1};
    p.choose("{A}", "Rock");
    CHECK(p.presets.at("{A}") == "Rock");
    CHECK(sameMix(p.mixOf("{A}"), {60, 0, 0, 0}));
}

TEST_CASE("picking a sound while the equalizer is off turns it on") {
    Preferences p;
    p.on = false;
    p.choose("{A}", "Rock");
    CHECK(p.on);
    p.on = false;
    p.adjust("{A}", {60, 3, 0, 0});
    CHECK(p.on);
    p.on = false;
    p.choose("{A}", "Rock");  // the same preset again keeps the tone
    CHECK(p.on);
    CHECK(sameMix(p.mixOf("{A}"), {60, 3, 0, 0}));
}

TEST_CASE("the switch of each output survives and only silences that one") {
    Preferences p;
    p.presets["{A}"] = "Rock";
    p.switchAt("{A}", false);
    const Preferences back = parsePreferences(formatPreferences(p));
    CHECK_FALSE(back.plays("{A}"));
    CHECK(back.plays("{B}"));
    CHECK(back.on);
    CHECK(back.presets == p.presets);
    p.switchAt("{A}", true);
    CHECK(p.plays("{A}"));
    CHECK(parsePreferences("{a}.DESLIGADA=0").plays("{A}"));
}

TEST_CASE("turning the equalizer on is always heard in the output in use") {
    Preferences p;
    p.switchAt("{A}", false);
    p.switchAt("{B}", false);
    p.toggle("{A}");
    CHECK(p.plays("{A}"));
    CHECK_FALSE(p.plays("{B}"));
    p.toggle("{A}");
    CHECK_FALSE(p.on);
    CHECK_FALSE(p.plays("{A}"));
    p.switchAt("{A}", false);
    p.choose("{A}", "Rock");
    CHECK(p.plays("{A}"));
}

TEST_CASE("a preset for another output does not turn everything on") {
    Preferences p;
    p.on = false;
    p.mixes["{A}"] = {60, 3, 2, 1};
    p.switchAt("{A}", false);
    p.chooseAt("{A}", "Rock");
    CHECK_FALSE(p.on);
    CHECK(p.presets.at("{A}") == "Rock");
    CHECK(sameMix(p.mixOf("{A}"), {60, 0, 0, 0}));
    p.on = true;
    CHECK(p.plays("{A}"));
}

TEST_CASE("the volume by hand is kept for each output until another preset is picked") {
    Preferences p;
    p.edit("{A}", "Rock", {}, std::nullopt, -3.5f);
    const Preferences back = parsePreferences(formatPreferences(p));
    CHECK(samePreGain(back.preGainOf("{A}"), -3.5f));
    CHECK_FALSE(back.preGainOf("{B}"));
    CHECK(parsePreferences("{a}.PREGANHO=9999").preGainOf("{A}") == kHighestPreDb);
    CHECK_FALSE(parsePreferences("{a}.PREGANHO=x").preGainOf("{A}"));
    p.choose("{A}", "Rock");
    CHECK(p.preGainOf("{A}"));
    p.choose("{A}", "Jazz");  // what was right for one curve can be too loud for another
    CHECK_FALSE(p.preGainOf("{A}"));
}
