// audio filters for the engine: no allocation, no locks, no system calls
#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace motor {

constexpr int kMaxChannels = 8;

struct Coefficients { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

// low shelf from the audio eq cookbook (w3c)
inline Coefficients lowShelf(double sampleRate, double hz, double gainDb, double q) {
    const double a = std::pow(10.0, gainDb / 40.0);
    const double w = 2.0 * 3.14159265358979323846 * hz / sampleRate;
    const double c = std::cos(w);
    const double s = 2.0 * std::sqrt(a) * std::sin(w) / (2.0 * q);
    const double a0 = (a + 1) + (a - 1) * c + s;
    Coefficients k;
    k.b0 = a * ((a + 1) - (a - 1) * c + s) / a0;
    k.b1 = 2 * a * ((a - 1) - (a + 1) * c) / a0;
    k.b2 = a * ((a + 1) - (a - 1) * c - s) / a0;
    k.a1 = -2 * ((a - 1) + (a + 1) * c) / a0;
    k.a2 = ((a + 1) + (a - 1) * c - s) / a0;
    return k;
}

// low pass from the audio eq cookbook (w3c)
inline Coefficients lowPass(double sampleRate, double hz, double q) {
    const double w = 2.0 * 3.14159265358979323846 * hz / sampleRate;
    const double c = std::cos(w), s = std::sin(w) / (2.0 * q), a0 = 1 + s;
    return {(1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - s) / a0};
}

// test sound nobody can miss: no treble at all, and never louder than the original
class Muffler {
public:
    static constexpr double kHz = 500.0, kGain = 0.7, kQ1 = 0.541, kQ2 = 1.307;

    void prepare(double sampleRate, uint32_t channels) {
        first_ = lowPass(sampleRate, kHz, kQ1);
        second_ = lowPass(sampleRate, kHz, kQ2);
        channels_ = channels;
        step_ = 1.0 / (sampleRate * 0.02);
        amount_ = -1;
        reset();
    }

    void reset() {
        for (auto& s : state_) s = {};
    }

    // input and output may be the same buffer; turning on or off fades for 20 ms
    void process(const float* input, float* output, uint32_t frames, bool on) {
        const double target = on ? 1.0 : 0.0;
        if (amount_ < 0) amount_ = target;
        for (uint32_t i = 0; i < frames; ++i) {
            if (amount_ < target) amount_ = amount_ + step_ > target ? target : amount_ + step_;
            else if (amount_ > target) amount_ = amount_ - step_ < target ? target : amount_ - step_;
            for (uint32_t ch = 0; ch < channels_ && ch < kMaxChannels; ++ch) {
                const uint32_t n = i * channels_ + ch;
                float x = input ? input[n] : 0.0f;
                if (!std::isfinite(x)) x = 0.0f;
                State& s = state_[ch];
                const double wet = run(second_, s.b1, s.b2, run(first_, s.a1, s.a2, x)) * kGain;
                output[n] = amount_ == 0.0 ? x : static_cast<float>(x * (1 - amount_) + wet * amount_);
            }
        }
        for (auto& s : state_)
            for (double* z : {&s.a1, &s.a2, &s.b1, &s.b2}) if (std::fabs(*z) < 1e-15) *z = 0.0;
    }

    bool silent() const {
        for (const auto& s : state_) if (s.a1 != 0.0 || s.a2 != 0.0 || s.b1 != 0.0 || s.b2 != 0.0) return false;
        return true;
    }

private:
    static double run(const Coefficients& k, double& z1, double& z2, double x) {
        const double y = k.b0 * x + z1;
        z1 = k.b1 * x - k.a1 * y + z2;
        z2 = k.b2 * x - k.a2 * y;
        return y;
    }
    struct State { double a1 = 0, a2 = 0, b1 = 0, b2 = 0; };
    Coefficients first_, second_;
    State state_[kMaxChannels];
    uint32_t channels_ = 0;
    double step_ = 0, amount_ = -1;
};

// fixed prototype curve: +6 dB below 105 Hz, with 6 dB taken from the volume first
class PrototypeEq {
public:
    void prepare(double sampleRate, uint32_t channels) {
        coefficients_ = lowShelf(sampleRate, 105.0, 6.0, 0.71);
        channels_ = channels;
        reset();
    }

    void reset() {
        for (auto& s : state_) s = {};
    }

    // input and output may be the same buffer
    void process(const float* input, float* output, uint32_t frames) {
        const Coefficients k = coefficients_;
        for (uint32_t ch = 0; ch < channels_ && ch < kMaxChannels; ++ch) {
            double z1 = state_[ch].z1, z2 = state_[ch].z2;
            for (uint32_t i = 0; i < frames; ++i) {
                const uint32_t n = i * channels_ + ch;
                double x = input ? input[n] : 0.0;
                if (!std::isfinite(x)) x = 0.0;
                x *= kPreGain;
                const double y = k.b0 * x + z1;
                z1 = k.b1 * x - k.a1 * y + z2;
                z2 = k.b2 * x - k.a2 * y;
                output[n] = static_cast<float>(y);
            }
            // drop values too small to hear, they slow the processor down
            state_[ch].z1 = std::fabs(z1) < 1e-15 ? 0.0 : z1;
            state_[ch].z2 = std::fabs(z2) < 1e-15 ? 0.0 : z2;
        }
    }

    bool silent() const {
        for (const auto& s : state_) if (s.z1 != 0.0 || s.z2 != 0.0) return false;
        return true;
    }

private:
    static constexpr double kPreGain = 0.5011872336272722;  // -6 dB
    struct State { double z1 = 0, z2 = 0; };
    Coefficients coefficients_;
    State state_[kMaxChannels];
    uint32_t channels_ = 0;
};

}  // namespace motor
