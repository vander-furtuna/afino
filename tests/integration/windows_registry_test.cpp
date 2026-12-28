// the real windows registry, in a corner of the current user that each test makes and removes
#include "../../src/application/engine_outputs.h"
#include "../../src/windows/windows_registry.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

namespace {

struct Corner {
    const std::wstring top = L"Software\\AfinoTests-" + std::to_wstring(GetCurrentProcessId());
    WindowsRegistry r{HKEY_CURRENT_USER, top + L"\\"};
    Corner() { RegDeleteTreeW(HKEY_CURRENT_USER, top.c_str()); }
    ~Corner() { RegDeleteTreeW(HKEY_CURRENT_USER, top.c_str()); }
};

}  // namespace

TEST_CASE("values come back the same from the real registry") {
    Corner c;
    bool created = false;
    CHECK(c.r.probe(L"a") == KeyState::Missing);
    REQUIRE(c.r.open(L"a", &created));
    CHECK(created);
    REQUIRE(c.r.open(L"a", &created));
    CHECK_FALSE(created);
    REQUIRE(c.r.set(L"a", L"text", textValue(L"olá")));
    REQUIRE(c.r.set(L"a", L"list", listValue({L"{1}", L"{2}"})));
    REQUIRE(c.r.set(L"a", L"number", numberValue(1793)));
    CHECK(textsOf(c.r.value(L"a", L"text")) == std::vector<std::wstring>{L"olá"});
    CHECK(textsOf(c.r.value(L"a", L"list")) == std::vector<std::wstring>{L"{1}", L"{2}"});
    CHECK(numberOf(c.r.value(L"a", L"number")) == 1793u);
    CHECK(c.r.names(L"a").size() == 3);
    CHECK_FALSE(c.r.value(L"a", L"nothing"));
}

TEST_CASE("writing to a key that is gone fails and makes no other") {
    Corner c;
    CHECK_FALSE(c.r.set(L"gone", L"x", numberValue(1)));
    CHECK_FALSE(c.r.erase(L"gone", L"x"));
    CHECK(c.r.probe(L"gone") == KeyState::Missing);
}

TEST_CASE("deletes only a key that became empty") {
    Corner c;
    REQUIRE(c.r.open(L"a\\b"));
    REQUIRE(c.r.removeIfEmpty(L"a"));
    CHECK(c.r.probe(L"a") == KeyState::Found);
    REQUIRE(c.r.removeIfEmpty(L"a\\b"));
    CHECK(c.r.probe(L"a\\b") == KeyState::Missing);
}

TEST_CASE("an output without FxProperties ends without it again") {
    Corner c;
    const std::wstring guid = L"{4444}";
    REQUIRE(c.r.open(std::wstring(kRender) + L"\\" + guid));
    EngineOutputs engine(c.r, L"SOFTWARE\\Afino");
    REQUIRE(engine.attach(guid, engine.findSlot(guid, 7), 7));
    CHECK(engine.findSlot(guid, 7) == Slot::Ours);
    CHECK(engine.detachAll());
    CHECK(c.r.probe(fxPath(guid)) == KeyState::Missing);
}
