#include "../../src/core/settings.h"
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <memory>

using namespace afino;

TEST_CASE("settings out of range come back inside the limits") {
    Settings s;
    s.count = 1;
    s.preDb = 99;
    s.bands[0] = {Kind::Bell, 1, 100, 0};
    REQUIRE(sanitize(s));
    CHECK(s.preDb == 12);
    CHECK(s.bands[0].hz == 20);
    CHECK(s.bands[0].gainDb == 24);
    CHECK(s.bands[0].q == 0.1f);
}

TEST_CASE("a value that is not a number becomes the default") {
    Settings s;
    s.count = 1;
    s.preDb = std::numeric_limits<float>::quiet_NaN();
    s.bands[0].hz = std::numeric_limits<float>::infinity();
    REQUIRE(sanitize(s));
    CHECK(s.preDb == 0);
    CHECK(s.bands[0].hz == 1000);
}

TEST_CASE("an unknown layout is refused as a whole") {
    Settings s;
    SECTION("another version") { s.magic = 1; }
    SECTION("too many bands") { s.count = kMaxBands + 1; }
    SECTION("unknown filter") { s.count = 1; s.bands[0].kind = Kind::Count; }
    CHECK_FALSE(sanitize(s));
}

TEST_CASE("the mailbox delivers each change only once") {
    const auto box = std::make_unique<Mailbox>();
    Settings sent, got;
    uint32_t seen = 0;
    CHECK_FALSE(box->used());
    CHECK_FALSE(box->read(got, seen));
    sent.preDb = -3;
    box->write(sent);
    REQUIRE(box->read(got, seen));
    CHECK(got.preDb == -3);
    CHECK_FALSE(box->read(got, seen));
}
