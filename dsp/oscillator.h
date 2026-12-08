#pragma once

// Saw, square and triangle for one voice.

#include <algorithm>
#include <cmath>

namespace bassliner::dsp {

inline constexpr double kTwoPi = 6.28318530717958647692;

enum Wave : int { kWaveSaw = 0, kWaveSquare, kWaveTriangle, kWaveTable };

// The correction for a step of height 2 that goes up at phase 0 (PolyBLEP).
// `t` is the phase from 0 to 1 and `dt` is the phase increment of one sample.
// Add it to a wave that steps up, subtract it from a wave that steps down.
inline double polyBlep(double t, const double dt) noexcept {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}

// The frequency of a MIDI note in Hz. The note can have a fraction.
inline double noteFrequency(const double note) noexcept {
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

class Oscillator {
public:
    // Start the cycle again. Saw and triangle then start at -1.
    void reset(const double phase = 0.0) noexcept { phase_ = phase; }

    double phase() const noexcept { return phase_; }

    // Return the phase of this sample and go to the next one. The wavetable
    // reader uses this.
    double advance(const double increment) noexcept {
        const double phase = phase_;
        phase_ += std::clamp(increment, 0.0, 0.5);
        if (phase_ >= 1.0)
            phase_ -= 1.0;
        return phase;
    }

    // One sample of Saw, Square or Triangle. `increment` is the frequency
    // divided by the sample rate. `width` is the pulse width of Square, from
    // 0 to 1. The square has no DC for any width.
    double next(const int wave, const double increment,
                const double width) noexcept {
        const double dt = std::clamp(increment, 1.0e-7, 0.5);
        return shape(wave, advance(dt), dt, width);
    }

    // The sample of a wave at the phase `t`.
    static double shape(const int wave, const double t, const double dt,
                        const double width) noexcept {
        if (wave == kWaveSaw)
            return 2.0 * t - 1.0 - polyBlep(t, dt);
        if (wave == kWaveTriangle)
            return 1.0 - 4.0 * std::abs(t - 0.5);
        const double w = std::clamp(width, 0.01, 0.99);
        double square = t < w ? 1.0 : -1.0;
        square += polyBlep(t, dt);
        double fall = t - w;
        if (fall < 0.0)
            fall += 1.0;
        square -= polyBlep(fall, dt);
        return square - (2.0 * w - 1.0);
    }

private:
    double phase_ = 0.0;
};

} // namespace bassliner::dsp
