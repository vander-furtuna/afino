#include "../../src/application/engine_outputs.h"
#include "fake_registry.h"
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace afino;

namespace {

const std::wstring kState = L"SOFTWARE\\Afino", kGuid = L"{4444}";
using Before = std::map<std::wstring, FakeRegistry::Values>;

bool fits(Slot s) { return s == Slot::Single || s == Slot::List; }

struct World {
    FakeRegistry r;
    EngineOutputs engine{r, kState};
    World() { r.open(kRender); }
    void output(const std::wstring& guid) { r.open(std::wstring(kRender) + L"\\" + guid); }
    // tells windows where the effect is, like the installer of a driver does
    void install(const std::wstring& effect) { r.open(std::wstring(kEffects) + L"\\" + effect); }
    void text(const std::wstring& guid, const std::wstring& name, const std::wstring& v) { r.open(fxPath(guid)); r.set(fxPath(guid), name, textValue(v)); install(v); }
    void missing(const std::wstring& guid, const std::wstring& name, const std::vector<std::wstring>& v) { r.open(fxPath(guid)); r.set(fxPath(guid), name, listValue(v)); }
    void list(const std::wstring& guid, const std::wstring& name, const std::vector<std::wstring>& v) { missing(guid, name, v); for (const auto& e : v) install(e); }
    // everything except our own notes
    Before snapshot() const { Before b = r.keys; b.erase(kState); return b; }
};

}  // namespace

// the three cases below walk through every mix, so they report once at the end instead of thousands of times
TEST_CASE("installing, changing stage and removing restores every mix of values") {
    int runs = 0, different = 0;
    for (int m = 0; m < 256; ++m) for (int odd = 0; odd < 3; ++odd) for (const int stage : kStages) {
        World w;
        w.output(kGuid);
        w.text(L"{other}", fx(7), L"{keep}");
        w.list(L"{other}", fx(15), {L"{keep2}"});
        if (m) {
            w.r.open(fxPath(kGuid));
            int bit = 0;
            for (const int f : {5, 6, 7}) if (m >> bit++ & 1) w.text(kGuid, fx(f), L"{one" + std::to_wstring(f) + L"}");
            for (const int f : {13, 14, 15}) if (m >> bit++ & 1) {
                if (odd == 0) w.list(kGuid, fx(f), {L"{a" + std::to_wstring(f) + L"}", L"{b}"});
                else if (odd == 1) w.text(kGuid, fx(f), L"{sz}");
                else w.list(kGuid, fx(f), {});
            }
            if (m >> bit++ & 1) w.text(kGuid, fx(1), L"{old}");
            if (m >> bit++ & 1) for (const int f : kStages) w.list(kGuid, kModes + std::to_wstring(f), {L"{mode}"});
        }
        const Before before = w.snapshot();
        const Slot s = w.engine.findSlot(kGuid, stage);
        if (!fits(s)) continue;
        ++runs;
        bool ok = w.engine.attach(kGuid, s, stage) && w.engine.findSlot(kGuid, 7) == Slot::Ours;
        if (s == Slot::List && (m >> (stage - 5) & 1) && !(m >> (stage - 2) & 1)) {
            const auto joined = textsOf(w.r.value(fxPath(kGuid), fx(stage + 8)));
            ok = ok && joined.size() == 2 && joined[1] == kEngineClsid;
        }
        ok = ok && w.engine.detachAll();
        w.engine.forget(kGuid);
        const Slot next = w.engine.findSlot(kGuid, 6);
        if (fits(next)) ok = ok && w.engine.attach(kGuid, next, 6) && w.engine.detachAll();
        if (!ok || w.snapshot() != before) { ++different; UNSCOPED_INFO("mix " << m << ", kind " << odd << ", stage " << stage); }
    }
    CHECK(different == 0);
    CHECK(runs == 2142);
}

