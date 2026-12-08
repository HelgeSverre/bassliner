#pragma once

// The factory presets and the delay presets. README.md has both lists.

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

#include "Parameters.hpp"
#include "Pattern.hpp"
#include "drive.h"
#include "filter.h"
#include "lfo.h"
#include "oscillator.h"

namespace bassliner::plugin {

// A preset of the delay: the four controls of the delay.
struct DelayPreset {
    const char* name;
    float time; // index in dsp::kDelayTimes
    float feedback;
    float lowCut;
    float mix;
};

inline constexpr std::array<DelayPreset, 8> kDelayPresets{{
    {"Off", 4.0f, 0.0f, 250.0f, 0.0f},
    {"Trance 3/16", 5.0f, 38.0f, 300.0f, 18.0f},
    {"Wide 1/8", 4.0f, 30.0f, 300.0f, 15.0f},
    {"Offbeat 1/4", 7.0f, 45.0f, 400.0f, 20.0f},
    {"Triplet", 3.0f, 35.0f, 300.0f, 16.0f},
    {"Midbass slap", 2.0f, 12.0f, 600.0f, 14.0f},
    {"Midbass room", 0.0f, 25.0f, 800.0f, 10.0f},
    {"Dub 3/8", 8.0f, 55.0f, 500.0f, 22.0f},
}};

// True when two values of a parameter are the same for a user. A host can
// give a value back with a small rounding error.
inline bool sameValue(const std::uint32_t index, const float a,
                      const float b) noexcept {
    const ParameterSpec& spec = kParameterSpecs[index];
    if (spec.integer)
        return std::lround(a) == std::lround(b);
    if (spec.logarithmic)
        return std::abs(a - b) <= 0.002f * std::abs(b) + 1.0e-4f;
    return std::abs(a - b) <= 0.0005f * (spec.maximum - spec.minimum);
}

// The delay preset whose values are set. -1: none, the editor shows "Custom".
// With a mix of 0 there is no delay, which is the preset Off.
inline int delayPresetIndex(const ParameterValues& values) noexcept {
    if (values[kParameterDelayMix] <= 0.0f)
        return 0;
    for (std::size_t i = 1; i < kDelayPresets.size(); ++i) {
        const DelayPreset& preset = kDelayPresets[i];
        if (sameValue(kParameterDelayTime, values[kParameterDelayTime],
                      preset.time) &&
            sameValue(kParameterDelayFeedback, values[kParameterDelayFeedback],
                      preset.feedback) &&
            sameValue(kParameterDelayLowCut, values[kParameterDelayLowCut],
                      preset.lowCut) &&
            sameValue(kParameterDelayMix, values[kParameterDelayMix],
                      preset.mix))
            return static_cast<int>(i);
    }
    return -1;
}

// A factory preset: every parameter and the pattern.
struct Program {
    const char* name;
    ParameterValues values;
    Pattern pattern;
};

inline constexpr std::size_t kProgramCount = 27;

namespace detail {

struct Setting {
    std::uint32_t parameter;
    float value;
};

inline ParameterValues programValues(
    const std::initializer_list<Setting> settings) noexcept {
    ParameterValues values = defaultValues();
    for (const Setting& setting : settings)
        values[setting.parameter] =
            clampParameter(setting.parameter, setting.value);
    return values;
}

inline void setDelay(ParameterValues& values, const std::size_t preset) noexcept {
    values[kParameterDelayTime] = kDelayPresets[preset].time;
    values[kParameterDelayFeedback] = kDelayPresets[preset].feedback;
    values[kParameterDelayLowCut] = kDelayPresets[preset].lowCut;
    values[kParameterDelayMix] = kDelayPresets[preset].mix;
}

// A pattern from a text with one character for each step: `x` is a note,
// `^` a note one octave up, `.` a rest. A text shorter than 16 characters
// repeats.
inline Pattern programPattern(const char* const text, const int gate) noexcept {
    Pattern pattern;
    std::size_t length = 0;
    while (text[length] != 0)
        ++length;
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const char mark = text[i % length];
        pattern.steps[i] = {mark != '.', 0, mark == '^' ? 1 : 0, gate};
    }
    return pattern;
}

// One step of a line. A gate of 0 is a rest.
struct Note {
    int offset;
    int octave;
    int gate;
};

// A pattern from a list of steps. A list shorter than 16 steps repeats.
inline Pattern linePattern(const std::initializer_list<Note> notes) noexcept {
    Pattern pattern;
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const Note& note = notes.begin()[i % notes.size()];
        pattern.steps[i] = {
            note.gate > 0,
            note.offset,
            note.octave,
            note.gate > 0 ? note.gate : kGateDefault,
        };
    }
    return pattern;
}

