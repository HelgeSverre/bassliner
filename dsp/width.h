#pragma once

// Width: a side signal for the part of the sound above a crossover
// frequency. The left output is the sound plus the side signal, the right
// output is the sound minus it, so the sum of both outputs is the sound
// with no change, and the low part has no width.
//
// The side signal is the difference of two short delays of the high part.
// The length of each delay moves slowly.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "oscillator.h"

namespace bassliner::dsp {

class Width {
public:
    // Below this frequency the sound has no width.
    static constexpr double kCrossover = 200.0;

    // Allocates the delay. Do not call it from the audio thread.
    void setSampleRate(const double sampleRate) {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        std::size_t size = 64;
        while (size < static_cast<std::size_t>(0.04 * sampleRate_))
            size <<= 1;
        buffer_.assign(size, 0.0f);
        mask_ = size - 1;
        highKeep_ = std::exp(-kTwoPi * kCrossover / sampleRate_);
        reset();
    }

    void reset() noexcept {
        std::fill(buffer_.begin(), buffer_.end(), 0.0f);
        write_ = 0;
        low1_ = 0.0;
        low2_ = 0.0;
        phase1_ = 0.0;
        phase2_ = 0.37;
    }

    // The side signal for one sample of the sound. `amount` from 0 to 1.
    double process(const double input, const double amount) noexcept {
        if (buffer_.empty())
            return 0.0;
        // The high part: the input minus two low-pass filters in a row.
        low1_ = input + (low1_ - input) * highKeep_;
        low2_ = low1_ + (low2_ - low1_) * highKeep_;
        const double high = input - 2.0 * low1_ + low2_;
        buffer_[write_] = static_cast<float>(high);

        phase1_ += 0.31 / sampleRate_;
        if (phase1_ >= 1.0)
            phase1_ -= 1.0;
        phase2_ += 0.43 / sampleRate_;
        if (phase2_ >= 1.0)
            phase2_ -= 1.0;
        const double first =
            read((0.0085 + 0.0020 * std::sin(kTwoPi * phase1_)) * sampleRate_);
        const double second =
            read((0.0125 + 0.0025 * std::sin(kTwoPi * phase2_)) * sampleRate_);
        write_ = (write_ + 1) & mask_;
        return 0.7 * std::clamp(amount, 0.0, 1.0) * (first - second);
    }

private:
    double read(const double samples) const noexcept {
        const double place = static_cast<double>(write_) - samples;
        const double floor = std::floor(place);
        const double part = place - floor;
        const auto index = static_cast<std::ptrdiff_t>(floor);
        const auto size = static_cast<std::ptrdiff_t>(buffer_.size());
        const auto a = static_cast<std::size_t>(((index % size) + size) % size);
        const std::size_t b = (a + 1) & mask_;
        return buffer_[a] + (buffer_[b] - buffer_[a]) * part;
    }

    std::vector<float> buffer_;
    std::size_t mask_ = 0;
    std::size_t write_ = 0;
    double sampleRate_ = 48000.0;
    double highKeep_ = 0.0;
    double low1_ = 0.0;
    double low2_ = 0.0;
    double phase1_ = 0.0;
    double phase2_ = 0.37;
};

} // namespace bassliner::dsp
