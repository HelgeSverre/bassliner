#pragma once

// The drive stage. The processes follow the Distortion of the Access Virus
// where the Virus uses a formula: Digital, Rectify, Bits and Rate. Light,
// Soft and Hard are curves of this plugin.

#include <algorithm>
#include <array>
#include <cmath>

namespace bassliner::dsp {

enum DriveType : int {
    kDriveOff = 0,
    kDriveLight,
    kDriveSoft,
    kDriveHard,
    kDriveDigital,
    kDriveRectify,
    kDriveBits,
    kDriveRate,
    kDriveTypeCount
};

inline constexpr std::array<const char*, kDriveTypeCount> kDriveNames{{
    "Off",
    "Light",
    "Soft",
    "Hard",
    "Digital",
    "Rectify",
    "Bits",
    "Rate",
}};

// A curve with a limit of `limit`: it has a slope of 1 at 0.
inline double softLimit(const double x, const double limit) noexcept {
    return limit * std::tanh(x / limit);
}

// The three curves. The two halves of the wave have different limits, so the
// curve adds even and odd harmonics.
inline double driveCurve(const int type, const double x) noexcept {
    switch (type) {
    case kDriveLight:
        return x >= 0.0 ? softLimit(x, 1.0) : softLimit(x, 1.5);
    case kDriveSoft:
        return x >= 0.0 ? softLimit(x, 1.0) : softLimit(x, 0.6);
    default: {
        // Close to a clipper: a straight line, then a short bend.
        const double limit = x >= 0.0 ? 1.0 : 0.8;
        const double u = std::abs(x) / limit;
        const double u2 = u * u;
        const double bent = u / std::sqrt(std::sqrt(std::sqrt(1.0 + u2 * u2 * u2 * u2)));
        return x >= 0.0 ? limit * bent : -limit * bent;
    }
    }
}

// The gain of the positive half of the wave for Rectify: +2 at an amount of
// 0, +1 at 0.25, 0 at 0.5 and -2 at 1.
inline double rectifyGain(const double amount) noexcept {
    const double a = std::clamp(amount, 0.0, 1.0);
    return a <= 0.5 ? 2.0 - 4.0 * a : -4.0 * (a - 0.5);
}

// The step size of Bits: 1/256 of full scale at 0, 1/4 at 1.
inline double bitStep(const double amount) noexcept {
    return std::exp2(-8.0 + 6.0 * std::clamp(amount, 0.0, 1.0));
}

// The rate of Rate in Hz: 48 kHz at 0, 400 Hz at 1.
inline double reducedRate(const double amount) noexcept {
    return 48000.0 * std::pow(400.0 / 48000.0, std::clamp(amount, 0.0, 1.0));
}

class Drive {
public:
    void setSampleRate(const double sampleRate) noexcept {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        // A high-pass filter at 20 Hz removes the DC of the curves.
        blockKeep_ = std::exp(-6.28318530717958647692 * 20.0 / sampleRate_);
    }

    void reset() noexcept {
        blockIn_ = 0.0;
        blockOut_ = 0.0;
        held_ = 0.0;
        holdPhase_ = 1.0;
    }

    // `amount` and `mix` from 0 to 1.
    double process(const double input, const int type, const double amount,
                   const double mix) noexcept {
        if (type <= kDriveOff || type >= kDriveTypeCount)
            return input;
        const double a = std::clamp(amount, 0.0, 1.0);
        double out = input;
        switch (type) {
        case kDriveLight:
        case kDriveSoft:
        case kDriveHard: {
            const double drive = std::exp2(3.0 * a); // 1 to 8
            out = block(driveCurve(type, drive * input)) / std::sqrt(drive);
            break;
        }
        case kDriveDigital: {
            const double gain = std::pow(60.0, a);
            out = std::clamp(gain * input, -1.0, 1.0) /
                  std::sqrt(std::sqrt(gain));
            break;
        }
        case kDriveRectify:
            out = block(input > 0.0 ? rectifyGain(a) * input : input);
            break;
        case kDriveBits: {
            const double step = bitStep(a);
            out = step * std::round(input / step);
            break;
        }
        default: {
            holdPhase_ += std::min(1.0, reducedRate(a) / sampleRate_);
            if (holdPhase_ >= 1.0) {
                holdPhase_ -= 1.0;
                held_ = input;
            }
            out = held_;
            break;
        }
        }
        return input + (out - input) * std::clamp(mix, 0.0, 1.0);
    }

private:
    double block(const double x) noexcept {
        blockOut_ = x - blockIn_ + blockKeep_ * blockOut_;
        blockIn_ = x;
        return blockOut_;
    }

    double sampleRate_ = 48000.0;
    double blockKeep_ = 0.9974;
    double blockIn_ = 0.0;
    double blockOut_ = 0.0;
    double held_ = 0.0;
    double holdPhase_ = 1.0;
};

} // namespace bassliner::dsp
