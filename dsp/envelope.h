#pragma once

// An envelope with Attack, Decay, Sustain and Release. Attack is a straight
// line. Decay and Release are exponential curves: the time is the time to
// 0.1 % of the way.

#include <algorithm>
#include <cmath>

namespace bassliner::dsp {

class Envelope {
public:
    void setSampleRate(const double sampleRate) noexcept {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    }

    void reset() noexcept {
        stage_ = Stage::Idle;
        level_ = 0.0;
    }

    // Times in milliseconds, `sustain` from 0 to 1.
    void set(const double attack, const double decay, const double sustain,
             const double release) noexcept {
        attackStep_ = 1000.0 / (std::max(attack, 0.05) * sampleRate_);
        decayKeep_ = keep(decay);
        releaseKeep_ = keep(release);
        sustain_ = std::clamp(sustain, 0.0, 1.0);
    }

    // true: start the attack from the current level. false: start the
    // release.
    void gate(const bool on) noexcept {
        if (on)
            stage_ = Stage::Attack;
        else if (stage_ != Stage::Idle)
            stage_ = Stage::Release;
    }

    bool active() const noexcept { return stage_ != Stage::Idle; }
    double level() const noexcept { return level_; }

    double next() noexcept {
        switch (stage_) {
        case Stage::Idle:
            break;
        case Stage::Attack:
            level_ += attackStep_;
            if (level_ >= 1.0) {
                level_ = 1.0;
                stage_ = Stage::Decay;
            }
            break;
        case Stage::Decay:
            level_ = sustain_ + (level_ - sustain_) * decayKeep_;
            break;
        case Stage::Release:
            level_ *= releaseKeep_;
            if (level_ < 1.0e-5) {
                level_ = 0.0;
                stage_ = Stage::Idle;
            }
            break;
        }
        return level_;
    }

private:
    enum class Stage { Idle, Attack, Decay, Release };

    double keep(const double milliseconds) const noexcept {
        // ln(1000) = 6.908
        return std::exp(-6907.755 /
                        (std::max(milliseconds, 0.05) * sampleRate_));
    }

    double sampleRate_ = 48000.0;
    double attackStep_ = 1.0;
    double decayKeep_ = 0.0;
    double releaseKeep_ = 0.0;
    double sustain_ = 1.0;
    double level_ = 0.0;
    Stage stage_ = Stage::Idle;
};

} // namespace bassliner::dsp
