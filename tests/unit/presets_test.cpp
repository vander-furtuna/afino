#include "../../src/core/presets.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <set>

using namespace afino;

TEST_CASE("the 17 presets have unique names and none goes over 0 dB") {
    std::set<std::string> names;
    for (const auto& p : factoryPresets()) {
        INFO(p.name);
        CHECK(names.insert(p.name).second);
        const Settings s = build(p.bands, {});
        CHECK(s.count == p.bands.size());
        for (const double rate : {44100.0, 48000.0, 96000.0}) CHECK(s.preDb + peakDb(s, rate) <= 0.001);
    }
    CHECK(names.size() == 17);
}

TEST_CASE("strength scales the preset and leaves the tone alone") {
    const Settings s = build({{Kind::LowShelf, 105, 10, 0.71f}}, {50, 3, 0, -2});
    REQUIRE(s.count == 3);
    CHECK(s.bands[0].gainDb == 5);
    CHECK(s.bands[1].gainDb == 3);
    CHECK(s.bands[2].gainDb == -2);
}

TEST_CASE("only 20 user bands get in") {
    CHECK(build(std::vector<Band>(30, Band{Kind::Bell, 1000, 1, 1}), {}).count == kUserBands);
}

TEST_CASE("reads the text of Equalizer APO and AutoEq") {
    const Imported r = parseText("Preamp: -6.2 dB\r\nFilter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.71\r\nFilter 2: OFF PK Fc 99 Hz Gain 1 dB Q 1\n# nota\nCopy: L=R\nFilter 3: ON NO Fc 50 Hz\n");
    CHECK(r.hasPre);
    CHECK(r.preDb == Catch::Approx(-6.2));
    REQUIRE(r.bands.size() == 2);
    CHECK(r.bands[0].kind == Kind::LowShelf);
    CHECK(r.bands[1].kind == Kind::Notch);
    CHECK(r.bands[1].q == 10);
    CHECK(r.skipped == 1);
}
