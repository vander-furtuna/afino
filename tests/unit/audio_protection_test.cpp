#include "../../src/application/audio_protection.h"
#include "fake_registry.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

using namespace afino;
using Restored = AudioProtection::Restored;

namespace {
const std::wstring kState = L"SOFTWARE\\Afino";
std::optional<uint32_t> now(const FakeRegistry& r) { return numberOf(r.value(kAudio, kProtected)); }
}  // namespace

TEST_CASE("the protection goes back exactly to what it was") {
    FakeRegistry r;
    r.open(kAudio);
    const int before = GENERATE(-1, 0, 1);  // -1: the value did not exist
    if (before >= 0) r.set(kAudio, kProtected, numberValue(before));
    const auto original = r.keys[kAudio];
    AudioProtection p(r, kState);
    REQUIRE(p.turnOff());
    CHECK(p.isOff());
    REQUIRE(p.turnOff());  // installing again must not forget how it was
    CHECK(p.restore(false) == Restored::Done);
    CHECK(r.keys[kAudio] == original);
}

TEST_CASE("the switch stays on when another effect needs it") {
    FakeRegistry r;
    AudioProtection p(r, kState);
    REQUIRE(p.turnOff());
    CHECK(p.restore(true) == Restored::KeptForOther);
    CHECK(now(r) == 1u);
}

TEST_CASE("a failed write is reported") {
    FakeRegistry r;
    AudioProtection p(r, kState);
    REQUIRE(p.turnOff());
    r.failAfter = 0;
    CHECK(p.restore(false) == Restored::Failed);
    CHECK_FALSE(p.turnOff());
}
