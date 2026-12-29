#include "../../src/core/presets.h"
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <new>

// counts every allocation of this program, to prove the engine makes none while it plays
static std::atomic<long> g_allocations{0};
void* operator new(size_t n) {
    ++g_allocations;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

using namespace afino;

namespace {
std::vector<float> tone(uint32_t frames, float level) {
    std::vector<float> v(frames * 2);
    for (uint32_t i = 0; i < frames; ++i) v[i * 2] = v[i * 2 + 1] = level * static_cast<float>(std::sin(i * 0.05));
    return v;
}
}  // namespace

TEST_CASE("flat or off returns the sound untouched") {
    Settings s;
    SECTION("flat") {}
    SECTION("off") { s = build(factoryPresets()[11].bands, {}, false); }
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, s);
    const auto in = tone(4800, 0.9f);
    std::vector<float> out(in.size());
    engine->process(in.data(), out.data(), 4800);
    CHECK(in == out);
}

TEST_CASE("the limiter never goes over 0 dB") {
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, Settings{});
    auto sound = tone(4800, 4);
    engine->process(sound.data(), sound.data(), 4800);
    float peak = 0;
    for (const float x : sound) peak = std::fmax(peak, std::fabs(x));
    CHECK(peak <= 1.0000001f);
    CHECK(engine->lowestGain() < 0.3);
}

TEST_CASE("playing and changing settings allocate no memory") {
    const Settings a = build(factoryPresets()[11].bands, {}), b = build(factoryPresets()[16].bands, {});
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, a);
    auto sound = tone(480, 0.5f);
    const long before = g_allocations;
    for (int i = 0; i < 200; ++i) {
        if (i % 20 == 0) engine->change(i % 40 ? a : b);
        engine->process(sound.data(), sound.data(), 480);
    }
    const long after = g_allocations;
    CHECK(after == before);
}

TEST_CASE("a change of settings ends within 60 ms") {
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, Settings{});
    engine->change(build(factoryPresets()[11].bands, {}));
    auto sound = tone(480, 0.5f);
    CHECK(engine->changing());
    for (int i = 0; i < 6; ++i) engine->process(sound.data(), sound.data(), 480);
    CHECK_FALSE(engine->changing());
}

TEST_CASE("comparing plays the original sound at the volume of the preset") {
    for (const auto& p : factoryPresets()) {
        INFO(p.name);
        const Settings preset = build(p.bands, {}), original = originalAtSameVolume(preset);
        const auto engine = std::make_unique<Engine>();
        engine->prepare(48000, 2, original);
        const auto in = tone(4800, 0.5f);
        std::vector<float> out(in.size());
        engine->process(in.data(), out.data(), 4800);
        const double gain = std::pow(10.0, preset.preDb / 20.0);
        double worst = 0;
        for (size_t i = 0; i < in.size(); ++i) worst = std::fmax(worst, std::fabs(out[i] - in[i] * gain));
        CHECK(worst < 1e-6);
    }
}

TEST_CASE("comparing with the equalizer off leaves the sound untouched") {
    const Settings s = originalAtSameVolume(build(factoryPresets()[15].bands, {}, false));
    REQUIRE(s.preDb < -1);  // a preset that lowers the volume, or this would prove nothing
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, s);
    const auto in = tone(4800, 0.9f);
    std::vector<float> out(in.size());
    engine->process(in.data(), out.data(), 4800);
    CHECK(in == out);
}

namespace {
// after some time playing, the engine must sound like one that started with the last settings it received
double distanceFrom(Engine& engine, const Settings& last) {
    const auto expected = std::make_unique<Engine>();
    expected->prepare(48000, 2, last);
    const auto in = tone(480, 0.1f);
    std::vector<float> a(in.size()), b(in.size());
    for (int i = 0; i < 100; ++i) {
        engine.process(in.data(), a.data(), 480);
        expected->process(in.data(), b.data(), 480);
    }
    double worst = 0;
    for (size_t i = 0; i < a.size(); ++i) worst = std::fmax(worst, std::fabs(a[i] - b[i]));
    return worst;
}
}  // namespace

TEST_CASE("turning off with another curve does not leave the engine deaf") {
    // what the tray sends when it closes, and then when it opens again
    const Settings preset = build(factoryPresets()[16].bands, {});
    Settings goodbye;
    goodbye.on = 0;
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, preset);
    engine->change(goodbye);
    CHECK(distanceFrom(*engine, goodbye) == 0);
    CHECK_FALSE(engine->changing());
    engine->change(preset);
    CHECK(distanceFrom(*engine, preset) < 1e-5);
}

TEST_CASE("whatever order the settings arrive in, the last one plays") {
    std::srand(7);
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, Settings{});
    const auto in = tone(480, 0.1f);
    std::vector<float> out(in.size());
    double worst = 0;
    for (int round = 0; round < 100; ++round) {
        Settings last;
        for (int i = 0; i < 4; ++i) {
            last = build(factoryPresets()[std::rand() % factoryPresets().size()].bands, {}, std::rand() % 2 != 0);
            engine->change(last);
            for (int wait = std::rand() % 7; wait > 0; --wait) engine->process(in.data(), out.data(), 480);
        }
        worst = std::fmax(worst, distanceFrom(*engine, last));
    }
    CHECK(worst < 1e-5);
}

TEST_CASE("the engine says how much the limiter held in the last call, and not before it") {
    const auto engine = std::make_unique<Engine>();
    engine->prepare(48000, 2, Settings{});
    auto loud = tone(4800, 2);
    engine->process(loud.data(), loud.data(), 4800);
    CHECK(engine->recentGain() < 0.51);
    for (int i = 0; i < 20; ++i) {
        auto calm = tone(4800, 0.5f);
        engine->process(calm.data(), calm.data(), 4800);
    }
    CHECK(engine->recentGain() == 1);
    CHECK(engine->lowestGain() < 0.51);
}
