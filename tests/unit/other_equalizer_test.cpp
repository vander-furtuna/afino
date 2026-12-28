#include "../../src/application/other_equalizer.h"
#include "fake_registry.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("Equalizer APO is found by its own key") {
    FakeRegistry r;
    r.open(L"SOFTWARE\\EqualizerAPO2");
    CHECK_FALSE(hasEqualizerApo(r));
    r.open(kEqualizerApo);
    const auto before = r.keys;
    CHECK(hasEqualizerApo(r));
    CHECK(r.keys == before);  // looking changes nothing
}
