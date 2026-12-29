#include "../../src/application/preset_file.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("every preset leaves in a file and comes back the same") {
    for (const Preset& p : factoryPresets()) {
        INFO(p.name);
        const std::string text = presetText(p);
        const PresetFile back = readPreset(text, "arquivo");
        CHECK(back.name == p.name);
        CHECK(back.skipped == 0);
        CHECK(back.changed == 0);
        REQUIRE(back.bands.size() == p.bands.size());
        for (size_t i = 0; i < p.bands.size(); ++i) CHECK(formatBand(back.bands[i]) == formatBand(p.bands[i]));
        const Imported read = parseText(text);
        CHECK(read.hasPre);
        CHECK(read.preDb <= build(p.bands, {}).preDb + 0.001f);
        CHECK(read.preDb > build(p.bands, {}).preDb - 0.11f);
    }
    CHECK(presetText(factoryPresets()[0]).find("Preamp: 0.0 dB") != std::string::npos);
}

TEST_CASE("the file of autoeq gives the name of the headphone") {
    const PresetFile f = readPreset("Preamp: -6.1 dB\nFilter 1: ON LSC Fc 105 Hz Gain 5.5 dB Q 0.70\nFilter 2: ON PK Fc 3200 Hz Gain -2.5 dB Q 2.00\n", "Fone de teste ParametricEQ");
    CHECK(f.name == "Fone de teste");
    CHECK(f.bands.size() == 2);
    CHECK(importAdvice(f) == "2 filtros. O som não muda até você usar o preset.");
}

TEST_CASE("the person knows what did not come from the file") {
    const PresetFile f = readPreset("Channel: L\r\nFilter: ON PK Fc 100 Hz Gain 40 dB Q 1\r\nGraphicEQ: 25 0; 40 1\r\n", "a");
    CHECK(f.skipped == 2);
    CHECK(f.changed == 1);
    CHECK(f.channels);
    REQUIRE(f.bands.size() == 1);
    CHECK(f.bands[0].gainDb == 24);
    const std::string text = importAdvice(f);
    for (const char* part : {"1 filtro.", "2 linhas ficaram de fora", "1 filtro passava", "separa os canais"}) CHECK(text.find(part) != std::string::npos);
    CHECK_FALSE(readPreset("Channel: all\nFilter: ON PK Fc 100 Hz Gain 4 dB Q 1", "a").channels);
    CHECK(readPreset("nada aqui", "a").bands.empty());
}

TEST_CASE("the name of the file is one that windows accepts") {
    CHECK(fileNameFor("Rock") == "Rock");
    CHECK(fileNameFor("AC/DC: ao vivo?") == "AC-DC- ao vivo-");
    CHECK(fileNameFor("fim...") == "fim");
    CHECK(fileNameFor("...") == "Preset");
}

TEST_CASE("the name from a file becomes one that is free") {
    Library l;
    const std::vector<Band> one = {{Kind::Bell, 1000, 3, 1}};
    CHECK(l.freeName("Fone") == "Fone");
    CHECK(l.freeName("Rock") == "Rock (cópia)");
    CHECK(l.freeName(" \t") == "Preset importado");
    std::string big;
    for (int i = 0; i < 60; ++i) big += "é";
    CHECK(l.problem(l.freeName(big)) == NameProblem::None);
    REQUIRE(l.add("Fone", one));
    CHECK_FALSE(l.add("fone", one));
    CHECK_FALSE(l.add("Rock", one));
    CHECK(l.freeName("Fone") == "Fone (cópia)");
}