inline std::array<Program, kProgramCount> makePrograms() noexcept {
    using namespace bassliner::dsp;
    std::array<Program, kProgramCount> programs{};

    programs[0] = {"Init", defaultValues(), Pattern{}};

    // A note on the second eighth of each beat.
    programs[1] = {
        "Offbeat classic",
        programValues({
            {kParameterSeqRate, 1.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 260.0f},
            {kParameterFilterResonance, 18.0f},
            {kParameterFilterEnv, 42.0f},
            {kParameterFilterDecay, 170.0f},
            {kParameterAmpRelease, 45.0f},
        }),
        programPattern(".x", 85),
    };

    // Three sixteenths after each beat.
    programs[2] = {
        "Rolling midbass",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 11.0f},
            {kParameterOsc2Level, 85.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 520.0f},
            {kParameterFilterResonance, 12.0f},
            {kParameterFilterEnv, 38.0f},
            {kParameterFilterDecay, 130.0f},
            {kParameterAmpRelease, 30.0f},
            {kParameterDriveType, kDriveRectify},
            {kParameterDriveAmount, 22.0f},
            {kParameterDriveMix, 45.0f},
        }),
        programPattern(".xxx", 70),
    };
    setDelay(programs[2].values, 5);

    // Triplets, with a rest on the beat. Twelve steps are one bar.
    programs[3] = {
        "Triplet bass",
        programValues({
            {kParameterSeqRate, 2.0f},
            {kParameterSeqSteps, 12.0f},
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterFilterCutoff, 210.0f},
            {kParameterFilterResonance, 45.0f},
            {kParameterFilterEnv, 48.0f},
            {kParameterFilterDecay, 120.0f},
            {kParameterAmpRelease, 40.0f},
        }),
        programPattern(".xx", 75),
    };

    // An eighth and two sixteenths.
    programs[4] = {
        "Gallop",
        programValues({
            {kParameterFilterCutoff, 380.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 40.0f},
            {kParameterFilterDecay, 110.0f},
            {kParameterAmpRelease, 70.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 40.0f},
        }),
        programPattern("x.xx", 80),
    };
    // The first note of each beat lasts to the end of its step.
    for (std::size_t i = 0; i < programs[4].pattern.steps.size(); i += 4)
        programs[4].pattern.steps[i].gate = 100;

    // Sixteenths that jump an octave.
    programs[5] = {
        "Octave jumper",
        programValues({
            {kParameterOsc2Level, 60.0f},
            {kParameterFilterCutoff, 450.0f},
            {kParameterFilterResonance, 22.0f},
            {kParameterFilterEnv, 35.0f},
            {kParameterFilterDecay, 140.0f},
            {kParameterAmpRelease, 35.0f},
        }),
        programPattern("xx^xx^x^", 60),
    };
    setDelay(programs[5].values, 1);

    // The Throaty table of the Virus. LFO 1 goes through the table from
    // the last frame to the first one in each step. LFO 2 moves Cutoff
    // over one bar.
    programs[6] = {
        "Growl",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 11.0f},
            {kParameterOsc1Position, 50.0f},
            {kParameterOsc2Wave, kWaveTriangle},
            {kParameterOsc2Tune, -12.0f},
            {kParameterOsc2Level, 55.0f},
            {kParameterFilterCutoff, 1600.0f},
            {kParameterFilterResonance, 24.0f},
            {kParameterFilterEnv, 15.0f},
            {kParameterFilterDecay, 200.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 50.0f},
            {lfoParameter(0, kLfoFieldShape), kLfoSawDown},
            {lfoParameter(0, kLfoFieldRate), 8.0f},
            {lfoParameter(0, kLfoFieldRestart), kLfoEachStep},
            {lfoParameter(0, kLfoFieldDest1), kDestinationPosition},
            {lfoParameter(0, kLfoFieldAmount1), 50.0f},
            {lfoParameter(1, kLfoFieldRate), 2.0f},
            {lfoParameter(1, kLfoFieldDest1), kDestinationCutoff},
            {lfoParameter(1, kLfoFieldAmount1), 30.0f},
        }),
        programPattern(".xxx", 95),
    };

    // A triangle with a very short filter envelope.
    programs[7] = {
        "Sub and click",
        programValues({
            {kParameterSeqRate, 1.0f},
            {kParameterOsc1Wave, kWaveTriangle},
            {kParameterFilterCutoff, 140.0f},
            {kParameterFilterEnv, 85.0f},
            {kParameterFilterDecay, 22.0f},
            {kParameterAmpRelease, 50.0f},
            {kParameterVolume, -4.0f},
        }),
        programPattern(".x", 85),
    };

    // Presets 8 to 15 have patterns after the Trance bank of HY-Plugins
    // HY-SeqCollection2, with changes. A step with a slide there has a gate
    // of 100 here.

    // Three sixteenths after each beat, the second and the last one an
    // octave up.
    programs[8] = {
        "Rolling octave",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 9.0f},
            {kParameterOsc2Level, 80.0f},
            {kParameterFilterCutoff, 420.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 40.0f},
            {kParameterFilterDecay, 120.0f},
            {kParameterAmpRelease, 30.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 30.0f},
        }),
        programPattern(".x^x.xx^", 65),
    };

    // Two offbeat notes, then three sixteenths that go up an octave.
    programs[9] = {
        "Offbeat lift",
        programValues({
            {kParameterOsc2Level, 65.0f},
            {kParameterFilterCutoff, 300.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 45.0f},
            {kParameterFilterDecay, 150.0f},
            {kParameterAmpRelease, 40.0f},
        }),
        programPattern(".x.x.^x^", 75),
    };
    setDelay(programs[9].values, 3);

    // Two offbeat notes, then two sixteenths and a rest.
    programs[10] = {
        "Skip roll",
        programValues({
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc1Width, 35.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 480.0f},
            {kParameterFilterResonance, 25.0f},
            {kParameterFilterEnv, 36.0f},
            {kParameterFilterDecay, 100.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 25.0f},
        }),
        programPattern(".x.x.xx.", 60),
    };
    setDelay(programs[10].values, 5);

    // Sixteenths on the key, with a low octave, a minor seventh and a fifth.
    programs[11] = {
        "Acid seventh",
        programValues({
            {kParameterFilterCutoff, 240.0f},
            {kParameterFilterResonance, 62.0f},
            {kParameterFilterEnv, 55.0f},
            {kParameterFilterDecay, 160.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 35.0f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {0, -1, 55},
            {10, 0, 55},
            {7, 0, 55},
            {0, 0, 100},
            {0, 0, 55},
            {0, 0, 100},
        }),
    };
    setDelay(programs[11].values, 1);

    // A minor chord that goes up into the next octave.
    programs[12] = {
        "Minor climb",
        programValues({
            {kParameterOsc2Level, 55.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 650.0f},
            {kParameterFilterResonance, 18.0f},
            {kParameterFilterEnv, 30.0f},
            {kParameterFilterDecay, 140.0f},
            {kParameterAmpRelease, 40.0f},
        }),
        linePattern({
            {0, 0, 55},
            {3, 0, 55},
            {7, 0, 55},
            {0, 0, 55},
            {3, 1, 55},
            {0, 1, 55},
            {0, 0, 55},
            {7, 0, 55},
        }),
    };
    setDelay(programs[12].values, 1);

    // A line of one bar over two octaves, in a minor key.
    programs[13] = {
        "Wide arp",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 0.0f},
            {kParameterOsc1Position, 40.0f},
            {kParameterOsc2Level, 40.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 900.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 28.0f},
            {kParameterFilterDecay, 180.0f},
            {kParameterAmpRelease, 60.0f},
            {lfoParameter(0, kLfoFieldRate), 1.0f},
            {lfoParameter(0, kLfoFieldDest1), kDestinationCutoff},
            {lfoParameter(0, kLfoFieldAmount1), 25.0f},
        }),
        linePattern({
            {0, 0, 50},
            {3, 0, 50},
            {7, 0, 50},
            {10, 0, 50},
            {2, 1, 50},
            {7, 1, 50},
            {10, 1, 50},
            {0, 2, 50},
            {10, 1, 50},
            {7, 1, 50},
            {2, 1, 50},
            {10, 0, 50},
            {7, 0, 50},
            {0, 1, 50},
            {3, 0, 50},
            {0, 0, 0},
        }),
    };
    setDelay(programs[13].values, 2);

    // Two low notes, then the key, with a rest at the end of each half
    // bar.
    programs[14] = {
        "Low drop",
        programValues({
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc2Wave, kWaveTriangle},
            {kParameterOsc2Tune, -12.0f},
            {kParameterOsc2Level, 75.0f},
            {kParameterFilterCutoff, 330.0f},
            {kParameterFilterResonance, 30.0f},
            {kParameterFilterEnv, 44.0f},
            {kParameterFilterDecay, 130.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 20.0f},
        }),
        linePattern({
            {0, -1, 60},
            {0, -1, 100},
            {0, 0, 60},
            {0, 0, 100},
            {0, 0, 60},
            {0, 0, 60},
            {0, 0, 60},
            {0, 0, 0},
        }),
    };

    // Two sixteenths, a rest and a sixteenth. The first note of each half
    // bar and one more are an octave up.
    programs[15] = {
        "Top hop",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 12.0f},
            {kParameterOsc2Detune, 6.0f},
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterCutoff, 520.0f},
            {kParameterFilterResonance, 28.0f},
            {kParameterFilterEnv, 38.0f},
            {kParameterFilterDecay, 110.0f},
            {kParameterAmpRelease, 30.0f},
            {kParameterDriveType, kDriveDigital},
            {kParameterDriveAmount, 18.0f},
        }),
        linePattern({
            {0, 1, 60},
            {0, 0, 60},
            {0, 0, 0},
            {0, 0, 100},
            {0, 1, 60},
            {0, 1, 60},
            {0, 0, 0},
            {0, 0, 60},
        }),
    };
    setDelay(programs[15].values, 4);

    // Presets 16 to 20 have patterns after the factory bank of HY-Plugins
    // HY-SEQ32, with changes.

    // Sixteenths that get longer through each beat. The source has a rise
    // of the velocity; here it is a rise of the gate.
    programs[16] = {
        "Ramp roll",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 8.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 300.0f},
            {kParameterFilterResonance, 22.0f},
            {kParameterFilterEnv, 46.0f},
            {kParameterFilterDecay, 190.0f},
            {kParameterAmpRelease, 25.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 30.0f},
        }),
        linePattern({
            {0, 0, 30},
            {0, 0, 45},
            {0, 0, 65},
            {0, 0, 90},
        }),
    };

    // A note on every third sixteenth, then two short notes an octave up.
    // Twelve steps: the pattern moves against the bar.
    programs[17] = {
        "Dotted push",
        programValues({
            {kParameterSeqSteps, 12.0f},
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 60.0f},
            {kParameterFilterCutoff, 360.0f},
            {kParameterFilterResonance, 26.0f},
            {kParameterFilterEnv, 40.0f},
            {kParameterFilterDecay, 150.0f},
            {kParameterAmpRelease, 45.0f},
        }),
        linePattern({
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 70},
            {0, 1, 30},
            {0, 1, 30},
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 70},
        }),
    };
    setDelay(programs[17].values, 2);

    // Three and three and two sixteenths, two times, with a note a whole
    // tone down before the last one.
    programs[18] = {
        "Three three two",
        programValues({
            {kParameterOsc2Level, 75.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 400.0f},
            {kParameterFilterResonance, 16.0f},
            {kParameterFilterEnv, 42.0f},
            {kParameterFilterDecay, 160.0f},
            {kParameterAmpRelease, 50.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 35.0f},
        }),
        linePattern({
            {0, 0, 80},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 80},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 80},
            {0, 0, 0},
            {0, 0, 80},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 80},
            {0, 0, 0},
            {0, 0, 0},
            {-2, 0, 60},
            {0, 0, 60},
        }),
    };
    setDelay(programs[18].values, 5);

    // Sixteenths: the key, an octave down, an octave up, the key.
    programs[19] = {
        "Octave weave",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 2.0f},
            {kParameterOsc1Position, 30.0f},
            {kParameterOsc2Level, 45.0f},
            {kParameterFilterCutoff, 500.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 34.0f},
            {kParameterFilterDecay, 120.0f},
            {kParameterAmpRelease, 30.0f},
            {lfoParameter(0, kLfoFieldRate), 2.0f},
            {lfoParameter(0, kLfoFieldDest1), kDestinationPosition},
            {lfoParameter(0, kLfoFieldAmount1), 40.0f},
        }),
        linePattern({
            {0, 0, 60},
            {0, -1, 60},
            {0, 1, 45},
            {0, 0, 60},
        }),
    };
    setDelay(programs[19].values, 1);

    // Sixteenths on the key, with the minor second and a minor third an
    // octave up.
    programs[20] = {
        "Phrygian line",
        programValues({
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc1Width, 30.0f},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 55.0f},
            {kParameterFilterCutoff, 280.0f},
            {kParameterFilterResonance, 48.0f},
            {kParameterFilterEnv, 50.0f},
            {kParameterFilterDecay, 140.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 25.0f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {1, 0, 55},
            {0, 0, 55},
            {3, 1, 55},
            {0, 0, 55},
        }),
    };
    setDelay(programs[20].values, 3);

    // Presets 21 to 26 have patterns after the Aequor Sound basses and the
    // Acid bank of HY-SeqCollection2, with changes. The notes are moved so
    // that the main note of the line is the held key.

    // A rolling line around the key: a tone down, the key an octave down,
    // the key, a tone up.
    programs[21] = {
        "Rolling line",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 10.0f},
            {kParameterOsc2Level, 80.0f},
            {kParameterFilterCutoff, 380.0f},
            {kParameterFilterResonance, 18.0f},
            {kParameterFilterEnv, 42.0f},
            {kParameterFilterDecay, 130.0f},
            {kParameterAmpRelease, 30.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 30.0f},
        }),
        linePattern({
            {-2, 0, 60},
            {0, -1, 60},
            {0, 0, 60},
            {2, 0, 60},
            {-2, 0, 60},
            {0, -1, 60},
            {0, 0, 60},
            {0, 0, 60},
        }),
    };
    setDelay(programs[21].values, 5);

    // Three sixteenths after each beat, with a minor third down in the
    // first beat of each half bar.
    programs[22] = {
        "Third drop",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 8.0f},
            {kParameterOsc1Position, 40.0f},
            {kParameterOsc2Level, 60.0f},
            {kParameterFilterCutoff, 450.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 40.0f},
            {kParameterFilterDecay, 140.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 30.0f},
        }),
        linePattern({
            {0, 0, 0},
            {0, 0, 70},
            {-3, 0, 70},
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 70},
            {0, 0, 70},
            {0, 0, 70},
        }),
    };

    // Sixteenths on the key with a fourth on step 6 and a high fourth on
    // step 12. Twelve steps: the pattern moves against the bar.
    programs[23] = {
        "Fourth hit",
        programValues({
            {kParameterSeqSteps, 12.0f},
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc1Width, 40.0f},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 65.0f},
            {kParameterFilterCutoff, 340.0f},
            {kParameterFilterResonance, 30.0f},
            {kParameterFilterEnv, 45.0f},
            {kParameterFilterDecay, 120.0f},
            {kParameterAmpRelease, 30.0f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {5, 0, 80},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {5, 1, 80},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
        }),
    };
    setDelay(programs[23].values, 1);

    // The key an octave down on every other sixteenth, and a line above it:
    // a fifth, a major third, a fifth, a second.
    programs[24] = {
        "Low and high",
        programValues({
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 600.0f},
            {kParameterFilterResonance, 16.0f},
            {kParameterFilterEnv, 34.0f},
            {kParameterFilterDecay, 150.0f},
            {kParameterAmpRelease, 40.0f},
        }),
        linePattern({
            {0, -1, 70},
            {7, 0, 70},
            {0, -1, 70},
            {4, 0, 70},
            {0, -1, 70},
            {7, 0, 70},
            {0, -1, 70},
            {2, 0, 70},
        }),
    };
    setDelay(programs[24].values, 1);

    // Five sixteenths: the key two times, a minor seventh, a minor third,
    // the key. Five steps: the pattern moves against the bar.
    programs[25] = {
        "Five roll",
        programValues({
            {kParameterSeqSteps, 5.0f},
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 13.0f},
            {kParameterOsc1Position, 25.0f},
            {kParameterOsc2Wave, kWaveTriangle},
            {kParameterOsc2Tune, -12.0f},
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterCutoff, 700.0f},
            {kParameterFilterResonance, 22.0f},
            {kParameterFilterEnv, 30.0f},
            {kParameterFilterDecay, 110.0f},
            {kParameterAmpRelease, 30.0f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {10, 0, 100},
            {3, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
        }),
    };
    setDelay(programs[25].values, 2);

    // A line of one bar in a minor key, with a minor sixth at the top.
    programs[26] = {
        "Minor acid",
        programValues({
            {kParameterFilterCutoff, 220.0f},
            {kParameterFilterResonance, 65.0f},
            {kParameterFilterEnv, 58.0f},
            {kParameterFilterDecay, 150.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 30.0f},
        }),
        linePattern({
            {0, 0, 50},
            {3, -1, 50},
            {5, 0, 100},
            {0, 0, 50},
            {3, 0, 50},
            {7, 0, 100},
            {0, 0, 50},
            {3, 0, 50},
            {5, 0, 50},
            {3, 0, 50},
            {5, 0, 50},
            {8, 0, 50},
            {3, 0, 100},
            {0, 0, 50},
            {7, 0, 100},
            {3, 0, 50},
        }),
    };
    setDelay(programs[26].values, 3);

    return programs;
}

} // namespace detail

inline const std::array<Program, kProgramCount> kPrograms = detail::makePrograms();

// The factory preset whose values and pattern are set. -1: none, the editor
// shows "Custom".
inline int programIndex(const ParameterValues& values,
                        const Pattern& pattern) noexcept {
    for (std::size_t program = 0; program < kPrograms.size(); ++program) {
        if (!(kPrograms[program].pattern == pattern))
            continue;
        bool same = true;
        for (std::uint32_t i = 0; i < kParameterCount && same; ++i)
            same = sameValue(i, values[i], kPrograms[program].values[i]);
        if (same)
            return static_cast<int>(program);
    }
    return -1;
}

} // namespace bassliner::plugin
