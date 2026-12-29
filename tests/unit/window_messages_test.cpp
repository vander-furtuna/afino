#include "../../src/application/window_messages.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;
using Ask = WindowRequest::Kind;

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
    CHECK(parseRequest(formatRequest({}))->kind == Ask::Hello);
    const auto choose = parseRequest(formatRequest({Ask::Choose, "Clássica"}));
    REQUIRE(choose);
    CHECK(choose->kind == Ask::Choose);
    CHECK(choose->preset == "Clássica");
    for (const bool on : {true, false}) {
        const auto change = parseRequest(formatRequest({Ask::Switch, "", on}));
        REQUIRE(change);
        CHECK(change->kind == Ask::Switch);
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

TEST_CASE("tone, strength and comparison cross between the programs") {
    const auto s = parseStatus(formatStatus({true, true, false, "Fones", "Rock", {70, -1.5f, 0, 4}, true}));
    REQUIRE(s);
    CHECK(sameMix(s->mix, {70, -1.5f, 0, 4}));
    CHECK(s->comparing);
    const auto change = parseRequest(formatRequest({Ask::Change, "", false, {70, -1.5f, 0, 4}}));
    REQUIRE(change);
    CHECK(change->kind == Ask::Change);
    CHECK(sameMix(change->mix, {70, -1.5f, 0, 4}));
    const auto compare = parseRequest(formatRequest({Ask::Compare, "", true}));
    REQUIRE(compare);
    CHECK(compare->kind == Ask::Compare);
    CHECK(compare->on);
    CHECK_FALSE(parseRequest("mix=1;2"));
}

TEST_CASE("requests about the presets of the person cross between the programs") {
    const auto save = parseRequest(formatRequest({Ask::Save, "Meu = fone"}));
    REQUIRE(save);
    CHECK(save->kind == Ask::Save);
    CHECK(save->preset == "Meu = fone");
    const auto rename = parseRequest(formatRequest({Ask::Rename, "Antes", false, {}, "Depois & já"}));
    REQUIRE(rename);
    CHECK(rename->kind == Ask::Rename);
    CHECK(rename->preset == "Antes");
    CHECK(rename->newName == "Depois & já");
    const auto remove = parseRequest(formatRequest({Ask::Remove, "Meu"}));
    REQUIRE(remove);
    CHECK(remove->kind == Ask::Remove);
    for (const char* text : {"save=", "remove=", "rename=", "rename=a", "rename=a\t", "rename=\tb"}) CHECK_FALSE(parseRequest(text));
    TrayStatus s{true, true, false, "Fones", "Rock"};
    CHECK(windowNotice(TrayLink::Connected, s).empty());
    s.unsaved = true;
    CHECK(parseStatus(formatStatus(s))->unsaved);
    CHECK_FALSE(windowNotice(TrayLink::Connected, s).empty());
}
