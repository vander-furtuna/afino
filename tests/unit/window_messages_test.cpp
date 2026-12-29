#include "../../src/application/window_messages.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;
using Kind = WindowRequest::Kind;

TEST_CASE("the status arrives as it left") {
    const auto s = parseStatus(formatStatus({true, true, false, "Fones (Realtek) = A", "Sala hi-fi 1974"}));
    REQUIRE(s);
    CHECK(s->on);
    CHECK(s->ready);
    CHECK_FALSE(s->repair);
    CHECK(s->output == "Fones (Realtek) = A");
    CHECK(s->preset == "Sala hi-fi 1974");
}

TEST_CASE("a status cut short is not believed") {
    const std::string whole = formatStatus({true, true, false, "Fones", "Rock"});
    CHECK_FALSE(parseStatus(whole.substr(0, whole.find("preset"))));
    CHECK_FALSE(parseStatus(""));
}

TEST_CASE("an output name with a line break cannot pretend to be another line") {
    const auto s = parseStatus(formatStatus({false, false, false, "Fones\non=1\nready=1", "Rock"}));
    REQUIRE(s);
    CHECK_FALSE(s->on);
    CHECK_FALSE(s->ready);
}

TEST_CASE("the requests arrive as they left") {
    CHECK(parseRequest(formatRequest({}))->kind == Kind::Hello);
    const auto choose = parseRequest(formatRequest({Kind::Choose, "Clássica"}));
    REQUIRE(choose);
    CHECK(choose->kind == Kind::Choose);
    CHECK(choose->preset == "Clássica");
    for (const bool on : {true, false}) {
        const auto change = parseRequest(formatRequest({Kind::Switch, "", on}));
        REQUIRE(change);
        CHECK(change->kind == Kind::Switch);
        CHECK(change->on == on);
    }
}

TEST_CASE("a strange request is refused") {
    for (const char* text : {"", "hello", "choose=", "switch=2", "delete=1", "\n\n"}) {
        INFO(text);
        CHECK_FALSE(parseRequest(text));
    }
}

TEST_CASE("the window only stays quiet when the preset can really play") {
    const TrayStatus fine{true, true, false, "Fones", "Rock"};
    CHECK(windowNotice(TrayLink::Connected, fine).empty());
    CHECK_FALSE(windowNotice(TrayLink::Missing, fine).empty());
    CHECK_FALSE(windowNotice(TrayLink::OtherVersion, fine).empty());
    CHECK_FALSE(windowNotice(TrayLink::Connected, {true, false, false, "Fones", "Rock"}).empty());
    CHECK_FALSE(windowNotice(TrayLink::Connected, {true, true, true, "Fones", "Rock"}).empty());
    CHECK_FALSE(windowNotice(TrayLink::Connected, {true, false, false, "", "Plano"}).empty());
}
