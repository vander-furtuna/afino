// lets the python tests call the same code that runs on windows
#include "../../src/core/presets.h"
#include <atomic>
#include <chrono>
#include <thread>
using namespace afino;
extern "C" {
void* create(double rate, int ch, const Settings* s) { auto* e = new Engine; e->prepare(rate, ch, *s); return e; }
void destroy(void* e) { delete static_cast<Engine*>(e); }
void change(void* e, const Settings* s) { static_cast<Engine*>(e)->change(*s); }
void play(void* e, const float* in, float* out, int n) { static_cast<Engine*>(e)->process(in, out, n); }
int is_silent(void* e) { return static_cast<Engine*>(e)->silent(); }
double lowest_gain(void* e) { return static_cast<Engine*>(e)->lowestGain(); }
int settings_size() { return sizeof(Settings); }
int sanitize_settings(Settings* s) { return sanitize(*s); }
int preset_count() { return static_cast<int>(factoryPresets().size()); }
const char* preset_name(int i) { return factoryPresets()[i].name.c_str(); }
void build_preset(int i, float f, float g, float m, float a, Settings* s) { *s = build(factoryPresets()[i].bands, {f, g, m, a}); }
double peak_db(const Settings* s) { return peakDb(*s); }
int parse_text(const char* t, Settings* s, int* skipped, float* pre) { auto r = parseText(t); *s = build(r.bands, {}); *skipped = r.skipped; *pre = r.hasPre ? r.preDb : 999; return static_cast<int>(r.bands.size()); }
// a writer and a reader at full speed: the reader must never see half of a change
// gives how many were seen by halves, or -1 when too few arrived to judge
int race(int rounds) {
    static Mailbox box; std::atomic<bool> stop{false}; int bad = 0, got = 0;
    std::thread t([&] { for (int i = 1; !stop; ++i) { Settings s; s.count = kMaxBands; const float v = static_cast<float>(20 + i % 1000); for (auto& b : s.bands) { b.hz = v; b.gainDb = v / 100; } box.write(s); for (volatile int w = 0; w < 300; w = w + 1) {} if (i % 64 == 0) std::this_thread::yield(); } });
    uint32_t seen = 0; Settings s;
    // a fast reader can finish its rounds before the writer has said enough, so it goes on for up to thirty seconds
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    for (int i = 0; i < rounds || (got < 1000 && std::chrono::steady_clock::now() < limit); i += i < rounds) if (box.read(s, seen)) { ++got; for (auto& b : s.bands) if (b.hz != s.bands[0].hz || b.gainDb != s.bands[0].hz / 100) { ++bad; break; } } else if (i >= rounds) std::this_thread::yield();  // on a busy computer both may share one core
    stop = true; t.join(); return got < 1000 ? -1 : bad;
}
}
