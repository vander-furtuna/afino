#include "../../src/application/ten_bands.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

namespace {
TrayStatus playingNow(const std::string& preset, const Mix& mix = {}) { return {true, true, false, "Fones", preset, mix}; }
TrayStatus after(TrayStatus s, const Edit& e) {
    s.preset = e.preset;
    s.mix = e.mix;
    s.draft = e.draft;
    return s;
}
double farthest(const TrayStatus& a, const TrayStatus& b, const std::vector<Preset>& all = factoryPresets()) {
    const Settings x = heardNow(a, all), y = heardNow(b, all);
    double most = 0;
    for (double hz = 30; hz < 16000; hz *= 1.05) most = std::fmax(most, std::fabs(curveDb(x.bands, x.count, hz) - curveDb(y.bands, y.count, hz)));
    return most;
}
}  // namespace

TEST_CASE("the ten bands come close to every preset, also with strength and tone") {
    for (const auto& p : factoryPresets()) for (const Mix mix : {Mix{}, Mix{50, 3, 0, -2}}) {
        const TrayStatus s = playingNow(p.name, mix);
        const Ten ten = tenOf(s, factoryPresets());
        const TrayStatus now = after(s, withTen(s, ten, factoryPresets()));
        INFO(p.name << " " << mix.strength << " " << farthest(s, now));
        CHECK(ten.fits);
        CHECK(farthest(s, now) < 1.6);
        CHECK(now.mix.strength == 100);
        CHECK_FALSE(hasTone(now.mix));
        CHECK(ten.exact == (p.bands.empty() && !hasTone(mix)));
    }
}

TEST_CASE("the cut of a preset goes on playing beside the ten") {
    const TrayStatus s = playingNow("Voz clara");
    const Ten ten = tenOf(s, factoryPresets());
    REQUIRE(ten.others.size() == 1);
    CHECK(ten.others[0].band.kind == Kind::HighPass);
    CHECK(tenNote(s, ten).find("Mais 1 filtro continua") != std::string::npos);
    CHECK(withTen(s, ten, factoryPresets()).draft->size() == 11);
}

TEST_CASE("moving one band leaves the others where they were") {
    TrayStatus s = playingNow("Rock");
    Ten ten = tenOf(s, factoryPresets());
    const TenGains before = ten.gain;
    ten.gain[3] = -7.3f;
    s = after(s, withTen(s, ten, factoryPresets()));
    const Ten now = tenOf(s, factoryPresets());
    CHECK(now.exact);
    CHECK(tenNote(s, now).empty());
    for (size_t i = 0; i < kTen; ++i) CHECK(now.gain[i] == (i == 3 ? -7.3f : before[i]));
}

TEST_CASE("a preset saved from the ten opens with the same sliders") {
    Library mine;
    TrayStatus s = playingNow("Plano");
    Ten ten;
    ten.gain = {3, 0, -1.5f, 0, 0, 12, 0, 0, 0, -4.2f};
    s = after(s, withTen(s, ten, factoryPresets()));
    REQUIRE(mine.save("Meu", frozen(bandsNow(s, factoryPresets()), s.mix)));
    const auto all = mine.all();
    const Ten back = tenOf(playingNow("Meu"), all);
    CHECK(back.exact);
    CHECK(back.gain == ten.gain);
}

TEST_CASE("filters added in the advanced mode are kept, and too many cuts do not fit") {
    TrayStatus s = playingNow("Plano");
    Ten ten;
    ten.gain[0] = 2;
    s = after(s, withTen(s, ten, factoryPresets()));
    s.draft->push_back({{Kind::Bell, 3000, -4, 3}});
    s.draft->push_back({{Kind::Bell, 5000, -4, 3}, false});
    const Ten now = tenOf(s, factoryPresets());
    CHECK(now.exact);
    CHECK(now.others.size() == 2);
    CHECK(tenNote(s, now) == "Mais 1 filtro continua tocando junto. Veja no modo Avançado.");
    CHECK(sameDraft(withTen(s, now, factoryPresets()).draft, s.draft));

    s.draft = Draft(11, DraftBand{{Kind::Notch, 50, 0, 10}});
    CHECK_FALSE(tenOf(s, factoryPresets()).fits);
    s.draft = Draft(20, DraftBand{{Kind::Bell, 700, 1, 1}, false});
    CHECK(tenOf(s, factoryPresets()).fits);
}

TEST_CASE("a flat preset with everything back at zero has no changes") {
    TrayStatus s = playingNow("Plano");
    CHECK_FALSE(withTen(s, {}, factoryPresets()).draft);
    s.mix.bass = 4;
    CHECK(tenOf(s, factoryPresets()).gain[0] > 3);
    CHECK(withTen(playingNow("Rock"), {}, factoryPresets()).draft);
}

TEST_CASE("the tone moved after the ten goes into them") {
    TrayStatus s = playingNow("Plano");
    Ten ten;
    ten.gain[5] = 6;
    s = after(s, withTen(s, ten, factoryPresets()));
    s.mix.bass = 4;
    const Ten now = tenOf(s, factoryPresets());
    CHECK_FALSE(now.exact);
    CHECK(farthest(s, after(s, withTen(s, now, factoryPresets()))) < 1);
}
