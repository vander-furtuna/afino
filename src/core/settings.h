// the settings the engine receives: fixed size, checked on arrival, no text
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace afino {

enum class Kind : uint32_t { Bell, LowShelf, HighShelf, HighPass, LowPass, Notch, Count };

struct Band {
    Kind kind = Kind::Bell;
    float hz = 1000, gainDb = 0, q = 0.71f;
};

constexpr uint32_t kUserBands = 20, kToneBands = 3, kMaxBands = kUserBands + kToneBands;
constexpr float kLowestPreDb = -60, kHighestPreDb = 12;
constexpr uint32_t kMagic = 0x32464141;  // changes when the layout changes

struct Settings {
    uint32_t magic = kMagic;
    uint32_t on = 1;
    uint32_t limiter = 1;
    uint32_t owned = 0;  // plays only while the app that sent it is alive
    float preDb = 0;
    uint32_t count = 0;
    Band bands[kMaxBands];
};
static_assert(std::is_trivially_copyable_v<Settings> && sizeof(Settings) % 4 == 0);

// anything out of range comes back inside the limits, and a wrong layout is refused
inline bool sanitize(Settings& s) {
    if (s.magic != kMagic || s.count > kMaxBands) return false;
    const auto keep = [](float& v, float low, float high, float fallback) {
        if (!std::isfinite(v)) v = fallback;
        v = v < low ? low : v > high ? high : v;
    };
    s.on = s.on != 0;
    s.limiter = s.limiter != 0;
    s.owned = s.owned != 0;
    keep(s.preDb, kLowestPreDb, kHighestPreDb, 0);
    for (uint32_t i = 0; i < s.count; ++i) {
        Band& b = s.bands[i];
        if (static_cast<uint32_t>(b.kind) >= static_cast<uint32_t>(Kind::Count)) return false;
        keep(b.hz, 20, 20000, 1000);
        keep(b.gainDb, -24, 24, 0);
        keep(b.q, 0.1f, 10, 0.71f);
    }
    return true;
}

// one writer, many readers; a reader that arrives in the middle of a write just tries later
class Mailbox {
public:
    void write(const Settings& s) {
        uint32_t words[kWords];
        std::memcpy(words, &s, sizeof s);
        const uint32_t odd = sequence_.load(std::memory_order_relaxed) | 1u;
        sequence_.store(odd, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        for (uint32_t i = 0; i < kWords; ++i) words_[i].store(words[i], std::memory_order_relaxed);
        sequence_.store(odd + 1, std::memory_order_release);
    }

    bool used() const { return sequence_.load(std::memory_order_relaxed) != 0; }

    // true only when there is something newer than what the reader has seen
    bool read(Settings& s, uint32_t& seen) const {
        const uint32_t before = sequence_.load(std::memory_order_acquire);
        if (before == seen || (before & 1)) return false;
        uint32_t words[kWords];
        for (uint32_t i = 0; i < kWords; ++i) words[i] = words_[i].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (sequence_.load(std::memory_order_relaxed) != before) return false;
        seen = before;
        Settings got;
        std::memcpy(&got, words, sizeof got);
        if (!sanitize(got)) return false;
        s = got;
        return true;
    }

private:
    static constexpr uint32_t kWords = sizeof(Settings) / 4;
    std::atomic<uint32_t> sequence_;
    std::atomic<uint32_t> words_[kWords];
};
static_assert(std::atomic<uint32_t>::is_always_lock_free);

}  // namespace afino
