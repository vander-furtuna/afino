#include "../../src/application/preset_details.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("every preset says where it comes from and what it is for") {
    for (const auto& p : factoryPresets()) {
        INFO(p.name);
        const auto d = presetDetails(p);
        CHECK_FALSE(d.origin.empty());
        CHECK(d.about.size() > 5);
        CHECK(d.about.back() == '.');
        // a professional one that lost its source would fall back to the text of the quick ones
        CHECK((d.origin == "Afino") == (p.kind == PresetKind::Quick));
        // the android license asks for the credit
        CHECK((d.about.find("Android Open Source Project") != std::string::npos) == (p.kind == PresetKind::Traditional));
    }
}

TEST_CASE("a preset of the person is never taken for one of ours") {
    CHECK(presetDetails(Library::make("Fone da sala", {{Kind::Bell, 1000, 3, 1}})).origin == "Seu");
}

TEST_CASE("the filters are counted and the pre-gain is the one that plays") {
    CHECK(filtersText({"Plano", "", {}, PresetKind::Flat}) == "Nenhum filtro");
    for (const auto& p : factoryPresets()) {
        if (p.name == "Grave de referência") CHECK(filtersText(p) == "1 filtro, pré-ganho de −6,0 dB");
        if (p.name == "Voz clara") CHECK(filtersText(p) == "3 filtros, pré-ganho de −3,0 dB");
    }
}
