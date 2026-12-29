#include "../../src/application/band_editor.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace afino;
using Catch::Approx;

TEST_CASE("the levels arrive as they left and strange ones are refused") {
    const auto l = parseLevels(formatLevels({-4.1f, -60, 3.2f}));
    REQUIRE(l);
    CHECK(l->left == Approx(-4.1f));
    CHECK(l->right == -60);
    CHECK(l->held == Approx(3.2f));
    CHECK(parseLevels("50;-9000;-1")->left == 0);
    CHECK(parseLevels("50;-9000;-1")->right == kQuietDb);
    CHECK(parseLevels("50;-9000;-1")->held == 0);
    for (const char* text : {"", "1;2", "1;2;3;4", "a;b;c", "1;2;3x"}) {
        INFO(text);
        CHECK_FALSE(parseLevels(text));
    }
    CHECK(peakToDb(1) == 0);
    CHECK(peakToDb(0) == kQuietDb);
    CHECK(peakToDb(0.5f) == Approx(-6.02).margin(0.01));
}

TEST_CASE("the bars go up at once and come down slowly") {
    Meters m;
    CHECK(m.left() == 0);
    m.see({0, -30, 0}, 0.066);
    CHECK(m.left() == 1);
    CHECK(m.right() == Approx(0.5));
    m.see({}, 0.5);
    CHECK(m.left() == Approx(0.75));
    m.see({}, 10);
    CHECK(m.left() == 0);
    CHECK(m.right() == 0);
}

TEST_CASE("the text under the meters stays long enough to be read") {
    Meters m;
    CHECK(metersText(m, true) == "Nada tocando agora.");
    m.see({-4.1f, -9, 0}, 0.066);
    CHECK(metersText(m, true) == "Pico na saída: −4,1 dB. Sem distorção.");
    // with the original sound there is nothing to say about what afino did
    CHECK(metersText(m, false) == "Pico na saída: −4,1 dB.");
    m.see({0, 0, 3.2f}, 0.066);
    for (int i = 0; i < 20; ++i) m.see({-10, -10, 0}, 0.066);
    CHECK(metersText(m, true) == "Pico na saída: 0,0 dB. O Afino segurou até 3,2 dB dos picos.");
    for (int i = 0; i < 20; ++i) m.see({-10, -10, 0}, 0.066);
    CHECK(metersText(m, true) == "Pico na saída: −10,0 dB. Sem distorção.");
    m.see({}, 3);
    CHECK(metersText(m, true) == "Nada tocando agora.");
}

TEST_CASE("the volume by hand takes the place of the automatic one") {
    const auto all = factoryPresets();
    TrayStatus s{true, true, false, "Fones", "Grave de referência"};
    CHECK(automaticPreGain(s, all) == Approx(-6).margin(0.1));
    CHECK(heardNow(s, all).preDb == automaticPreGain(s, all));
    CHECK(preGainAdvice(s, all).empty());
    s.preGain = -2.0f;
    CHECK(heardNow(s, all).preDb == -2);
    CHECK_FALSE(preGainAdvice(s, all).empty());
    CHECK(soundPhrase(s, heardNow(s, all)) == "Pré-ganho manual de −2,0 dB, escolhido no modo Avançado");
    CHECK(soundPhrase(s, heardNow(s, all), true) == "Pré-ganho manual de −2,0 dB");
    // starting from the automatic value, rounded as the screen shows it, is no reason for a warning
    s.preGain = parsePreGain(formatPreGain(automaticPreGain(s, all)));
    CHECK(preGainAdvice(s, all).empty());
    s.preGain = -9.0f;
    CHECK(preGainAdvice(s, all).empty());
}

TEST_CASE("the volume is typed as people write it and stays in the limits") {
    CHECK(readPreGain("-3,55") == Approx(-3.6).margin(0.06));
    CHECK(readPreGain("−30 dB") == -30);
    CHECK(readPreGain("99") == kHighestPreDb);
    CHECK(readPreGain("-99") == kLowestPreDb);
    CHECK_FALSE(readPreGain("alto"));
    CHECK_FALSE(readPreGain("3k"));
    CHECK(stepPreGain(-3, 1) == -2.5f);
    CHECK(stepPreGain(kHighestPreDb, 1) == kHighestPreDb);
}

TEST_CASE("the volume by hand is a step that can be undone and survives the other edits") {
    const auto all = factoryPresets();
    TrayStatus s{true, true, false, "Fones", "Rock"};
    History h;
    h.see(s.output, editOf(s));
    s.preGain = -3.0f;
    CHECK(h.see(s.output, editOf(s)));
    CHECK(edited(s, shownBands(s, all), all).preGain == s.preGain);
    const auto back = h.undo();
    REQUIRE(back);
    CHECK_FALSE(back->preGain);
    CHECK(h.redo()->preGain == s.preGain);
}
