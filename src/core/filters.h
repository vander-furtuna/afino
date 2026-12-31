// the sound engine: no allocation, no locks and no system calls while it plays
#pragma once
#include "settings.h"

namespace afino {

constexpr uint32_t kMaxChannels = 8;

struct Coefficients { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

// formulas from the audio eq cookbook (w3c)
inline Coefficients design(const Band& band, double rate) {
    const double w = 2 * 3.14159265358979323846 * band.hz / rate, c = std::cos(w), al = std::sin(w) / (2.0 * band.q);
    const double a = std::pow(10.0, band.gainDb / 40.0), s = 2 * std::sqrt(a) * al;
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    switch (band.kind) {
        case Kind::Bell:
            b0 = 1 + al * a; b1 = -2 * c; b2 = 1 - al * a;
            a0 = 1 + al / a; a1 = -2 * c; a2 = 1 - al / a;
            break;
        case Kind::LowShelf:
            b0 = a * ((a + 1) - (a - 1) * c + s); b1 = 2 * a * ((a - 1) - (a + 1) * c); b2 = a * ((a + 1) - (a - 1) * c - s);
            a0 = (a + 1) + (a - 1) * c + s; a1 = -2 * ((a - 1) + (a + 1) * c); a2 = (a + 1) + (a - 1) * c - s;
            break;
        case Kind::HighShelf:
            b0 = a * ((a + 1) + (a - 1) * c + s); b1 = -2 * a * ((a - 1) + (a + 1) * c); b2 = a * ((a + 1) + (a - 1) * c - s);
            a0 = (a + 1) - (a - 1) * c + s; a1 = 2 * ((a - 1) - (a + 1) * c); a2 = (a + 1) - (a - 1) * c - s;
            break;
        case Kind::HighPass:
            b0 = (1 + c) / 2; b1 = -(1 + c); b2 = b0;
            a0 = 1 + al; a1 = -2 * c; a2 = 1 - al;
            break;
        case Kind::LowPass:
            b0 = (1 - c) / 2; b1 = 1 - c; b2 = b0;
            a0 = 1 + al; a1 = -2 * c; a2 = 1 - al;
            break;
        default:  // notch
            b0 = 1; b1 = -2 * c; b2 = 1;
            a0 = 1 + al; a1 = -2 * c; a2 = 1 - al;
    }
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

// a band that does nothing costs nothing; one above what the format can carry is left out
inline bool fit(Band& band, double rate) {
    const bool usesGain = band.kind == Kind::Bell || band.kind == Kind::LowShelf || band.kind == Kind::HighShelf;
    if (usesGain && band.gainDb == 0) return false;
    if (band.hz < 0.49 * rate) return true;
    if (band.kind != Kind::LowShelf && band.kind != Kind::HighPass) return false;
    band.hz = static_cast<float>(0.49 * rate);
    return true;
}

inline double responseDb(const Coefficients& k, double hz, double rate) {
    const double w = 2 * 3.14159265358979323846 * hz / rate, c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
    const auto power = [&](double x, double y, double z) {
        const double re = x + y * c1 + z * c2, im = y * s1 + z * s2;
        return re * re + im * im;
    };
    return 10 * std::log10(std::fmax(power(k.b0, k.b1, k.b2), 1e-30) / power(1, k.a1, k.a2));
}

// one complete curve with its own memory, so two can play during a change
class Chain {
public:
    void load(const Settings& s, double rate) {
        count_ = 0;
        gain_ = std::pow(10.0, s.preDb / 20.0);
        for (uint32_t i = 0; i < s.count; ++i) {
            Band b = s.bands[i];
            if (fit(b, rate)) bands_[count_++] = design(b, rate);
        }
        reset();
    }
    void reset() { std::memset(state_, 0, sizeof state_); }

    void run(const double* in, double* out, uint32_t frames, uint32_t channels) {
        for (uint32_t i = 0; i < frames * channels; ++i) out[i] = in[i] * gain_;
        for (uint32_t n = 0; n < count_; ++n) {
            const Coefficients k = bands_[n];
            for (uint32_t ch = 0; ch < channels; ++ch) {
                double z1 = state_[n][ch].z1, z2 = state_[n][ch].z2;
                for (double *p = out + ch, *end = out + frames * channels; p < end; p += channels) {
                    const double x = *p, y = k.b0 * x + z1;
                    z1 = k.b1 * x - k.a1 * y + z2;
                    z2 = k.b2 * x - k.a2 * y;
                    *p = y;
                }
                // values this small cannot be heard and slow the processor down
                state_[n][ch] = std::fabs(z1) + std::fabs(z2) < 1e-10 ? State{} : State{z1, z2};
            }
        }
    }
    bool silent(uint32_t channels) const {
        for (uint32_t n = 0; n < count_; ++n)
            for (uint32_t ch = 0; ch < channels; ++ch) if (state_[n][ch].z1 != 0 || state_[n][ch].z2 != 0) return false;
        return true;
    }

private:
    struct State { double z1 = 0, z2 = 0; };
    Coefficients bands_[kMaxBands];
    State state_[kMaxBands][kMaxChannels];
    uint32_t count_ = 0;
    double gain_ = 1;
};

// holds peaks at full scale with no added delay; every channel moves together
class Limiter {
public:
    void prepare(double rate) {
        holdFrames_ = static_cast<uint32_t>(rate * 0.010);
        release_ = 1 - std::exp(-1 / (rate * 0.080));
        reset();
    }
    void reset() { gain_ = 1; hold_ = 0; }
    double gain() const { return gain_; }
    // returns the lowest gain used
    double run(double* samples, uint32_t frames, uint32_t channels) {
        double lowest = 1;
        for (uint32_t i = 0; i < frames; ++i, samples += channels) {
            double peak = 0;
            for (uint32_t ch = 0; ch < channels; ++ch) peak = std::fmax(peak, std::fabs(samples[ch]));
            const double need = peak > 1 ? 1 / peak : 1;
            if (gain_ < 1) {
                if (hold_) --hold_;
                else if ((gain_ += (1 - gain_) * release_) > 0.99999) gain_ = 1;
            }
            if (need < gain_) { gain_ = need; hold_ = holdFrames_; }
            if (gain_ < 1) for (uint32_t ch = 0; ch < channels; ++ch) samples[ch] *= gain_;
            lowest = std::fmin(lowest, gain_);
        }
        return lowest;
    }

private:
    double gain_ = 1, release_ = 0;
    uint32_t hold_ = 0, holdFrames_ = 0;
};

class Engine {
public:
    void prepare(double rate, uint32_t channels, const Settings& s) {
        rate_ = rate;
        channels_ = channels;
        warmFrames_ = static_cast<uint32_t>(rate * 0.020);
        fadeFrames_ = static_cast<uint32_t>(rate * 0.030);
        limiter_.prepare(rate);
        settings_ = s;
        chains_[active_].load(s, rate);
        changing_ = pending_ = false;
        amount_ = s.on ? 1 : 0;
        lowestGain_ = 1;
    }

    void reset() {
        for (auto& c : chains_) c.reset();
        limiter_.reset();
    }

    // can be called at any time by the thread that plays; the change is faded in
    void change(const Settings& s) {
        next_ = s;
        pending_ = true;
    }

    // input and output may be the same buffer; no input means silence
    void process(const float* input, float* output, uint32_t frames) {
        recentGain_ = 1;
        for (uint32_t done = 0; done < frames; done += kBlock) {
            const uint32_t n = frames - done < kBlock ? frames - done : kBlock;
            block(input ? input + done * channels_ : nullptr, output + done * channels_, n);
        }
    }

    bool silent() const { return !changing_ && !pending_ && (amount_ == 0 || chains_[active_].silent(channels_)); }
    bool changing() const { return changing_ || pending_; }
    double lowestGain() const { return lowestGain_; }
    double recentGain() const { return recentGain_; }  // the lowest of the last call

private:
    static constexpr uint32_t kBlock = 256;

    void block(const float* input, float* output, uint32_t frames) {
        const uint32_t total = frames * channels_;
        for (uint32_t i = 0; i < total; ++i) {
            const float x = input ? input[i] : 0.0f;
            dry_[i] = std::isfinite(x) ? x : 0.0;
        }
        startChange();
        const double target = settings_.on ? 1 : 0;
        if (amount_ == 0 && target == 0) {
            for (uint32_t i = 0; i < total; ++i) output[i] = static_cast<float>(dry_[i]);
            return;
        }
        chains_[active_].run(dry_, wet_, frames, channels_);
        if (changing_) mixChange(frames);
        if (settings_.limiter) recentGain_ = std::fmin(recentGain_, limiter_.run(wet_, frames, channels_));
        else limiter_.reset();
        lowestGain_ = std::fmin(lowestGain_, recentGain_);
        const double step = 1 / (0.020 * rate_);
        for (uint32_t i = 0; i < frames; ++i) {
            if (amount_ < target) amount_ = std::fmin(target, amount_ + step);
            else if (amount_ > target) amount_ = std::fmax(target, amount_ - step);
            for (uint32_t n = i * channels_; n < (i + 1) * channels_; ++n)
                output[n] = static_cast<float>(amount_ == 1 ? wet_[n] : dry_[n] + (wet_[n] - dry_[n]) * amount_);
        }
        if (amount_ != 0) return;
        // off takes less time than a change of curve: end the change here, or it would wait forever and refuse the next ones
        if (changing_) {
            active_ ^= 1;
            changing_ = false;
        }
        reset();
    }

    void startChange() {
        if (!pending_ || changing_) return;
        pending_ = false;
        const bool sameCurve = next_.preDb == settings_.preDb && next_.count == settings_.count &&
                               std::memcmp(next_.bands, settings_.bands, sizeof(Band) * next_.count) == 0;
        settings_ = next_;
        if (sameCurve) return;
        // nobody is listening to the curve, so it can change at once
        if (amount_ == 0) { chains_[active_].load(settings_, rate_); return; }
        chains_[active_ ^ 1].load(settings_, rate_);
        changing_ = true;
        position_ = 0;
    }

    // the new curve plays unheard for a moment to settle, then takes over
    void mixChange(uint32_t frames) {
        chains_[active_ ^ 1].run(dry_, fresh_, frames, channels_);
        for (uint32_t i = 0; i < frames; ++i, ++position_) {
            const double t = position_ < warmFrames_ ? 0 : std::fmin(1.0, static_cast<double>(position_ - warmFrames_ + 1) / fadeFrames_);
            for (uint32_t n = i * channels_; n < (i + 1) * channels_; ++n) wet_[n] += (fresh_[n] - wet_[n]) * t;
        }
        if (position_ >= warmFrames_ + fadeFrames_) {
            active_ ^= 1;
            changing_ = false;
        }
    }

    Chain chains_[2];
    Limiter limiter_;
    Settings settings_, next_;
    double dry_[kBlock * kMaxChannels], wet_[kBlock * kMaxChannels], fresh_[kBlock * kMaxChannels];
    double rate_ = 48000, amount_ = 1, lowestGain_ = 1, recentGain_ = 1;
    uint32_t channels_ = 2, active_ = 0, warmFrames_ = 0, fadeFrames_ = 0, position_ = 0;
    bool changing_ = false, pending_ = false;
};

}  // namespace afino
