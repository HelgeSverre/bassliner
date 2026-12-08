#pragma once

// The voice: the signal path of README.md.
//
//   sequencer -> Osc 1 + Osc 2 -> Filter -> Amp -> Drive -> Tone -+-> Width
//                Sub -> Amp ------------------------------------+   Delay
//                                                                   Volume

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "BasslinerSequencer.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "delay.h"
#include "drive.h"
#include "envelope.h"
#include "filter.h"
#include "lfo.h"
#include "oscillator.h"
#include "wavetable.h"
#include "width.h"

namespace bassliner::plugin {

struct StereoSample {
    double left = 0.0;
    double right = 0.0;
};

// A sample for the host: never a value that is not a number, never a value
// far above full scale.
inline float safeOutputSample(const double value) noexcept {
    if (!std::isfinite(value))
        return 0.0f;
    return static_cast<float>(std::clamp(value, -4.0, 4.0));
}

// The key that the cutoff frequency is given for: C1.
inline constexpr double kCutoffKey = 36.0;
// The range of Filter Env Amount at 100 %, in octaves.
inline constexpr double kEnvOctaves = 6.0;
// The range of pitch bend in semitones.
inline constexpr double kBendRange = 2.0;
// A time of an envelope is the time to 0.1 % of the way: 6.9 time constants.
inline constexpr double kTimeConstants = 6.9078;
// A note with an accent at an Accent of 100 %: the gain before the drive,
// and what the filter envelope adds to the cutoff, in octaves.
inline constexpr double kAccentGain = 2.82;
inline constexpr double kAccentOctaves = 1.5;

// The change of each destination for an LFO value of +1 at an Amount of
// 100 %. The unit is that of the control: semitones, a share from 0 to 1,
// cents, octaves, dB.
inline constexpr std::array<double, dsp::kDestinationCount> kDestinationRange{{
    0.0,   // None
    12.0,  // Pitch, semitones
    1.0,   // Osc 1 position, the whole table
    0.45,  // Osc 1 width
    50.0,  // Osc 2 detune, cents
    1.0,   // Osc 2 level
    5.0,   // Filter cutoff, octaves
    1.0,   // Filter resonance
    1.0,   // Drive amount
    1.0,   // Delay mix
    24.0,  // Volume, dB
}};

class BasslinerDSP {
public:
    using Parameters = ParameterValues;
    // The LFOs and the filter cutoff change one time in this many samples.
    static constexpr int kControlInterval = 8;

    // The constructor makes the wavetables at the first use.
    BasslinerDSP() : tables_(&dsp::Wavetables::shared()) {}

    // Allocates the delay. Do not call it from the audio thread.
    void setSampleRate(const double sampleRate) {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        sequencer_.setSampleRate(sampleRate_);
        filter_.setSampleRate(sampleRate_);
        ampEnvelope_.setSampleRate(sampleRate_);
        filterEnvelope_.setSampleRate(sampleRate_);
        drive_.setSampleRate(sampleRate_);
        delay_.setSampleRate(sampleRate_);
        width_.setSampleRate(sampleRate_);
        controlKeep_ = std::exp(-kControlInterval / (0.005 * sampleRate_));
        gainKeep_ = std::exp(-1.0 / (0.005 * sampleRate_));
    }

    void reset(const Parameters& parameters) noexcept {
        sequencer_.reset();
        osc1_.reset();
        osc2_.reset();
        sub_.reset();
        filter_.reset();
        width_.reset();
        tone1_ = 0.0;
        tone2_ = 0.0;
        pitch_ = 60.0;
        pitchEnvelope_ = 0.0;
        accent_ = 0.0;
        accentTarget_ = 0.0;
        ampEnvelope_.reset();
        filterEnvelope_.reset();
        drive_.reset();
        delay_.reset();
        for (dsp::Lfo& lfo : lfos_)
            lfo.reset();
        note_ = 60.0;
        bend_ = 0.0;
        controlCount_ = 0;
        smoothed_ = false;
        setParameters(parameters);
    }

