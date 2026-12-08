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
