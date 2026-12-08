// The voice: the pitch, the level, the stereo image, and every preset.

#include <cmath>
#include <vector>

#include "BasslinerDSP.hpp"
#include "Presets.hpp"
#include "check.h"

using namespace bassliner::plugin;

namespace {

constexpr double kRate = 48000.0;

struct Rendered {
    std::vector<double> left;
    std::vector<double> right;

    double peak(const std::size_t from = 0) const {
        double result = 0.0;
        for (std::size_t i = from; i < left.size(); ++i)
            result = std::max(
                result,
                std::max(std::abs(left[i]), std::abs(right[i]))
            );
        return result;
    }

    bool finite() const {
        for (std::size_t i = 0; i < left.size(); ++i) {
            if (!std::isfinite(left[i]) || !std::isfinite(right[i]))
                return false;
        }
        return true;
    }
};

struct Runner {
    BasslinerDSP dsp;
    ParameterValues values = defaultValues();
    Transport transport;
    Rendered out;

    Runner() {
        transport.tempo = 140.0;
        dsp.setSampleRate(kRate);
        dsp.reset(values);
    }

    void run(const int samples) {
        for (int done = 0; done < samples;) {
            const int block = std::min(64, samples - done);
            dsp.setParameters(values);
            dsp.beginBlock(transport);
            for (int i = 0; i < block; ++i) {
                const StereoSample sample = dsp.process();
                out.left.push_back(sample.left);
                out.right.push_back(sample.right);
            }
            if (transport.playing)
                transport.quarters += block * transport.tempo / 60.0 / kRate;
            done += block;
        }
    }
};

// The number of times that the signal goes up through 0.
int risingZeros(const std::vector<double>& signal, const std::size_t from) {
    int count = 0;
    for (std::size_t i = from + 1; i < signal.size(); ++i) {
        if (signal[i - 1] < 0.0 && signal[i] >= 0.0)
            ++count;
    }
    return count;
}

} // namespace

