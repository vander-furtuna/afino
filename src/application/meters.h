// the meters of the advanced mode: how they move, and what the text under them says
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>

namespace afino {

inline constexpr float kQuietDb = -60;  // where the bars start; anything under it counts as nothing playing

// the highest since the last time somebody asked
struct Levels {
    float left = kQuietDb, right = kQuietDb;  // peaks in dB, after everything the engine does
    float held = 0;                           // how much the limiter had to take away, in dB
};

inline float peakToDb(float peak) { return peak > 0.001f ? 20 * std::log10(peak) : kQuietDb; }

inline std::string formatLevels(const Levels& l) {
    char text[64];
    std::snprintf(text, sizeof text, "%ld;%ld;%ld", std::lround(l.left * 10), std::lround(l.right * 10), std::lround(l.held * 10));
    return text;
}
inline std::optional<Levels> parseLevels(const std::string& text) {
    long v[3] = {};
    const char* at = text.c_str();
    for (int i = 0; i < 3; ++i) {
        char* stop = nullptr;
        v[i] = std::strtol(at, &stop, 10);
        if (stop == at || *stop != (i < 2 ? ';' : 0)) return std::nullopt;
        at = stop + 1;
    }
    const auto db = [](long tenths, float low, float high) { return std::clamp(static_cast<float>(tenths) / 10, low, high); };
    return Levels{db(v[0], kQuietDb, 0), db(v[1], kQuietDb, 0), db(v[2], 0, 60)};
}

// the bars go up at once and come down slowly, and the numbers wait long enough to be read
class Meters {
public:
    void see(const Levels& now, double seconds) {
        const float fall = static_cast<float>(kFall * seconds);
        left_ = (std::max)(now.left, (std::max)(kQuietDb, left_ - fall));
        right_ = (std::max)(now.right, (std::max)(kQuietDb, right_ - fall));
        wait(peak_, peakFor_, (std::max)(now.left, now.right), kQuietDb, seconds);
        wait(held_, heldFor_, now.held, 0, seconds);
    }
    // from 0 to 1
    double left() const { return part(left_); }
    double right() const { return part(right_); }
    float peak() const { return peak_; }
    float held() const { return held_; }

private:
    static constexpr double kFall = 30, kWait = 2;  // dB each second, and seconds
    static double part(float db) { return std::clamp((db - kQuietDb) / -static_cast<double>(kQuietDb), 0.0, 1.0); }
    static void wait(float& shown, double& age, float now, float none, double seconds) {
        age += seconds;
        if (now < shown && age < kWait) return;
        shown = (std::max)(now, none);
        age = 0;
    }
    float left_ = kQuietDb, right_ = kQuietDb, peak_ = kQuietDb, held_ = 0;
    double peakFor_ = 0, heldFor_ = 0;
};

}  // namespace afino
