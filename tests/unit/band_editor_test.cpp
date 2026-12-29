#include "../../src/application/band_editor.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

namespace {
TrayStatus playingNow(const std::string& preset, const Mix& mix = {}) { return {true, true, false, "Fones", preset, mix}; }
bool sameSound(const Settings& a, const Settings& b) {
    if (std::fabs(a.preDb - b.preDb) > 0.001) return false;
    for (double hz = 20; hz < 20000; hz *= 1.1) if (std::fabs(curveDb(a.bands, a.count, hz) - curveDb(b.bands, b.count, hz)) > 0.001) return false;
    return true;
}
TrayStatus after(TrayStatus s, const Edit& e) {
    s.preset = e.preset;
    s.mix = e.mix;
    s.draft = e.draft;
    return s;
}
}  // namespace

TEST_CASE("a draft is read back as it was written") {
    const Draft draft{{{Kind::LowShelf, 105, 6, 0.71f}}, {{Kind::Bell, 3183.5f, -2.5f, 2}, false}, {{Kind::HighPass, 80, 0, 0.71f}}, {{Kind::Notch, 50, 0, 10}}, {{Kind::Bell, 1000, 0, 1}}};
    const auto back = parseDraft(formatDraft(draft));
    REQUIRE(back);
    CHECK(sameDraft(back, draft));
    CHECK_FALSE((*back)[1].on);
    CHECK(playing(*back).size() == 4);
    REQUIRE(parseDraft(""));
    CHECK(parseDraft("")->empty());
}

TEST_CASE("a draft that makes no sense is refused") {
    const std::string one = formatDraft({{{Kind::Bell, 1000, 3, 1}}});
    for (const std::string& text : {std::string("-"), std::string("x"), std::string("|"), one + "|", one + "||" + one, one + "|OFF PK Fc 100 Hz Gain 1 dB Q 1"}) {
        INFO(text);
        const auto draft = parseDraft(text);
        CHECK((!draft || text == one + "|"));
    }
    Draft many(kUserBands, DraftBand{{Kind::Bell, 1000, 3, 1}});
    CHECK(parseDraft(formatDraft(many)));
    many.push_back(many[0]);
    CHECK_FALSE(parseDraft(formatDraft(many)));
    CHECK((*parseDraft("ON PK Fc 90000 Hz Gain 99 dB Q 99"))[0].band.hz == 20000);
}

TEST_CASE("the numbers are written with a comma and read in the ways people type") {
    CHECK(hertz(105) == "105 Hz");
    CHECK(hertz(52.5f) == "52,5 Hz");
    CHECK(hertz(3200) == "3,2 kHz");
    CHECK(hertz(10000) == "10 kHz");
    CHECK(hertz(3180) == "3,18 kHz");
    CHECK(quality(0.71f) == "0,71");
    CHECK(quality(10) == "10,00");
    for (const char* text : {"3200", "3200 Hz", "3,2 kHz", "3.2k", "3,2", "3.200", "3,20 KHZ"}) {
        INFO(text);
        REQUIRE(readHertz(text));
        CHECK(std::lround(*readHertz(text)) == 3200);
    }
    CHECK(readHertz("5") == 20.0f);
    CHECK(readHertz("99 kHz") == 20000.0f);
    CHECK(readDecibels("−2,5 dB") == -2.5f);
    CHECK(readDecibels("-2.5") == -2.5f);
    CHECK(readDecibels("+30") == 24.0f);
    CHECK(readQuality("1,414") == 1.41f);
    CHECK(readQuality("0,01") == 0.1f);
    for (const char* text : {"", "-", "dB", "abc", "1,2,3", "3 m", "0", "-100", "9999999999999"}) {
        INFO(text);
        CHECK_FALSE(readHertz(text));
    }
    CHECK_FALSE(readDecibels("3k"));
    for (const float hz : {20.0f, 105.0f, 3180.0f, 20000.0f}) CHECK(std::fabs(*readHertz(hertz(hz)) - hz) < 0.01f);
}

TEST_CASE("every step changes the number until the limit") {
    float hz = 20, q = 0.1f;
    while (hz < 20000) { const float next = stepHertz(hz, 1); REQUIRE(next > hz); hz = next; }
    while (q < 10) { const float next = stepQuality(q, 1); REQUIRE(next > q); q = next; }
    CHECK(stepHertz(20000, 1) == 20000);
    CHECK(stepDecibels(23.8f, 1) == 24);
    CHECK(stepDecibels(0, -1) == -0.5f);
}

TEST_CASE("the first change keeps the sound of every preset, with any strength and tone") {
    for (const auto& p : factoryPresets()) for (const Mix mix : {Mix{}, Mix{50, 3, 0, -2}, Mix{0, 0, 1, 0}}) {
        INFO(p.name << " " << mix.strength);
        const TrayStatus s = playingNow(p.name, mix);
        const TrayStatus now = after(s, edited(s, shownBands(s, factoryPresets()), factoryPresets()));
        CHECK(now.mix.strength == 100);
        CHECK(sameSound(heardNow(s), heardNow(now)));
        CHECK(now.draft.has_value() == (mix.strength != 100 && strengthMatters(s)));
    }
}

TEST_CASE("the tone becomes filters without changing the sound") {
    const TrayStatus s = playingNow("Voz clara", {50, 3, 0, -2});
    const auto e = toneAsBands(s, factoryPresets());
    REQUIRE(e);
    CHECK(e->draft->size() == 5);
    CHECK_FALSE(hasTone(e->mix));
    CHECK(sameSound(heardNow(s), heardNow(after(s, *e))));
    TrayStatus full = s;
    full.draft = Draft(19, DraftBand{{Kind::Bell, 1000, 1, 1}});
    CHECK_FALSE(toneAsBands(full, factoryPresets()));
    CHECK(toneNote(s.mix) == "O tom do modo Simples soma a esta lista: graves +3,0 dB, agudos −2,0 dB.");
    CHECK(toneNote({}).empty());
}