    void setParameters(const Parameters& parameters) noexcept {
        p_ = parameters;
        ampEnvelope_.set(
            p_[kParameterAmpAttack],
            p_[kParameterAmpDecay],
            p_[kParameterAmpSustain] / 100.0,
            p_[kParameterAmpRelease]
        );
        filterEnvelope_.set(
            p_[kParameterFilterAttack],
            p_[kParameterFilterDecay],
            p_[kParameterFilterSustain] / 100.0,
            p_[kParameterFilterRelease]
        );
    }

    void setPattern(const Pattern& pattern) noexcept { pattern_ = pattern; }

    // Call it one time for each block, before the samples of the block.
    void beginBlock(const Transport& transport) noexcept {
        transport_ = transport;
        if (!(transport_.tempo > 1.0))
            transport_.tempo = 120.0;
        quarters_ = transport_.quarters;
        quartersPerSample_ = transport_.tempo / 60.0 / sampleRate_;
        SequencerSettings settings;
        settings.enabled = p_[kParameterSeq] >= 0.5f;
        settings.rate = static_cast<int>(p_[kParameterSeqRate]);
        settings.steps = static_cast<int>(p_[kParameterSeqSteps]);
        settings.swing = p_[kParameterSeqSwing] / 100.0;
        settings.latch = p_[kParameterSeqLatch] >= 0.5f;
        settings.restartNote = p_[kParameterSeqRestart] >= 0.5f;
        sequencer_.beginBlock(settings, transport_);
    }

    void noteOn(const int note) noexcept { sequencer_.keyDown(note); }
    void noteOff(const int note) noexcept { sequencer_.keyUp(note); }
    void allNotesOff() noexcept { sequencer_.allKeysUp(); }

    // `bend` from -1 to +1.
    void setPitchBend(const double bend) noexcept {
        bend_ = std::clamp(bend, -1.0, 1.0) * kBendRange;
    }

    // One sample.
    StereoSample process() noexcept {
        const Sequencer::Tick tick = sequencer_.advance(pattern_);
        if (tick.keyDown)
            restartLfos(dsp::kLfoEachNote);
        if (tick.noteOff) {
            ampEnvelope_.gate(false);
            filterEnvelope_.gate(false);
        }
        if (tick.noteOn) {
            note_ = std::clamp(static_cast<double>(tick.note), 0.0, 127.0);
            pitch_ = note_;
            pitchEnvelope_ = 1.0;
            accentTarget_ = tick.accent ? 1.0 : 0.0;
            // A new note after silence has its accent at once.
            if (!ampEnvelope_.active())
                accent_ = accentTarget_;
            osc1_.reset();
            osc2_.reset();
            sub_.reset();
            // The sub oscillator starts at the phase of the first harmonic
            // of Osc 1, so the two add. The saw starts half a cycle and
            // the triangle three quarters of a cycle after a sine; a frame
            // of a table has its own phase.
            const int wave = static_cast<int>(p_[kParameterOsc1Wave]);
            const double phase =
                wave == dsp::kWaveSaw        ? 0.5
                : wave == dsp::kWaveTriangle ? 0.75
                : wave == dsp::kWaveTable
                    ? tables_->firstHarmonicPhase(
                          static_cast<int>(p_[kParameterOsc1Table]),
                          p_[kParameterOsc1Position] / 100.0
                      )
                    : 0.0;
            sub_.reset(phase - std::floor(phase));
            ampEnvelope_.gate(true);
            filterEnvelope_.gate(true);
            restartLfos(dsp::kLfoEachStep);
            controlCount_ = 0;
        }
        if (tick.glide) {
            // The note goes on: the pitch moves to the new note.
            note_ = std::clamp(static_cast<double>(tick.note), 0.0, 127.0);
            accentTarget_ = tick.accent ? 1.0 : 0.0;
            controlCount_ = 0;
        }

        if (controlCount_ <= 0) {
            updateControl();
            controlCount_ = kControlInterval;
        }
        --controlCount_;
        quarters_ += quartersPerSample_;

        filterEnvelope_.next();
        const double amp = ampEnvelope_.next();
        accent_ = accentTarget_ + (accent_ - accentTarget_) * gainKeep_;
        double voice = 0.0;
        double sub = 0.0;
        if (ampEnvelope_.active()) {
            const double first =
                wave1_ == dsp::kWaveTable
                    ? tables_->read(
                          table_,
                          position_,
                          osc1_.advance(increment1_),
                          increment1_
                      )
                    : osc1_.next(wave1_, increment1_, pulseWidth_);
            const double second = osc2_.next(wave2_, increment2_, 0.5);
            // Two oscillators at full level are not louder than 1.4.
            const double sum =
                (first + level2_ * second) / (1.0 + 0.4 * level2_);
            voice = filter_.process(sum, filterType_) * amp *
                    (1.0 + (kAccentGain - 1.0) * accentAmount_ * accent_);
            if (subLevel_ > 0.0) {
                const double t = sub_.advance(incrementSub_);
                // Sine and triangle start at 0.
                const double wave =
                    subWave_ == kSubSine ? std::sin(dsp::kTwoPi * t)
                    : subWave_ == kSubTriangle
                        ? 1.0 - 4.0 * std::abs(t - std::floor(t + 0.25) - 0.25)
                        : dsp::Oscillator::shape(
                              dsp::kWaveSquare,
                              t,
                              incrementSub_,
                              0.5
                          );
                sub = wave * subLevel_ * amp;
            }
        }
        double driven =
            drive_.process(voice, driveType_, driveAmount_, driveMix_);
        if (toneOn_) {
            // Two low-pass filters of 6 dB per octave in a row.
            tone1_ = driven + (tone1_ - driven) * toneKeep_;
            tone2_ = tone1_ + (tone2_ - tone1_) * toneKeep_;
            driven = tone2_;
        }
        const double side = width_.process(driven, widthAmount_);
        // The sub oscillator goes around the filter, the drive, the width
        // and the delay.
        const double centre = driven + sub;

        double left = 0.0;
        double right = 0.0;
        delay_.process(
            driven,
            delaySamples_,
            delayFeedback_,
            delayLowCut_,
            left,
            right
        );
        gain_ = gainTarget_ + (gain_ - gainTarget_) * gainKeep_;
        return {
            (centre + side + delayMix_ * left) * gain_,
            (centre - side + delayMix_ * right) * gain_,
        };
    }