TEST_CASE("three outputs at once go back to what they were") {
    const std::vector<std::wstring> all = {L"{a}", L"{b}", L"{c}"};
    int different = 0;
    for (int m = 0; m < 4096; ++m) {
        World w;
        for (int g = 0; g < 3; ++g) {
            const int b = m >> (g * 4) & 15;
            w.output(all[g]);
            if (b & 1) w.text(all[g], fx(7), L"{x}");
            if (b & 2) w.list(all[g], fx(15), {L"{y}"});
            if (b & 4) w.list(all[g], fx(14), {L"{z}"});
            if (b & 8) w.list(all[g], kModes + std::to_wstring(7), {L"{m}"});
        }
        const Before before = w.snapshot();
        bool ok = true;
        const auto put = [&](const std::wstring& guid, int stage) {
            const Slot s = w.engine.findSlot(guid, stage);
            if (fits(s)) ok = w.engine.attach(guid, s, stage) && ok;
        };
        for (const auto& guid : all) put(guid, 7);
        ok = w.engine.detachAll(all[1]) && ok;
        w.engine.forget(all[1]);
        put(all[1], 6);
        ok = w.engine.detachAll() && ok;
        if (!ok || w.snapshot() != before) { ++different; UNSCOPED_INFO("mix " << m); }
    }
    CHECK(different == 0);
}

TEST_CASE("a driver that rewrites the output after us keeps what is its own") {
    int runs = 0, different = 0;
    const auto fill = [](World& w, int b) {
        w.output(kGuid);
        if (b & 1) w.text(kGuid, fx(7), L"{x}");
        if (b & 2) w.list(kGuid, fx(15), {L"{y}"});
        if (b & 4) w.text(kGuid, fx(5), L"{z}");
        if (b & 8) for (const int n : kStages) w.list(kGuid, kModes + std::to_wstring(n), {(b & 3) ? kDefaultMode : L"{m}"});
    };
    for (int m = 0; m < 32; ++m) for (int d = 0; d < 16; ++d) for (const int stage : kStages) for (const bool repair : {false, true}) {
        World w;
        fill(w, m & 15);
        const Slot s = w.engine.findSlot(kGuid, stage);
        if (!fits(s)) continue;
        ++runs;
        bool ok = w.engine.attach(kGuid, s, stage);
        const auto notes = w.r.keys[kState];
        w.r.keys.clear();
        w.r.open(kRender);
        fill(w, d);
        w.r.open(kState);
        w.r.keys[kState] = notes;
        const Before before = w.snapshot();
        if (repair) {
            ok = w.engine.detachAll(kGuid) && ok;
            w.engine.forget(kGuid);
            const Slot again = w.engine.findSlot(kGuid, stage);
            if (fits(again)) ok = w.engine.attach(kGuid, again, stage) && ok;
        }
        ok = w.engine.detachAll() && ok;
        if (!ok || w.snapshot() != before) { ++different; UNSCOPED_INFO("before " << m << ", driver " << d << ", stage " << stage << ", repair " << repair); }
    }
    CHECK(different == 0);
    CHECK(runs == 2560);
}

TEST_CASE("stopping at any write of an installation can still be undone") {
    const bool hasList = GENERATE(false, true);
    const int writes = GENERATE(Catch::Generators::range(0, 9));
    World w;
    w.output(kGuid);
    if (hasList) w.list(kGuid, fx(15), {L"{y}"});
    const Before before = w.snapshot();
    w.r.failAfter = writes;
    const bool attached = w.engine.attach(kGuid, w.engine.findSlot(kGuid, 7), 7);
    w.r.failAfter = -1;
    INFO("writes that worked: " << writes << ", attached: " << attached);
    CHECK(w.engine.detachAll());
    // an empty key can stay when the failure came before the note about it
    Before after = w.snapshot();
    if (!before.contains(fxPath(kGuid)) && after.contains(fxPath(kGuid)) && after[fxPath(kGuid)].empty()) after.erase(fxPath(kGuid));
    CHECK(after == before);
}