int main() {
    CHECK(safeOutputSample(std::nan("")) == 0.0f);
    CHECK(safeOutputSample(100.0) == 4.0f);
    CHECK(safeOutputSample(-0.25) == -0.25f);
    CHECK(kDestinationRange.size() == bassliner::dsp::kDestinationCount);

    // No key: silence.
    {
        Runner r;
        r.run(4800);
        CHECK(r.out.peak() == 0.0);
        CHECK(r.dsp.note() == -1);
        CHECK(r.dsp.step() == -1);
    }

    // Sequencer off, a triangle: the pitch of the key, at the level of
    // Volume, the same in both channels.
    {
        Runner r;
        r.values[kParameterSeq] = 0.0f;
        r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTriangle;
        r.dsp.noteOn(69);
        r.run(48000);
        CHECK(r.out.finite());
        CHECK(r.dsp.note() == 69);
        CHECK(std::abs(risingZeros(r.out.left, 0) - 440) <= 1);
        CHECK_NEAR(r.out.peak(4800), 0.5, 0.02);
        for (std::size_t i = 0; i < r.out.left.size(); i += 97)
            CHECK(r.out.left[i] == r.out.right[i]);

        // Tune, and pitch bend of 2 semitones.
        r.out = {};
        r.values[kParameterOsc1Tune] = 12.0f;
        r.run(48000);
        CHECK(std::abs(risingZeros(r.out.left, 0) - 880) <= 2);
        r.out = {};
        r.values[kParameterOsc1Tune] = 0.0f;
        r.dsp.setPitchBend(1.0);
        r.run(48000);
        CHECK(std::abs(risingZeros(r.out.left, 0) - 494) <= 2);
        r.dsp.setPitchBend(0.0);

        // The key goes up: the release, then silence.
        r.dsp.noteOff(69);
        r.out = {};
        r.run(24000);
        CHECK(r.out.peak(12000) == 0.0);
        CHECK(r.dsp.note() == -1);
    }

    // The sequencer plays the pattern: at 140 BPM a note every 5143 samples.
    {
        Runner r;
        r.dsp.noteOn(36);
        r.run(48000);
        CHECK(r.out.finite());
        CHECK(r.out.peak() > 0.3);
        CHECK(r.out.peak() < 1.0);
        CHECK(r.dsp.step() == 9);
        r.dsp.allNotesOff();
        r.run(24000);
        CHECK(r.dsp.step() == -1);
    }

    // The delay makes the two channels different.
    {
        Runner r;
        r.values[kParameterDelayMix] = 50.0f;
        r.values[kParameterDelayFeedback] = 40.0f;
        r.dsp.noteOn(36);
        r.run(48000);
        double difference = 0.0;
        for (std::size_t i = 0; i < r.out.left.size(); ++i)
            difference =
                std::max(difference, std::abs(r.out.left[i] - r.out.right[i]));
        CHECK(difference > 0.01);
        CHECK(r.out.finite());
    }

    // Volume at its lowest value is silence.
    {
        Runner r;
        r.values[kParameterVolume] = -60.0f;
        r.dsp.noteOn(36);
        r.run(9600);
        CHECK(r.out.peak() == 0.0);
    }

    // An LFO on Volume changes the level. With an Amount of 0 it does not.
    {
        double peaks[2]{};
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            r.values[kParameterSeq] = 0.0f;
            r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTriangle;
            r.values[lfoDestination(0, 0)] = bassliner::dsp::kDestinationVolume;
            r.values[lfoAmount(0, 0)] = pass == 0 ? 0.0f : 50.0f;
            r.dsp.noteOn(57);
            r.run(48000);
            peaks[pass] = r.out.peak(4800);
        }
        CHECK_NEAR(peaks[0], 0.5, 0.02);
        // +12 dB at the top of the LFO.
        CHECK_NEAR(peaks[1], 0.5 * 3.98, 0.15);
    }

    // An LFO on Position moves the position that the editor shows.
    {
        Runner r;
        r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTable;
        r.values[kParameterOsc1Position] = 50.0f;
        r.values[lfoDestination(2, 1)] = bassliner::dsp::kDestinationPosition;
        r.values[lfoAmount(2, 1)] = 40.0f;
        r.dsp.noteOn(36);
        double low = 1.0;
        double high = 0.0;
        for (int i = 0; i < 100; ++i) {
            r.run(480);
            low = std::min(low, r.dsp.tablePosition());
            high = std::max(high, r.dsp.tablePosition());
        }
        CHECK_NEAR(low, 0.1, 0.03);
        CHECK_NEAR(high, 0.9, 0.03);
        CHECK(r.out.finite());
    }

    // The sub oscillator does not go through the filter: with the low-pass
    // at 20 Hz only the sub stays, one octave below the key.
    {
        double peaks[2]{};
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            r.values[kParameterSeq] = 0.0f;
            r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTriangle;
            r.values[kParameterFilterCutoff] = 20.0f;
            r.values[kParameterFilterResonance] = 0.0f;
            r.values[kParameterFilterEnv] = 0.0f;
            r.values[kParameterFilterKey] = 0.0f;
            r.values[kParameterSubLevel] = pass == 0 ? 0.0f : 100.0f;
            r.dsp.noteOn(69);
            r.run(48000);
            peaks[pass] = r.out.peak(4800);
            if (pass == 1)
                CHECK(std::abs(risingZeros(r.out.left, 0) - 220) <= 2);
        }
        CHECK(peaks[0] < 0.02);
        CHECK_NEAR(peaks[1], 0.5, 0.03);
    }

    // At the octave of the note the sub oscillator adds to the first
    // harmonic of Osc 1, for every wave: the low part gets louder.
    for (const int wave : {0, 1, 2, 3, 4}) {
        double low[2]{};
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            r.values[kParameterSeq] = 0.0f;
            r.values[kParameterOsc1Wave] = static_cast<float>(std::min(wave, 3));
            r.values[kParameterOsc1Table] = wave == 4 ? 11.0f : 0.0f;
            r.values[kParameterOsc1Position] = 40.0f;
            r.values[kParameterSubOctave] = 0.0f;
            r.values[kParameterSubLevel] = pass == 0 ? 0.0f : 50.0f;
            r.dsp.noteOn(33);
            r.run(24000);
            // A low-pass at 80 Hz leaves the first harmonic of 55 Hz.
            double state = 0.0;
            for (std::size_t i = 0; i < r.out.left.size(); ++i) {
                state += 0.0104 * (r.out.left[i] - state);
                if (i >= 4800)
                    low[pass] += state * state;
            }
        }
        CHECK(low[1] > 1.5 * low[0]);
    }

    // The pitch envelope starts the note high and comes back to the key.
    {
        Runner r;
        r.values[kParameterSeq] = 0.0f;
        r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTriangle;
        r.values[kParameterPitchEnvAmount] = 12.0f;
        r.values[kParameterPitchEnvDecay] = 200.0f;
        r.dsp.noteOn(69);
        r.run(2400);
        // 50 ms at 440 Hz is 22 cycles; the envelope adds some.
        CHECK(risingZeros(r.out.left, 0) >= 30);
        r.run(48000);
        r.out = {};
        r.run(48000);
        CHECK(std::abs(risingZeros(r.out.left, 0) - 440) <= 1);
    }

    // Tone takes the high part away from the drive.
    {
        double steps[2]{};
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            r.values[kParameterSeq] = 0.0f;
            r.values[kParameterFilterCutoff] = 20000.0f;
            r.values[kParameterDriveType] = 3.0f;
            r.values[kParameterDriveTone] = pass == 0 ? 20000.0f : 300.0f;
            r.dsp.noteOn(45);
            r.run(24000);
            for (std::size_t i = 4801; i < r.out.left.size(); ++i)
                steps[pass] = std::max(
                    steps[pass],
                    std::abs(r.out.left[i] - r.out.left[i - 1])
                );
        }
        CHECK(steps[1] < 0.2 * steps[0]);
    }

    // Width makes the channels different and keeps their sum.
    {
        Rendered out[2];
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            r.values[kParameterSeq] = 0.0f;
            r.values[kParameterFilterCutoff] = 8000.0f;
            r.values[kParameterWidth] = pass == 0 ? 0.0f : 100.0f;
            r.dsp.noteOn(45);
            r.run(24000);
            out[pass] = r.out;
        }
        double difference = 0.0;
        for (std::size_t i = 0; i < out[1].left.size(); ++i) {
            difference = std::max(
                difference,
                std::abs(out[1].left[i] - out[1].right[i])
            );
            CHECK_NEAR(
                0.5 * (out[1].left[i] + out[1].right[i]),
                out[0].left[i],
                1e-9
            );
        }
        CHECK(difference > 0.05);
    }

    // An accent makes the step louder. A slide joins two steps: the level
    // does not fall between them.
    {
        double peaks[2]{};
        double floors[2]{1.0, 1.0};
        for (int pass = 0; pass < 2; ++pass) {
            Runner r;
            Pattern pattern = emptyPattern();
            for (int step = 0; step < kStepCount; ++step)
                pattern.steps[static_cast<std::size_t>(step)] =
                    Step(true, step % 2 == 0 ? 0 : 7, 0, 50, pass == 1, pass == 1);
            r.dsp.setPattern(pattern);
            r.values[kParameterAccent] = 100.0f;
            r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveSquare;
            r.values[kParameterFilterCutoff] = 20000.0f;
            r.transport.playing = true;
            r.dsp.noteOn(45);
            r.run(48000);
            CHECK(r.out.finite());
            peaks[pass] = r.out.peak(4800);
            // The highest level in every window of 10 ms.
            for (std::size_t from = 9600; from + 480 <= r.out.left.size();
                 from += 480) {
                double top = 0.0;
                for (std::size_t i = from; i < from + 480; ++i)
                    top = std::max(top, std::abs(r.out.left[i]));
                floors[pass] = std::min(floors[pass], top);
            }
        }
        CHECK(peaks[1] > 1.5 * peaks[0]);
        CHECK(floors[0] < 0.05);
        CHECK(floors[1] > 0.3);
    }

    // Every preset, every table and every drive process plays a finite
    // signal at a sensible level, at two sample rates.
    for (const double rate : {44100.0, 96000.0}) {
        for (const Program& program : kPrograms) {
            Runner r;
            r.dsp.setSampleRate(rate);
            r.values = program.values;
            r.dsp.reset(r.values);
            r.dsp.setPattern(program.pattern);
            r.transport.playing = true;
            r.dsp.noteOn(33);
            r.run(static_cast<int>(2.0 * rate));
            CHECK(r.out.finite());
            CHECK(r.out.peak() > 0.1);
            CHECK(r.out.peak() < 1.5);
        }
    }
    for (int table = 0; table < bassliner::dsp::kTableCount; ++table) {
        for (int drive = 0; drive < bassliner::dsp::kDriveTypeCount; ++drive) {
            Runner r;
            r.values[kParameterOsc1Wave] = bassliner::dsp::kWaveTable;
            r.values[kParameterOsc1Table] = static_cast<float>(table);
            r.values[kParameterOsc1Position] = 70.0f;
            r.values[kParameterOsc2Level] = 100.0f;
            r.values[kParameterDriveType] = static_cast<float>(drive);
            r.values[kParameterDriveAmount] = 100.0f;
            r.values[kParameterFilterResonance] = 100.0f;
            r.values[kParameterFilterCutoff] = 500.0f;
            r.values[kParameterFilterEnv] = 100.0f;
            r.values[kParameterFilterType] = static_cast<float>(table % 4);
            r.dsp.noteOn(24 + 6 * table);
            r.run(24000);
            CHECK(r.out.finite());
            CHECK(r.out.peak() > 0.02);
            CHECK(r.out.peak() < 4.0);
        }
    }
    return test::result("dsp");
}