    // For the editor.
    int step() const noexcept { return sequencer_.step(); }
    double tempo() const noexcept { return transport_.tempo; }
    // The note that sounds, as a MIDI note number. -1: no note.
    int note() const noexcept {
        return ampEnvelope_.active() ? static_cast<int>(std::lround(note_)) : -1;
    }
    // The position in the wavetable with the LFOs, from 0 to 1.
    double tablePosition() const noexcept { return position_; }
    double lfoPhase(const int lfo) const noexcept {
        return lfos_[static_cast<std::size_t>(lfo)].phase();
    }

private:
    void restartLfos(const int mode) noexcept {
        for (int lfo = 0; lfo < kLfoCount; ++lfo) {
            if (static_cast<int>(p_[lfoParameter(lfo, kLfoFieldRestart)]) == mode)
                lfos_[static_cast<std::size_t>(lfo)].restart(
                    p_[lfoParameter(lfo, kLfoFieldPhase)] / 360.0);
        }
    }

    // Move the LFOs, and set everything that they can move.
    void updateControl() noexcept {
        std::array<double, dsp::kDestinationCount> move{};
        const double seconds = kControlInterval / sampleRate_;
        for (int index = 0; index < kLfoCount; ++index) {
            dsp::Lfo& lfo = lfos_[static_cast<std::size_t>(index)];
            const auto value = [&](const std::uint32_t field) {
                return p_[lfoParameter(index, field)];
            };
            const double length = dsp::kLfoRates[static_cast<std::size_t>(std::clamp(
                static_cast<int>(value(kLfoFieldRate)),
                0,
                static_cast<int>(dsp::kLfoRates.size()) - 1
            ))].quarters;
            const int restart = static_cast<int>(value(kLfoFieldRestart));
            double gain = 1.0;
            if (restart == dsp::kLfoFree && transport_.playing) {
                lfo.setPhase(quarters_ / length + value(kLfoFieldPhase) / 360.0);
            } else {
                // The value of this moment, then the step to the next one.
                if (restart != dsp::kLfoFree)
                    gain = lfo.fade(value(kLfoFieldFade) / 1000.0);
            }
            const double level =
                lfo.value(static_cast<int>(value(kLfoFieldShape))) * gain;
            if (!(restart == dsp::kLfoFree && transport_.playing))
                lfo.advance(
                    quartersPerSample_ * kControlInterval / length,
                    seconds
                );
            for (int slot = 0; slot < kLfoSlots; ++slot) {
                const int destination =
                    static_cast<int>(p_[lfoDestination(index, slot)]);
                if (destination <= 0 || destination >= dsp::kDestinationCount)
                    continue;
                move[static_cast<std::size_t>(destination)] +=
                    level * p_[lfoAmount(index, slot)] / 100.0 *
                    kDestinationRange[static_cast<std::size_t>(destination)];
            }
        }

        wave1_ = static_cast<int>(p_[kParameterOsc1Wave]);
        wave2_ = static_cast<int>(p_[kParameterOsc2Wave]);
        table_ = static_cast<int>(p_[kParameterOsc1Table]);
        filterType_ = static_cast<int>(p_[kParameterFilterType]);
        driveType_ = static_cast<int>(p_[kParameterDriveType]);

        // A slide: the pitch goes to the note along an exponential curve.
        const double slide = std::max(5.0, static_cast<double>(p_[kParameterSlideTime]));
        pitch_ = note_ + (pitch_ - note_) *
                             std::exp(-kTimeConstants * seconds / (slide / 1000.0));
        if (std::abs(pitch_ - note_) < 1.0e-4)
            pitch_ = note_;
        // The pitch envelope: Osc 1 and Osc 2 start away from the note.
        const double dive = pitchEnvelope_ * p_[kParameterPitchEnvAmount];
        pitchEnvelope_ *= std::exp(
            -kTimeConstants * seconds /
            (std::max(1.0, static_cast<double>(p_[kParameterPitchEnvDecay])) / 1000.0));

        const double base = pitch_ + bend_ + move[dsp::kDestinationPitch];
        const double pitch = base + dive;
        subWave_ = static_cast<int>(p_[kParameterSubWave]);
        incrementSub_ = increment(base - 12.0 * p_[kParameterSubOctave]);
        accentAmount_ = p_[kParameterAccent] / 100.0;
        widthAmount_ = p_[kParameterWidth] / 100.0;
        const double tone = p_[kParameterDriveTone];
        toneOn_ = tone < 19990.0;
        toneKeep_ = std::exp(-dsp::kTwoPi * std::min(tone, 0.45 * sampleRate_) / sampleRate_);
        increment1_ = increment(pitch + p_[kParameterOsc1Tune]);
        increment2_ = increment(
            pitch + p_[kParameterOsc2Tune] +
            (p_[kParameterOsc2Detune] + move[dsp::kDestinationDetune]) / 100.0);
        pulseWidth_ = std::clamp(
            p_[kParameterOsc1Width] / 100.0 + move[dsp::kDestinationWidth],
            0.05,
            0.95
        );
        position_ = std::clamp(
            p_[kParameterOsc1Position] / 100.0 + move[dsp::kDestinationPosition],
            0.0,
            1.0
        );
        driveAmount_ = std::clamp(
            p_[kParameterDriveAmount] / 100.0 + move[dsp::kDestinationDrive],
            0.0,
            1.0
        );
        driveMix_ = p_[kParameterDriveMix] / 100.0;

        // A fast change of these controls by hand makes no steps.
        const double level2 = std::clamp(
            p_[kParameterOsc2Level] / 100.0 + move[dsp::kDestinationLevel],
            0.0,
            1.0
        );
        const double delayMix = std::clamp(
            p_[kParameterDelayMix] / 100.0 + move[dsp::kDestinationDelayMix],
            0.0,
            1.0
        );
        const double subLevel = p_[kParameterSubLevel] / 100.0;
        const double cutoff = std::log2(static_cast<double>(p_[kParameterFilterCutoff]));
        const bool first = !smoothed_;
        if (first) {
            smoothed_ = true;
            level2_ = level2;
            delayMix_ = delayMix;
            cutoff_ = cutoff;
            subLevel_ = subLevel;
        } else {
            subLevel_ = subLevel + (subLevel_ - subLevel) * controlKeep_;
            level2_ = level2 + (level2_ - level2) * controlKeep_;
            delayMix_ = delayMix + (delayMix_ - delayMix) * controlKeep_;
            cutoff_ = cutoff + (cutoff_ - cutoff) * controlKeep_;
        }

        const double octaves =
            cutoff_ +
            p_[kParameterFilterKey] / 100.0 * (pitch_ + bend_ - kCutoffKey) / 12.0 +
            (p_[kParameterFilterEnv] / 100.0 * kEnvOctaves +
             kAccentOctaves * accentAmount_ * accent_) *
                filterEnvelope_.level() +
            move[dsp::kDestinationCutoff];
        filter_.set(
            std::exp2(std::clamp(octaves, 4.0, 15.0)),
            p_[kParameterFilterResonance] / 100.0 + move[dsp::kDestinationResonance]
        );

        const double decibels = p_[kParameterVolume] + move[dsp::kDestinationVolume];
        gainTarget_ = std::pow(10.0, std::clamp(decibels, -120.0, 12.0) / 20.0);
        if (p_[kParameterVolume] <= -60.0f)
            gainTarget_ = 0.0;
        if (first)
            gain_ = gainTarget_;

        const double length = dsp::kDelayTimes[static_cast<std::size_t>(std::clamp(
            static_cast<int>(p_[kParameterDelayTime]),
            0,
            static_cast<int>(dsp::kDelayTimes.size()) - 1
        ))].quarters;
        delaySamples_ = length * 60.0 / transport_.tempo * sampleRate_;
        delayFeedback_ = p_[kParameterDelayFeedback] / 100.0;
        delayLowCut_ = p_[kParameterDelayLowCut];
    }