TEST_CASE("removes only from the requested output") {
    World w;
    for (const wchar_t* g : {L"{a}", L"{b}"}) { w.output(g); REQUIRE(w.engine.attach(g, Slot::Single, 7)); }
    REQUIRE(w.engine.detachAll(L"{A}"));
    CHECK(w.engine.findSlot(L"{a}", 7) == Slot::Single);
    CHECK(w.engine.findSlot(L"{b}", 7) == Slot::Ours);
}

TEST_CASE("notices when a driver took the engine out") {
    World w;
    w.output(kGuid);
    REQUIRE(w.engine.attach(kGuid, Slot::Single, 7));
    REQUIRE(w.engine.installed() == std::vector<std::pair<std::wstring, int>>{{kGuid, 7}});
    CHECK_FALSE(w.engine.lostEngine(kGuid, 7));
    SECTION("replaced the value") { w.text(kGuid, fx(7), L"{driver}"); }
    SECTION("made a list, which hides the value") { w.list(kGuid, fx(15), {L"{driver}"}); }
    SECTION("deleted the key") { w.r.keys.erase(fxPath(kGuid)); }
    CHECK(w.engine.lostEngine(kGuid, 7));
}

TEST_CASE("stays out of a list whose effects were never installed") {
    World w;
    const auto driver = [&] {
        w.missing(kGuid, fx(13), {L"{gone1}"});
        w.missing(kGuid, fx(14), {L"{gone2}"});
        w.missing(kGuid, kModes + std::to_wstring(5), {kDefaultMode});
    };
    w.output(kGuid);
    driver();
    const Before before = w.snapshot();
    for (const int stage : kStages) {
        INFO("stage " << stage);
        REQUIRE(w.engine.findSlot(kGuid, stage) == Slot::Single);
        REQUIRE(w.engine.attach(kGuid, Slot::Single, stage));
        CHECK(textsOf(w.r.value(fxPath(kGuid), fx(stage))) == std::vector<std::wstring>{kEngineClsid});
        CHECK(w.r.value(fxPath(kGuid), fx(13)) == before.at(fxPath(kGuid)).at(fx(13)));
        CHECK(w.r.value(fxPath(kGuid), fx(14)) == before.at(fxPath(kGuid)).at(fx(14)));
        driver();  // windows writes the lists again when the headphones come back
        CHECK_FALSE(w.engine.lostEngine(kGuid, stage));
        REQUIRE(w.engine.detachAll());
        w.engine.forget(kGuid);
        CHECK(w.snapshot() == before);
    }
}

TEST_CASE("joins the list when windows can find an effect of the maker") {
    World w;
    w.output(kGuid);
    w.missing(kGuid, fx(13), {L"{gone}"});
    w.missing(kGuid, fx(14), {L"{maker}"});
    SECTION("in the list of windows") { w.install(L"{maker}"); }
    SECTION("through a device of the driver") { w.r.set(fxPath(kGuid), L"{maker},100", textValue(L"device")); }
    CHECK(w.engine.findSlot(kGuid, 6) == Slot::List);
}

TEST_CASE("a missing effect that gets installed later hides the engine") {
    World w;
    w.output(kGuid);
    w.missing(kGuid, fx(13), {L"{late}"});
    const Before before = w.snapshot();
    REQUIRE(w.engine.attach(kGuid, w.engine.findSlot(kGuid, 5), 5));
    REQUIRE_FALSE(w.engine.lostEngine(kGuid, 5));
    w.install(L"{late}");
    CHECK(w.engine.lostEngine(kGuid, 5));
    REQUIRE(w.engine.detachAll());
    w.engine.forget(kGuid);
    CHECK(w.engine.findSlot(kGuid, 5) == Slot::List);
    CHECK(w.snapshot().at(fxPath(kGuid)) == before.at(fxPath(kGuid)));
}
