// lets the python tests call the same code that runs on windows
#include "../src/presets.h"
#include <atomic>
#include <thread>
using namespace afino;
extern "C" {
void* novo(double rate, int ch, const Settings* s) { auto* e = new Engine; e->prepare(rate, ch, *s); return e; }
void fim(void* e) { delete static_cast<Engine*>(e); }
void muda(void* e, const Settings* s) { static_cast<Engine*>(e)->change(*s); }
void toca(void* e, const float* in, float* out, int n) { static_cast<Engine*>(e)->process(in, out, n); }
int quieto(void* e) { return static_cast<Engine*>(e)->silent(); }
double menor(void* e) { return static_cast<Engine*>(e)->lowestGain(); }
int tamanho() { return sizeof(Settings); }
int limpa(Settings* s) { return sanitize(*s); }
int quantos() { return factoryPresets().size(); }
const char* nome(int i) { return factoryPresets()[i].name; }
void monta(int i, float f, float g, float m, float a, Settings* s) { *s = build(factoryPresets()[i].bands, {f, g, m, a}); }
double pico(const Settings* s) { return peakDb(*s); }
int le(const char* t, Settings* s, int* skipped, float* pre) { auto r = parseText(t); *s = build(r.bands, {}); *skipped = r.skipped; *pre = r.hasPre ? r.preDb : 999; return r.bands.size(); }
// a writer and a reader at full speed: the reader must never see half of a change
int corrida(int rounds) {
    static Mailbox box; std::atomic<bool> stop{false}; int bad = 0, got = 0;
    std::thread t([&] { for (int i = 1; !stop; ++i) { Settings s; s.count = kMaxBands; const float v = 20 + i % 1000; for (auto& b : s.bands) { b.hz = v; b.gainDb = v / 100; } box.write(s); for (volatile int w = 0; w < 300; w = w + 1) {} } });
    uint32_t seen = 0; Settings s;
    for (int i = 0; i < rounds; ++i) if (box.read(s, seen)) { ++got; for (auto& b : s.bands) if (b.hz != s.bands[0].hz || b.gainDb != s.bands[0].hz / 100) { ++bad; break; } }
    stop = true; t.join(); return got < 1000 ? -1 : bad;
}
}
