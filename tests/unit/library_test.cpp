#include "../../src/application/preset_groups.h"
#include "../../src/application/simple_mode.h"
#include "../../src/core/library.h"
#include "../../src/core/preferences.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

namespace {
bool sameBands(const std::vector<Band>& a, const std::vector<Band>& b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size() * sizeof(Band)) == 0);
}
const std::vector<Band> kOne = {{Kind::Bell, 1000, 3, 1}};
}  // namespace

TEST_CASE("every preset saved with tone and strength sounds the same afterwards") {
    for (const auto& p : factoryPresets())
        for (const Mix& mix : {Mix{}, Mix{85, 3.5f, 0, -2}, Mix{0, 0, 1, 0}}) {
            INFO(p.name);
            const Settings before = build(p.bands, mix);
            Library l;
            if (!l.save("Meu", frozen(p.bands, mix))) { CHECK(before.count == 0); continue; }
            const Library back = parseLibrary(formatLibrary(l));
            REQUIRE(back.own.size() == 1);
            CHECK(sameBands(back.own[0].bands, l.own[0].bands));
            const Settings after = build(back.own[0].bands, {});
            CHECK(std::fabs(after.preDb - before.preDb) < 1e-4);
            for (const double hz : {25.0, 100.0, 1000.0, 5000.0, 15000.0})
                CHECK(std::fabs(curveDb(after.bands, after.count, hz) - curveDb(before.bands, before.count, hz)) < 1e-4);
        }
}

TEST_CASE("names are checked before anything is saved") {
    Library l;
    CHECK(l.problem("  ") == NameProblem::Empty);
    CHECK(l.problem("rock") == NameProblem::Factory);
    CHECK(l.problem(std::string(41, 'a')) == NameProblem::TooLong);
    std::string accents;
    for (int i = 0; i < 40; ++i) accents += "é";
    CHECK(l.problem(accents) == NameProblem::None);
    CHECK(l.save("  Meu\tfone ", kOne));
    CHECK(l.own[0].name == "Meu fone");
    CHECK(l.problem("MEU FONE") == NameProblem::Taken);
    CHECK_FALSE(l.save("Plano", kOne));
    CHECK_FALSE(l.save("Vazio", {}));
    CHECK_FALSE(l.save("Demais", std::vector<Band>(21, kOne[0])));
    CHECK(l.own.size() == 1);
}

TEST_CASE("saving over a name changes its sound and keeps its place") {
    Library l;
    l.save("A", kOne);
    l.save("B", kOne);
    CHECK(l.save("a", {{Kind::Notch, 50, 0, 10}}));
    REQUIRE(l.own.size() == 2);
    CHECK(l.own[0].name == "a");
    CHECK(l.own[0].bands[0].kind == Kind::Notch);
}

TEST_CASE("renaming and removing follow the outputs that use the preset") {
    Library l;
    l.save("A", kOne);
    l.save("B", kOne);
    CHECK_FALSE(l.rename("A", "b"));
    CHECK_FALSE(l.rename("C", "D"));
    CHECK(l.rename("A", "a"));
    CHECK(l.rename("a", "Novo"));
    Preferences p;
    p.presets = {{"{1}", "A"}, {"{2}", "Rock"}};
    p.renamed("A", "Novo");
    CHECK(p.presets["{1}"] == "Novo");
    CHECK(p.presets["{2}"] == "Rock");
    CHECK(l.remove("Novo"));
    CHECK_FALSE(l.remove("Novo"));
    p.mixes["{1}"] = {60, 2, 0, 0};
    p.removed("Novo");
    CHECK(p.presets.count("{1}") == 0);
    CHECK(sameMix(p.mixOf("{1}"), {60, 0, 0, 0}));
}

TEST_CASE("after saving, tone and strength start over and the equalizer stays as it was") {
    Preferences p;
    p.on = false;
    p.mixes["{1}"] = {60, 2, 0, 0};
    p.saved("{1}", "Meu");
    CHECK(p.presets["{1}"] == "Meu");
    CHECK(sameMix(p.mixOf("{1}"), {}));
    CHECK_FALSE(p.on);
}

TEST_CASE("a file edited by hand keeps what makes sense") {
    const Library l = parseLibrary("lixo\n[Rock]\nFilter 1: ON PK Fc 100 Hz Gain 3 dB Q 1\n[Bom]\r\nFilter 1: ON PK Fc 100 Hz Gain 300 dB Q 1\r\n[Vazio]\n[bom]\nFilter 1: ON PK Fc 9 Hz Gain 1 dB Q 1\n[Com ] dentro]\nFilter 1: ON NO Fc 50 Hz\n");
    REQUIRE(l.own.size() == 2);
    CHECK(l.own[0].name == "Bom");
    CHECK(l.own[0].bands[0].gainDb == 24);
    CHECK(l.own[1].name == "Com ] dentro");
}

TEST_CASE("there is a limit, and all of them fit in it") {
    Library l;
    for (size_t i = 0; i < kMostOwnPresets; ++i) REQUIRE(l.save(std::to_string(i), kOne));
    CHECK(l.problem("mais um") == NameProblem::NoRoom);
    CHECK_FALSE(l.save("mais um", kOne));
    CHECK(l.save("3", kOne));
    CHECK(parseLibrary(formatLibrary(l)).own.size() == kMostOwnPresets);
}

TEST_CASE("the presets of the person have their own group, only when there are some") {
    Library l;
    CHECK(presetGroups(l.all()).size() == 4);
    l.save("Meu", kOne);
    const auto groups = presetGroups(l.all());
    REQUIRE(groups.size() == 5);
    CHECK(std::string(groups[1].name) == "Meus presets");
    CHECK(groups[1].presets == std::vector<size_t>{factoryPresets().size()});
}

TEST_CASE("a copy has the same filters and never replaces another preset") {
    Library l;
    CHECK(l.copyName("Rock") == "Rock (cópia)");
    REQUIRE(l.duplicate("Rock", l.copyName("Rock")));
    REQUIRE(l.own.size() == 1);
    CHECK(sameBands(l.own[0].bands, presetNamed("Rock", factoryPresets())->bands));
    CHECK(l.copyName("Rock") == "Rock (cópia 2)");
    CHECK(l.copyName("Rock (cópia)") == "Rock (cópia 2)");
    CHECK_FALSE(l.duplicate("Jazz", "rock (cópia)"));
    CHECK_FALSE(l.duplicate("Jazz", "Rock"));
    CHECK_FALSE(l.duplicate("não existe", "Outro"));
    CHECK_FALSE(l.duplicate("Plano", "Outro"));  // there is nothing to copy
    CHECK(l.duplicate("Rock (cópia)", "Outro"));
}

TEST_CASE("the name of a copy fits even when the original is long and accented") {
    Library l;
    std::string name;
    for (size_t i = 0; i < kLongestName; ++i) name += "ã";
    REQUIRE(l.save(name, kOne));
    const std::string copy = l.copyName(name);
    CHECK(l.problem(copy) == NameProblem::None);
    CHECK(copy.ends_with("ã (cópia)"));
    REQUIRE(l.duplicate(name, copy));
    CHECK(l.problem(l.copyName(name)) == NameProblem::None);
    CHECK(l.copyName(name) != copy);
}
