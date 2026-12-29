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
    CHECK(soundPhrase(s, heardNow(s)) == "Som original");
}

TEST_CASE("a preset that only cuts does not promise a lower volume") {
    const TrayStatus s{true, true, false, "Fones", "Menos graves", {}, false};
    CHECK(soundPhrase(s, heardNow(s)) == "Sem mudança no volume");
}
