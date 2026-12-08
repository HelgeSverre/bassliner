#pragma once

// The LFO, its rates, and the list of what an LFO can move.

#include <array>
#include <cmath>
#include <cstdint>

#include "oscillator.h"

namespace bassliner::dsp {

enum LfoShape : int {
    kLfoSine = 0,
    kLfoTriangle,
    kLfoSawDown,
    kLfoSawUp,
    kLfoSquare,
    kLfoRandom,
    kLfoShapeCount
};

inline constexpr std::array<const char*, kLfoShapeCount> kLfoShapeNames{{
    "Sine",
    "Triangle",
    "Saw down",
    "Saw up",
    "Square",
    "Random",
}};

// The length of one cycle.
struct LfoRate {
    const char* name;
    double quarters; // in quarter notes
};

inline constexpr std::array<LfoRate, 11> kLfoRates{{
    {"4 bars", 16.0},
    {"2 bars", 8.0},
    {"1 bar", 4.0},
    {"1/2", 2.0},
    {"1/4", 1.0},
    {"1/4T", 2.0 / 3.0},
    {"1/8", 0.5},
    {"1/8T", 1.0 / 3.0},
    {"1/16", 0.25},
    {"1/16T", 1.0 / 6.0},
    {"1/32", 0.125},
}};

// When the LFO starts its cycle again.
enum LfoRestart : int { kLfoFree = 0, kLfoEachNote, kLfoEachStep };

inline constexpr std::array<const char*, 3> kLfoRestartNames{{
    "Free",
    "Each note",
    "Each step",
}};

// What an LFO moves. Hosts store these numbers. Add new ones at the end.
enum Destination : int {
    kDestinationNone = 0,
    kDestinationPitch,
    kDestinationPosition,
    kDestinationWidth,
    kDestinationDetune,
    kDestinationLevel,
    kDestinationCutoff,
    kDestinationResonance,
    kDestinationDrive,
    kDestinationDelayMix,
    kDestinationVolume,
    kDestinationCount
};

inline constexpr std::array<const char*, kDestinationCount> kDestinationNames{{
    "None",
    "Pitch",
    "Osc 1 position",
    "Osc 1 width",
    "Osc 2 detune",
    "Osc 2 level",
    "Filter cutoff",
    "Filter resonance",
    "Drive amount",
    "Delay mix",
    "Volume",
}};

// The value of a shape at a phase from 0 to 1, from -1 to +1. `random` is
// the value that Random holds in this cycle.
inline double lfoValue(const int shape, const double phase,
                       const double random) noexcept {
    switch (shape) {
    case kLfoTriangle:
        return phase < 0.25   ? 4.0 * phase
               : phase < 0.75 ? 2.0 - 4.0 * phase
                              : 4.0 * phase - 4.0;
    case kLfoSawDown:
        return 1.0 - 2.0 * phase;
    case kLfoSawUp:
        return 2.0 * phase - 1.0;
    case kLfoSquare:
        return phase < 0.5 ? 1.0 : -1.0;
    case kLfoRandom:
        return random;
    default:
        return std::sin(kTwoPi * phase);
    }
}

class Lfo {
public:
    void reset() noexcept {
        phase_ = 0.0;
        elapsed_ = 0.0;
        seed_ = 0x2545f491u;
        newRandom();
    }

    // Start the cycle again at `offset` (0 to 1), and start the fade again.
    void restart(const double offset) noexcept {
        phase_ = offset - std::floor(offset);
        elapsed_ = 0.0;
        newRandom();
    }

    // Free: put the LFO at a phase that comes from the position of the host.
    void setPhase(const double phase) noexcept {
        const double wrapped = phase - std::floor(phase);
        if (wrapped < phase_)
            newRandom();
        phase_ = wrapped;
    }

    // Go on by a part of a cycle and by a time in seconds.
    void advance(const double cycles, const double seconds) noexcept {
        phase_ += cycles;
        if (phase_ >= 1.0) {
            phase_ -= std::floor(phase_);
            newRandom();
        }
        elapsed_ += seconds;
    }

    double phase() const noexcept { return phase_; }
    double value(const int shape) const noexcept {
        return lfoValue(shape, phase_, random_);
    }

    // The gain of the fade: 0 at the restart, 1 after `seconds`.
    double fade(const double seconds) const noexcept {
        return seconds <= 0.0 || elapsed_ >= seconds ? 1.0 : elapsed_ / seconds;
    }

private:
    void newRandom() noexcept {
        seed_ = seed_ * 1664525u + 1013904223u;
        random_ = static_cast<double>(seed_ >> 8) / 8388607.5 - 1.0;
    }

    double phase_ = 0.0;
    double elapsed_ = 0.0;
    double random_ = 0.0;
    std::uint32_t seed_ = 0x2545f491u;
};

} // namespace bassliner::dsp
