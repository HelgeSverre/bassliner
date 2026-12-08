#pragma once

// The timing of the steps, and which key sets the pitch. The class has no
// sound: for each sample it says whether a note starts or ends.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "Parameters.hpp"
#include "Pattern.hpp"

namespace bassliner::plugin {

struct SequencerSettings {
    bool enabled = true;      // false: a plain mono synthesizer
    int rate = 3;             // index in kSeqRates
    int steps = kStepCount;   // the length of the pattern
    double swing = 0.0;       // 0 to 1
    bool latch = false;
    bool restartNote = false; // true: a key starts the pattern at step 1
};

// The tempo and the position of the host, in quarter notes.
struct Transport {
    bool playing = false;
    double quarters = 0.0;
    double tempo = 120.0;
};

// A step can still start when a key goes down in this first part of it.
inline constexpr double kLateStart = 0.25;

class Sequencer {
public:
    struct Tick {
        bool noteOff = false; // the note ends. It comes before `noteOn`.
        bool noteOn = false;  // a note starts at `note`
        // The note changes to `note` with no new attack: the step before
        // has a slide.
        bool glide = false;
        bool accent = false;  // the note that starts or changes has an accent
        bool keyDown = false; // a key went down
        int note = 0;         // MIDI note number, can be outside 0 to 127
    };

    void setSampleRate(const double sampleRate) noexcept {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    }

    void reset() noexcept {
        keyCount_ = 0;
        pitchKey_ = -1;
        running_ = false;
        sounding_ = false;
        pendingKeyDown_ = false;
        pendingStart_ = false;
        pendingStop_ = false;
        pendingNote_ = false;
        fresh_ = false;
        position_ = 0.0;
        lastStep_ = kNoStep;
        gateOff_ = -1.0;
        step_ = -1;
        slide_ = false;
    }

    // Call it one time for each block, before the samples of the block.
    void beginBlock(const SequencerSettings& settings,
                    const Transport& transport) noexcept {
        if (settings.enabled != settings_.enabled) {
            // The mode changed: end the note. The new mode starts with the
            // keys that are held.
            pendingStop_ = true;
            pendingStart_ = keyCount_ > 0;
            pendingNote_ = keyCount_ > 0;
        }
        settings_ = settings;
        const double tempo = transport.tempo > 1.0 ? transport.tempo : 120.0;
        const double perQuarter = kSeqRates[rateIndex()].stepsPerQuarter;
        increment_ = tempo / 60.0 * perQuarter / sampleRate_;

        // Latch ends when the host stops, and when Latch goes off.
        const bool stopped = wasPlaying_ && !transport.playing;
        wasPlaying_ = transport.playing;
        if (running_ && keyCount_ == 0 && (stopped || !settings.latch))
            pendingStop_ = true;

        hostLocked_ =
            settings.enabled && transport.playing && !settings.restartNote;
        if (hostLocked_) {
            const double host = transport.quarters * perQuarter;
            // The own position follows the host. Take the host position
            // only after a jump, so a rounding error cannot start one step
            // two times.
            if (std::abs(host - position_) > 0.05)
                position_ = host;
        }
    }

    void keyDown(const int note) noexcept {
        removeKey(note);
        if (keyCount_ == keys_.size()) {
            for (std::size_t i = 1; i < keyCount_; ++i)
                keys_[i - 1] = keys_[i];
            --keyCount_;
        }
        if (keyCount_ == 0)
            pendingStart_ = true;
        keys_[keyCount_++] = note;
        pitchKey_ = note;
        pendingKeyDown_ = true;
        pendingNote_ = true;
        pendingStop_ = false;
    }

    void keyUp(const int note) noexcept {
        const bool top = keyCount_ > 0 && keys_[keyCount_ - 1] == note;
        if (!removeKey(note))
            return;
        if (keyCount_ == 0) {
            if (settings_.enabled && settings_.latch)
                return; // the pattern runs on at the pitch of this key
            pendingStop_ = true;
            pendingNote_ = false;
            return;
        }
        // The pitch goes back to the key that went down before.
        pitchKey_ = keys_[keyCount_ - 1];
        if (top)
            pendingNote_ = true;
    }

    void allKeysUp() noexcept {
        keyCount_ = 0;
        pendingStop_ = true;
        pendingStart_ = false;
        pendingNote_ = false;
    }