TEST_CASE("an unmarked filter leaves the sound, and only it") {
    TrayStatus s = playingNow("Voz clara");
    s.draft = shownBands(s, factoryPresets());
    (*s.draft)[2].on = false;
    CHECK(heardNow(s).count == 2);
    s.draft = Draft{};
    CHECK(heardNow(s).count == 0);
    CHECK(isFlat(s, factoryPresets()));
    CHECK_FALSE(canSave(s, factoryPresets()));
}

TEST_CASE("a new filter goes where there is room") {
    CHECK(freeSpot({}) == 1000);
    CHECK(freeSpot({{{Kind::Bell, 1000, 0, 1}}}) == 141);
    CHECK(freeSpot({{{Kind::Bell, 1000, 0, 1}}, {{Kind::Bell, 141, 0, 1}}}) == 4470);
}

TEST_CASE("the curve makes room only when something is taller") {
    CHECK(curveRange({}, 6) == 12);
    CHECK(curveRange({{{Kind::Bell, 1000, -12, 1}}}, 6) == 12);
    CHECK(curveRange({{{Kind::Bell, 1000, -13, 1}}}, 6) == 24);
    CHECK(curveRange({}, 15) == 24);
}

TEST_CASE("undo brings back the filters lost by picking another preset") {
    History h;
    const Edit rock{"Rock", {}, {}}, changed{"Rock", {}, Draft{{{Kind::Bell, 100, 3, 1}}}}, jazz{"Jazz", {}, {}};
    h.see("Fones", rock);
    CHECK_FALSE(h.canUndo());
    CHECK_FALSE(h.canUndo("Fones", rock));
    CHECK(h.canUndo("Fones", changed));
    CHECK(h.see("Fones", changed));
    CHECK_FALSE(h.see("Fones", changed));
    h.see("Fones", jazz);
    CHECK(sameEdit(*h.undo(), changed));
    CHECK_FALSE(h.see("Fones", changed));  // the answer of the tray is not a new step
    CHECK(sameEdit(*h.undo(), rock));
    CHECK_FALSE(h.undo());
    CHECK(sameEdit(*h.redo(), changed));
    h.see("Fones", rock);
    CHECK_FALSE(h.canRedo());
    h.see("TV", jazz);  // another output has its own sound
    CHECK_FALSE(h.canUndo());
}

TEST_CASE("the filters of each output are kept in the file until they are saved or left behind") {
    Preferences p;
    const Draft draft{{{Kind::Bell, 1234.5f, -3, 2}, false}};
    p.silent.insert("{A}");
    p.edit("{A}", "Rock", {100, 2, 0, 0}, draft);
    CHECK(p.plays("{A}"));
    const Preferences back = parsePreferences(formatPreferences(p));
    REQUIRE(back.draftOf("{A}"));
    CHECK(sameDraft(*back.draftOf("{A}"), draft));
    CHECK(back.mixOf("{A}").bass == 2);
    p.pick("{A}", "Rock");
    CHECK(p.draftOf("{A}"));
    p.renamed("Rock", "Pedra");
    CHECK(p.draftOf("{A}"));
    p.pick("{A}", "Jazz");
    CHECK_FALSE(p.draftOf("{A}"));
    p.edit("{A}", "Meu", {}, draft);
    p.removed("Meu");
    CHECK_FALSE(p.draftOf("{A}"));
    p.edit("{A}", "Meu", {}, draft);
    p.saved("{A}", "Outro");
    CHECK_FALSE(p.draftOf("{A}"));
    p.edit("{A}", "Meu", {}, Draft{});
    REQUIRE(parsePreferences(formatPreferences(p)).draftOf("{A}"));
    CHECK(parsePreferences("{A}.FILTROS=x\n").drafts.empty());
}

TEST_CASE("the filters go between the window and the tray") {
    TrayStatus s = playingNow("Rock");
    CHECK_FALSE(parseStatus(formatStatus(s))->draft);
    for (const Draft& draft : {Draft{}, Draft(kUserBands, DraftBand{{Kind::HighShelf, 12345.678f, -12.3456f, 0.123456f}, false})}) {
        s.draft = draft;
        CHECK(formatStatus(s).size() < 4096);
        CHECK(sameDraft(parseStatus(formatStatus(s))->draft, draft));
        WindowRequest r{WindowRequest::Kind::Edit, "Rock"};
        r.mix.bass = 3;
        r.draft = draft;
        const auto back = parseRequest(formatRequest(r));
        REQUIRE(back);
        CHECK(back->kind == WindowRequest::Kind::Edit);
        CHECK(back->preset == "Rock");
        CHECK(back->mix.bass == 3);
        CHECK(sameDraft(back->draft, draft));
    }
    const auto none = parseRequest(formatRequest({WindowRequest::Kind::Edit, "Rock"}));
    REQUIRE(none);
    CHECK_FALSE(none->draft);
    for (const char* text : {"edit=Rock", "edit=Rock\t0;0;0;100", "edit=\t0;0;0;100\tnone", "edit=Rock\tx\tnone", "edit=Rock\t0;0;0;100\tlixo"}) {
        INFO(text);
        CHECK_FALSE(parseRequest(text));
    }
}
