#include "../../src/application/simple_mode.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("numbers are written as people read them in portuguese") {
    CHECK(decibels(0) == "0,0 dB");
    CHECK(decibels(3.5f) == "+3,5 dB");
    CHECK(decibels(-0.5f) == "−0,5 dB");
    CHECK(decibels(-12) == "−12,0 dB");
    CHECK(percent(85) == "85%");
}

TEST_CASE("the curve on the screen is what plays") {
    TrayStatus s{true, true, false, "Fones", "Grave de referência", {}, false};
    CHECK(heardNow(s).count == 1);
    CHECK(soundPhrase(s, heardNow(s)) == "Volume reduzido em 6,0 dB para não distorcer");
    s.mix.bass = 3;
    CHECK(heardNow(s).count == 2);
    s.comparing = true;
    CHECK(heardNow(s).count == 0);
    CHECK(soundPhrase(s, heardNow(s)) == "Ouvindo sem efeito");
    s.on = false;
    CHECK(heardNow(s).count == 0);
    CHECK(soundPhrase(s, heardNow(s)) == "Som original, só nesta saída");
    s.everywhere = false;
    CHECK(soundPhrase(s, heardNow(s)) == "Som original");
}

TEST_CASE("a preset that only cuts does not promise a lower volume") {
    const TrayStatus s{true, true, false, "Fones", "Menos graves", {}, false};
    CHECK(soundPhrase(s, heardNow(s)) == "Sem mudança no volume");
}

TEST_CASE("strength is only offered when the preset has something to scale") {
    for (const auto& p : factoryPresets()) {
        INFO(p.name);
        TrayStatus s{true, true, false, "Fones", p.name, {}, false};
        const bool flat = p.kind == PresetKind::Flat;
        CHECK(strengthMatters(s) != flat);
        CHECK(strengthText(s) == (flat ? "Sem preset" : "100%"));
        // where it is offered, moving it must change what plays
        const Settings full = heardNow(s);
        s.mix.strength = 50;
        CHECK((heardNow(s).preDb != full.preDb || curveDb(heardNow(s).bands, heardNow(s).count, 60) != curveDb(full.bands, full.count, 60)
               || curveDb(heardNow(s).bands, heardNow(s).count, 14000) != curveDb(full.bands, full.count, 14000)) != flat);
    }
}

TEST_CASE("only a sound that changes something and fits can be saved") {
    Library l;
    TrayStatus s{true, true, false, "Fones", "Plano", {}, false};
    CHECK_FALSE(canSave(s, l.all()));
    s.mix.bass = 2;
    CHECK(canSave(s, l.all()));
    s.ready = false;
    CHECK_FALSE(canSave(s, l.all()));
    s.ready = true;
    REQUIRE(l.save("Cheio", std::vector<Band>(20, Band{Kind::Bell, 1000, 1, 1})));
    s.preset = "Cheio";
    CHECK_FALSE(canSave(s, l.all()));
    s.mix.bass = 0;
    CHECK(canSave(s, l.all()));
    CHECK(heardNow(s, l.all()).count == 20);
    REQUIRE(l.save("Só corte", {{Kind::Notch, 50, 0, 10}}));
    s.preset = "Só corte";
    CHECK(strengthText(s, l.all()) == "Sem efeito");
}