    // One sample.
    Tick advance(const Pattern& pattern) noexcept {
        Tick tick;
        tick.keyDown = pendingKeyDown_;
        pendingKeyDown_ = false;

        if (pendingStop_) {
            pendingStop_ = false;
            running_ = false;
            step_ = -1;
            lastStep_ = kNoStep;
            slide_ = false;
            if (sounding_) {
                tick.noteOff = true;
                sounding_ = false;
            }
        }

        if (!settings_.enabled) {
            pendingStart_ = false;
            if (pendingNote_ && keyCount_ > 0) {
                tick.noteOn = true;
                tick.note = pitchKey_;
                sounding_ = true;
            }
            pendingNote_ = false;
            return tick;
        }
        pendingNote_ = false;

        if (pendingStart_) {
            pendingStart_ = false;
            running_ = true;
            fresh_ = true;
            lastStep_ = kNoStep;
            if (!hostLocked_)
                position_ = 0.0;
        }
        if (!running_) {
            position_ += increment_;
            return tick;
        }

        // Two steps are one pair. Swing moves the start of the second one.
        const double pair = std::floor(position_ * 0.5);
        const double within = position_ - 2.0 * pair;
        const double second = 1.0 + settings_.swing / 3.0;
        const bool odd = within >= second;
        const auto number = static_cast<std::int64_t>(pair) * 2 + (odd ? 1 : 0);
        const double start = 2.0 * pair + (odd ? second : 0.0);
        const double length = odd ? 2.0 - second : second;

        if (number != lastStep_) {
            // A key that goes down late in a step waits for the next step.
            const bool late =
                fresh_ && position_ - start > kLateStart * length;
            fresh_ = false;
            lastStep_ = number;
            const std::int64_t count = stepCount();
            step_ = static_cast<int>((number % count + count) % count);
            const Step& step = pattern.steps[static_cast<std::size_t>(step_)];
            if (step.on && !late && pitchKey_ >= 0) {
                // After a step with a slide the note goes on.
                if (sounding_ && slide_)
                    tick.glide = true;
                else
                    tick.noteOn = true;
                tick.accent = step.accent;
                tick.note = pitchKey_ + step.offset + 12 * step.octave;
                sounding_ = true;
                slide_ = step.slide;
                // At 100 %, and with a slide, the note lasts until the next
                // step starts.
                gateOff_ = step.gate >= 100 || step.slide
                               ? -1.0
                               : start + length * step.gate / 100.0;
            } else {
                slide_ = false;
                if (sounding_) {
                    tick.noteOff = true;
                    sounding_ = false;
                }
            }
        } else if (sounding_ && gateOff_ >= 0.0 && position_ >= gateOff_) {
            tick.noteOff = true;
            sounding_ = false;
        }
        position_ += increment_;
        return tick;
    }

    // The step of the pattern that plays, from 0. -1: the pattern stands.
    int step() const noexcept { return running_ ? step_ : -1; }
    bool running() const noexcept { return running_; }
    bool sounding() const noexcept { return sounding_; }

private:
    static constexpr std::int64_t kNoStep = INT64_MIN;

    std::size_t rateIndex() const noexcept {
        return static_cast<std::size_t>(
            limitInt(settings_.rate, 0, static_cast<int>(kSeqRates.size()) - 1));
    }

    std::int64_t stepCount() const noexcept {
        return limitInt(settings_.steps, 1, kStepCount);
    }

    bool removeKey(const int note) noexcept {
        for (std::size_t i = 0; i < keyCount_; ++i) {
            if (keys_[i] != note)
                continue;
            for (std::size_t k = i + 1; k < keyCount_; ++k)
                keys_[k - 1] = keys_[k];
            --keyCount_;
            return true;
        }
        return false;
    }

    SequencerSettings settings_;
    double sampleRate_ = 48000.0;
    double increment_ = 0.0;   // steps in one sample
    double position_ = 0.0;    // in steps
    double gateOff_ = -1.0;    // the position where the note ends
    std::int64_t lastStep_ = kNoStep;
    int step_ = -1;
    std::array<int, 16> keys_{}; // the held keys, the last one at the end
    std::size_t keyCount_ = 0;
    int pitchKey_ = -1;
    bool running_ = false;
    bool sounding_ = false;
    bool slide_ = false; // the step that sounds has a slide
    bool hostLocked_ = false;
    bool wasPlaying_ = false;
    bool fresh_ = false;
    bool pendingKeyDown_ = false;
    bool pendingStart_ = false;
    bool pendingStop_ = false;
    bool pendingNote_ = false;
};

} // namespace bassliner::plugin