    double increment(const double note) const noexcept {
        return std::min(0.45, dsp::noteFrequency(note) / sampleRate_);
    }

    const dsp::Wavetables* tables_;
    Parameters p_ = defaultValues();
    Pattern pattern_;
    Sequencer sequencer_;
    Transport transport_;
    dsp::Oscillator osc1_;
    dsp::Oscillator osc2_;
    dsp::Oscillator sub_;
    dsp::Width width_;
    dsp::Filter filter_;
    dsp::Envelope ampEnvelope_;
    dsp::Envelope filterEnvelope_;
    dsp::Drive drive_;
    dsp::PingPongDelay delay_;
    std::array<dsp::Lfo, kLfoCount> lfos_;

    double sampleRate_ = 48000.0;
    double quarters_ = 0.0;
    double quartersPerSample_ = 0.0;
    double note_ = 60.0;
    double pitch_ = 60.0;         // the note, with the slide
    double pitchEnvelope_ = 0.0;  // from 1 to 0
    double accent_ = 0.0;         // from 0 to 1, without steps
    double accentTarget_ = 0.0;
    double tone1_ = 0.0;
    double tone2_ = 0.0;
    double bend_ = 0.0; // semitones
    int controlCount_ = 0;
    double controlKeep_ = 0.0;
    double gainKeep_ = 0.0;
    bool smoothed_ = false;

    // What updateControl() sets.
    int wave1_ = 0;
    int wave2_ = 0;
    int table_ = 0;
    int filterType_ = 0;
    int driveType_ = 0;
    double increment1_ = 0.0;
    double increment2_ = 0.0;
    double pulseWidth_ = 0.5;
    double position_ = 0.0;
    int subWave_ = 0;
    double incrementSub_ = 0.0;
    double subLevel_ = 0.0;
    double accentAmount_ = 0.5;
    double widthAmount_ = 0.0;
    double toneKeep_ = 0.0;
    bool toneOn_ = false;
    double level2_ = 0.0;
    double cutoff_ = 14.0; // log2 of Hz
    double driveAmount_ = 0.0;
    double driveMix_ = 1.0;
    double delaySamples_ = 1.0;
    double delayFeedback_ = 0.0;
    double delayLowCut_ = 250.0;
    double delayMix_ = 0.0;
    double gainTarget_ = 0.5;
    double gain_ = 0.5;
};

} // namespace bassliner::plugin
