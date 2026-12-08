#pragma once

// The two filters of the voice. Both have no delay in the feedback path
// (zero-delay feedback), so the cutoff frequency is right up to high
// frequencies and a fast change of the cutoff is stable.
//
// - Low-pass 24 dB: a ladder of four one-pole stages. The feedback goes
//   through one saturating stage, so the resonance stays limited.
// - Low-pass, band-pass and high-pass 12 dB: one state-variable filter.

#include <algorithm>
#include <cmath>

namespace bassliner::dsp {

enum FilterType : int {
    kFilterLowPass24 = 0,
    kFilterLowPass12,
    kFilterBandPass12,
    kFilterHighPass12
};

class Filter {
public:
    void setSampleRate(const double sampleRate) noexcept {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        set(cutoff_, resonance_);
    }

    void reset() noexcept {
        for (double& state : ladder_)
            state = 0.0;
        band_ = 0.0;
        low_ = 0.0;
    }

    // `cutoff` in Hz. `resonance` from 0 to 1.
    void set(const double cutoff, const double resonance) noexcept {
        cutoff_ = std::clamp(cutoff, 20.0, std::min(20000.0, 0.45 * sampleRate_));
        resonance_ = std::clamp(resonance, 0.0, 1.0);
        g_ = std::tan(3.14159265358979323846 * cutoff_ / sampleRate_);
        // The ladder oscillates at a feedback of 4.
        feedback_ = 3.8 * resonance_;
        // The state-variable filter: Q from 0.71 to 12.
        k_ = 1.0 / (0.7071 * std::pow(12.0 / 0.7071, resonance_));
    }

    double cutoff() const noexcept { return cutoff_; }

    double process(const double input, const int type) noexcept {
        return type == kFilterLowPass24 ? ladder(input) : variable(input, type);
    }

private:
    double ladder(const double input) noexcept {
        const double G = g_ / (1.0 + g_);
        const double keep = 1.0 - G;
        // The output of the four stages for an input of 0.
        const double held =
            keep * (G * G * G * ladder_[0] + G * G * ladder_[1] +
                    G * ladder_[2] + ladder_[3]);
        const double G4 = G * G * G * G;
        // More feedback lowers the level below the cutoff. The input gain
        // gives a part of it back.
        const double in = input * (1.0 + 0.6 * feedback_);
        const double linear = (in - feedback_ * held) / (1.0 + feedback_ * G4);
        double value = in - feedback_ * std::tanh(G4 * linear + held);
        for (double& state : ladder_) {
            const double step = (value - state) * G;
            value = step + state;
            state = value + step;
        }
        return value;
    }

    double variable(const double input, const int type) noexcept {
        const double a1 = 1.0 / (1.0 + g_ * (g_ + k_));
        const double a2 = g_ * a1;
        const double a3 = g_ * a2;
        const double v3 = input - low_;
        const double v1 = a1 * band_ + a2 * v3;
        const double v2 = low_ + a2 * band_ + a3 * v3;
        band_ = 2.0 * v1 - band_;
        low_ = 2.0 * v2 - low_;
        if (type == kFilterLowPass12)
            return v2;
        if (type == kFilterBandPass12)
            // The peak has a gain of sqrt(Q).
            return v1 * std::sqrt(k_);
        return input - k_ * v1 - v2;
    }

    double sampleRate_ = 48000.0;
    double cutoff_ = 20000.0;
    double resonance_ = 0.0;
    double g_ = 1.0;
    double feedback_ = 0.0;
    double k_ = 1.4142;
    double ladder_[4]{};
    double band_ = 0.0;
    double low_ = 0.0;
};

} // namespace bassliner::dsp
