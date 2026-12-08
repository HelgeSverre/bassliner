#pragma once

// The ping-pong delay. The input is mono. The first repeat comes from the
// left delay, the second from the right one, and so on.
//
//   in --> [ high-pass, low-pass ] --> [ delay L ] --+--> left
//               ^                                    |
//               |                                    v
//               +----------- feedback <------- [ delay R ] --> right
//
// The filters are in front of the left delay, so every repeat has lost its
// low end.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace bassliner::dsp {

struct DelayTime {
    const char* name;
    double quarters; // in quarter notes
};

inline constexpr std::array<DelayTime, 9> kDelayTimes{{
    {"1/32", 0.125},
    {"1/16T", 1.0 / 6.0},
    {"1/16", 0.25},
    {"1/8T", 1.0 / 3.0},
    {"1/8", 0.5},
    {"3/16", 0.75},
    {"1/4T", 2.0 / 3.0},
    {"1/4", 1.0},
    {"3/8", 1.5},
}};

class PingPongDelay {
public:
    // The longest delay time in seconds.
    static constexpr double kMaxSeconds = 3.0;

    // Allocates. Do not call it from the audio thread.
    void setSampleRate(const double sampleRate) {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        const auto size =
            static_cast<std::size_t>(kMaxSeconds * sampleRate_) + 4;
        left_.assign(size, 0.0f);
        right_.assign(size, 0.0f);
        highKeep_ = std::exp(-6.28318530717958647692 * 8000.0 / sampleRate_);
        timeKeep_ = std::exp(-1.0 / (0.05 * sampleRate_));
        lowCut_ = -1.0;
        reset();
    }

    void reset() noexcept {
        std::fill(left_.begin(), left_.end(), 0.0f);
        std::fill(right_.begin(), right_.end(), 0.0f);
        write_ = 0;
        time_ = 0.0;
        lowState_ = 0.0;
        highState_ = 0.0;
    }

    // One sample. `samples` is the delay time, `feedback` from 0 to 1,
    // `lowCut` in Hz. `left` and `right` get the repeats without the input.
    void process(const double input, const double samples,
                 const double feedback, const double lowCut, double& left,
                 double& right) noexcept {
        const std::size_t size = left_.size();
        if (size < 8) {
            left = 0.0;
            right = 0.0;
            return;
        }
        const double target =
            std::clamp(samples, 1.0, static_cast<double>(size - 3));
        // A change of the time moves the read position over 50 ms.
        time_ = time_ <= 0.0 ? target : target + (time_ - target) * timeKeep_;
        if (lowCut != lowCut_) {
            lowCut_ = lowCut;
            lowKeep_ = std::exp(-6.28318530717958647692 *
                                std::clamp(lowCut, 10.0, 0.4 * sampleRate_) /
                                sampleRate_);
        }

        double place = static_cast<double>(write_) - time_;
        if (place < 0.0)
            place += static_cast<double>(size);
        const auto index = static_cast<std::size_t>(place);
        const double part = place - static_cast<double>(index);
        const std::size_t next = index + 1 < size ? index + 1 : 0;
        left = left_[index] + (left_[next] - left_[index]) * part;
        right = right_[index] + (right_[next] - right_[index]) * part;

        const double in = input + right * std::clamp(feedback, 0.0, 0.95);
        lowState_ = in + (lowState_ - in) * lowKeep_;
        const double cut = in - lowState_;
        highState_ = cut + (highState_ - cut) * highKeep_;
        left_[write_] = static_cast<float>(highState_);
        right_[write_] = static_cast<float>(left);
        if (++write_ >= size)
            write_ = 0;
    }

private:
    double sampleRate_ = 48000.0;
    std::vector<float> left_;
    std::vector<float> right_;
    std::size_t write_ = 0;
    double time_ = 0.0;
    double timeKeep_ = 0.0;
    double lowCut_ = -1.0;
    double lowKeep_ = 0.0;
    double highKeep_ = 0.0;
    double lowState_ = 0.0;
    double highState_ = 0.0;
};

} // namespace bassliner::dsp
