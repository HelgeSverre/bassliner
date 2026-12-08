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
// `^` a note one octave up, `.` a rest. `X` and `!` are `x` and `^` with an
// accent. A text shorter than 16 characters repeats.
inline Pattern programPattern(const char* const text, const int gate) noexcept {
    Pattern pattern;
    std::size_t length = 0;
    while (text[length] != 0)
        ++length;
    for (std::size_t i = 0; i < pattern.steps.size(); ++i) {
        const char mark = text[i % length];
        pattern.steps[i] = {
            mark != '.',
            0,
            mark == '^' || mark == '!' ? 1 : 0,
            gate,
            false,
            mark == 'X' || mark == '!',
        };
    }
    return pattern;
}

// The marks of a step of a line.
inline constexpr int kSlide = 1;
inline constexpr int kAccent = 2;

// One step of a line. A gate of 0 is a rest.
struct Note {
    int offset;
    int octave;
    int gate;
    int marks = 0;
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
            (note.marks & kSlide) != 0,
            (note.marks & kAccent) != 0,
        };
    }
    return pattern;
}

inline std::array<Program, kProgramCount> makePrograms() noexcept {
    using namespace bassliner::dsp;
    std::array<Program, kProgramCount> programs{};

    programs[0] = {"Init", defaultValues(), Pattern{}};

    // A note on the second eighth of each beat. The filter starts open and
    // closes in the length of the note.
    programs[1] = {
        "Offbeat classic",
        programValues({
            {kParameterSeqRate, 1.0f},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 4.0f},
            {kParameterOsc2Level, 60.0f},
            {kParameterFilterCutoff, 160.0f},
            {kParameterFilterResonance, 5.0f},
            {kParameterFilterEnv, 75.0f},
            {kParameterFilterDecay, 450.0f},
            {kParameterFilterSustain, 8.0f},
            {kParameterAmpRelease, 60.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 20.0f},
            {kParameterDriveTone, 6000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterPitchEnvAmount, 7.0f},
            {kParameterPitchEnvDecay, 30.0f},
            {kParameterWidth, 30.0f},
            {kParameterVolume, -6.0f},
        }),
        programPattern(".x", 90),
    };

    // Three sixteenths after each beat. The first one is the soft one.
    programs[2] = {
        "Rolling midbass",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 5.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 210.0f},
            {kParameterFilterResonance, 8.0f},
            {kParameterFilterEnv, 65.0f},
            {kParameterFilterDecay, 300.0f},
            {kParameterFilterSustain, 5.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 25.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 35.0f},
            {kParameterAccent, 55.0f},
            {kParameterVolume, -9.0f},
        }),
        programPattern(".xXX", 65),
    };

    // Triplets, with a rest on the beat. Twelve steps are one bar.
    programs[3] = {
        "Triplet bass",
        programValues({
            {kParameterSeqRate, 2.0f},
            {kParameterSeqSteps, 12.0f},
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterCutoff, 240.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 330.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 30.0f},
            {kParameterDriveTone, 4500.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterAccent, 50.0f},
            {kParameterVolume, -8.0f},
        }),
        programPattern(".xX", 70),
    };

    // Two sixteenths before each beat. The second one is short.
    programs[4] = {
        "Gallop",
        programValues({
            {kParameterFilterCutoff, 220.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 65.0f},
            {kParameterFilterDecay, 260.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 35.0f},
            {kParameterDriveTone, 4500.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterPitchEnvAmount, 5.0f},
            {kParameterPitchEnvDecay, 25.0f},
            {kParameterAccent, 45.0f},
            {kParameterVolume, -6.0f},
        }),
        linePattern({
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 80, kAccent},
            {0, 0, 55},
        }),
    };

    // Sixteenths that jump an octave. A low note before a jump slides up.
    programs[5] = {
        "Octave jumper",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 12.0f},
            {kParameterOsc2Level, 35.0f},
            {kParameterFilterCutoff, 180.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 280.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 25.0f},
            {kParameterWidth, 30.0f},
            {kParameterSlideTime, 60.0f},
            {kParameterAccent, 40.0f},
            {kParameterVolume, -9.0f},
        }),
        linePattern({
            {0, 0, 60},
            {0, 0, 60, kSlide},
            {0, 1, 60, kAccent},
            {0, 0, 60},
            {0, 0, 60, kSlide},
            {0, 1, 60, kAccent},
            {0, 0, 60, kSlide},
            {0, 1, 60, kAccent},
        }),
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
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 15.0f},
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterCutoff, 500.0f},
            {kParameterFilterResonance, 25.0f},
            {kParameterFilterEnv, 15.0f},
            {kParameterFilterDecay, 300.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 45.0f},
            {kParameterDriveTone, 3500.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterWidth, 50.0f},
            {kParameterVolume, -6.5f},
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

    // A sine with a saw above it. A short filter envelope and a short pitch
    // envelope make the click.
    programs[7] = {
        "Sub and click",
        programValues({
            {kParameterSeqRate, 1.0f},
            {kParameterFilterCutoff, 90.0f},
            {kParameterFilterEnv, 100.0f},
            {kParameterFilterDecay, 60.0f},
            {kParameterAmpRelease, 60.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 70.0f},
            {kParameterPitchEnvAmount, 12.0f},
            {kParameterPitchEnvDecay, 30.0f},
            {kParameterVolume, -6.0f},
        }),
        programPattern(".x", 90),
    };

    // Presets 8 to 15 have patterns after the Trance bank of HY-Plugins
    // HY-SeqCollection2, with changes.

    // Three sixteenths after each beat, the second and the last one an
    // octave up.
    programs[8] = {
        "Rolling octave",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 6.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 150.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 65.0f},
            {kParameterFilterDecay, 320.0f},
            {kParameterFilterSustain, 5.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 30.0f},
            {kParameterDriveTone, 5500.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 30.0f},
            {kParameterAccent, 50.0f},
            {kParameterVolume, -9.0f},
        }),
        programPattern(".x!X.xX!", 65),
    };

    // Two offbeat notes, then three sixteenths that go up an octave.
    programs[9] = {
        "Offbeat lift",
        programValues({
            {kParameterOsc2Wave, kWaveSquare},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 45.0f},
            {kParameterFilterCutoff, 120.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 70.0f},
            {kParameterFilterDecay, 420.0f},
            {kParameterFilterSustain, 6.0f},
            {kParameterAmpRelease, 50.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterWidth, 25.0f},
            {kParameterAccent, 40.0f},
            {kParameterVolume, -2.0f},
        }),
        programPattern(".x.x.!x!", 75),
    };
    setDelay(programs[9].values, 3);

    // Two offbeat notes, then two sixteenths and a rest.
    programs[10] = {
        "Skip roll",
        programValues({
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc1Width, 35.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 300.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 55.0f},
            {kParameterFilterDecay, 260.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 25.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterAccent, 45.0f},
            {kParameterVolume, -5.0f},
        }),
        programPattern(".x.x.xX.", 60),
    };

    // Sixteenths on the key, with a low octave, a minor seventh and a fifth.
    // Two notes slide.
    programs[11] = {
        "Acid seventh",
        programValues({
            {kParameterFilterCutoff, 200.0f},
            {kParameterFilterResonance, 70.0f},
            {kParameterFilterEnv, 55.0f},
            {kParameterFilterDecay, 350.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 40.0f},
            {kParameterDriveTone, 6000.0f},
            {kParameterAccent, 70.0f},
            {kParameterVolume, -4.5f},
        }),
        linePattern({
            {0, 0, 55, kAccent},
            {0, 0, 55},
            {0, -1, 55},
            {10, 0, 55, kAccent},
            {7, 0, 55},
            {0, 0, 100, kSlide},
            {0, 0, 55},
            {0, 0, 100, kSlide},
        }),
    };
    setDelay(programs[11].values, 1);

    // A minor chord that goes up into the next octave.
    programs[12] = {
        "Minor climb",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 12.0f},
            {kParameterOsc2Level, 30.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 300.0f},
            {kParameterFilterResonance, 12.0f},
            {kParameterFilterEnv, 50.0f},
            {kParameterFilterDecay, 350.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 25.0f},
            {kParameterWidth, 40.0f},
            {kParameterAccent, 40.0f},
            {kParameterVolume, -12.5f},
        }),
        linePattern({
            {0, 0, 55},
            {3, 0, 55},
            {7, 0, 55},
            {0, 0, 55},
            {3, 1, 55, kAccent},
            {0, 1, 55, kAccent},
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
            {kParameterOsc2Level, 0.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 400.0f},
            {kParameterFilterResonance, 12.0f},
            {kParameterFilterEnv, 45.0f},
            {kParameterFilterDecay, 400.0f},
            {kParameterAmpRelease, 60.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 20.0f},
            {kParameterWidth, 60.0f},
            {kParameterVolume, -9.5f},
            {lfoParameter(0, kLfoFieldRate), 1.0f},
            {lfoParameter(0, kLfoFieldDest1), kDestinationCutoff},
            {lfoParameter(0, kLfoFieldAmount1), 20.0f},
        }),
        linePattern({
            {0, 0, 50},
            {3, 0, 50},
            {7, 0, 50},
            {10, 0, 50},
            {2, 1, 50},
            {7, 1, 50},
            {10, 1, 50},
            {0, 2, 50, kAccent},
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
    // bar. The second low note slides up to the key.
    programs[14] = {
        "Low drop",
        programValues({
            {kParameterOsc1Wave, kWaveSquare},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 50.0f},
            {kParameterFilterCutoff, 220.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 300.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 25.0f},
            {kParameterDriveTone, 4000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterSlideTime, 80.0f},
            {kParameterAccent, 45.0f},
            {kParameterVolume, -9.0f},
        }),
        linePattern({
            {0, -1, 60},
            {0, -1, 60, kSlide},
            {0, 0, 60, kAccent},
            {0, 0, 60, kSlide},
            {0, 0, 60},
            {0, 0, 60, kAccent},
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
            {kParameterOsc2Level, 40.0f},
            {kParameterFilterCutoff, 200.0f},
            {kParameterFilterResonance, 20.0f},
            {kParameterFilterEnv, 55.0f},
            {kParameterFilterDecay, 260.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveDigital},
            {kParameterDriveAmount, 18.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 35.0f},
            {kParameterSlideTime, 70.0f},
            {kParameterAccent, 40.0f},
            {kParameterVolume, -8.0f},
        }),
        linePattern({
            {0, 1, 60, kAccent},
            {0, 0, 60},
            {0, 0, 0},
            {0, 0, 60, kSlide},
            {0, 1, 60, kAccent},
            {0, 1, 60},
            {0, 0, 0},
            {0, 0, 60},
        }),
    };
    setDelay(programs[15].values, 4);

    // Presets 16 to 20 have patterns after the factory bank of HY-Plugins
    // HY-SEQ32, with changes. A rise of the velocity there is an accent
    // here.

    // Sixteenths that get longer and louder through each beat.
    programs[16] = {
        "Ramp roll",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 5.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 200.0f},
            {kParameterFilterResonance, 12.0f},
            {kParameterFilterEnv, 68.0f},
            {kParameterFilterDecay, 380.0f},
            {kParameterFilterSustain, 5.0f},
            {kParameterAmpRelease, 30.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 30.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 25.0f},
            {kParameterAccent, 55.0f},
            {kParameterVolume, -7.5f},
        }),
        linePattern({
            {0, 0, 30},
            {0, 0, 45},
            {0, 0, 65, kAccent},
            {0, 0, 90, kAccent},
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
            {kParameterFilterCutoff, 170.0f},
            {kParameterFilterResonance, 18.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 330.0f},
            {kParameterAmpRelease, 45.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 30.0f},
            {kParameterAccent, 45.0f},
            {kParameterVolume, -6.0f},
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
            {0, 1, 30, kAccent},
            {0, 1, 30, kAccent},
            {0, 0, 70},
            {0, 0, 0},
            {0, 0, 0},
            {0, 0, 70},
        }),
    };
    setDelay(programs[17].values, 2);

    // Three and three and two sixteenths, two times, with a note a whole
    // tone down that slides into the last one.
    programs[18] = {
        "Three three two",
        programValues({
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Detune, 4.0f},
            {kParameterOsc2Level, 60.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 330.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 420.0f},
            {kParameterAmpRelease, 50.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 35.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 40.0f},
            {kParameterWidth, 25.0f},
            {kParameterSlideTime, 90.0f},
            {kParameterVolume, -7.0f},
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
            {-2, 0, 60, kSlide},
            {0, 0, 60},
        }),
    };
    setDelay(programs[18].values, 5);

    // Sixteenths: the key, an octave down, an octave up, the key. The low
    // note slides to the high one.
    programs[19] = {
        "Octave weave",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 2.0f},
            {kParameterOsc1Position, 30.0f},
            {kParameterOsc2Level, 0.0f},
            {kParameterFilterCutoff, 220.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 50.0f},
            {kParameterFilterDecay, 280.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 45.0f},
            {kParameterSlideTime, 70.0f},
            {kParameterAccent, 40.0f},
            {kParameterVolume, -7.0f},
            {lfoParameter(0, kLfoFieldRate), 2.0f},
            {lfoParameter(0, kLfoFieldDest1), kDestinationPosition},
            {lfoParameter(0, kLfoFieldAmount1), 40.0f},
        }),
        linePattern({
            {0, 0, 60},
            {0, -1, 60, kSlide},
            {0, 1, 45, kAccent},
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
            {kParameterFilterCutoff, 160.0f},
            {kParameterFilterResonance, 40.0f},
            {kParameterFilterEnv, 60.0f},
            {kParameterFilterDecay, 300.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 25.0f},
            {kParameterDriveTone, 4500.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterSlideTime, 80.0f},
            {kParameterAccent, 55.0f},
            {kParameterVolume, -7.5f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {1, 0, 55, kSlide | kAccent},
            {0, 0, 55},
            {3, 1, 55, kAccent},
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
            {kParameterOsc2Detune, 6.0f},
            {kParameterOsc2Level, 70.0f},
            {kParameterFilterCutoff, 210.0f},
            {kParameterFilterResonance, 10.0f},
            {kParameterFilterEnv, 65.0f},
            {kParameterFilterDecay, 320.0f},
            {kParameterFilterSustain, 5.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterDriveType, kDriveSoft},
            {kParameterDriveAmount, 30.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 30.0f},
            {kParameterAccent, 50.0f},
            {kParameterVolume, -7.0f},
        }),
        linePattern({
            {-2, 0, 60},
            {0, -1, 60},
            {0, 0, 60, kAccent},
            {2, 0, 60, kAccent},
            {-2, 0, 60},
            {0, -1, 60},
            {0, 0, 60, kAccent},
            {0, 0, 60, kAccent},
        }),
    };

    // Three sixteenths after each beat, with a minor third down in the
    // first beat of each half bar.
    programs[22] = {
        "Third drop",
        programValues({
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 8.0f},
            {kParameterOsc1Position, 40.0f},
            {kParameterOsc2Level, 0.0f},
            {kParameterFilterCutoff, 200.0f},
            {kParameterFilterResonance, 15.0f},
            {kParameterFilterEnv, 55.0f},
            {kParameterFilterDecay, 320.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveLight},
            {kParameterDriveAmount, 30.0f},
            {kParameterDriveTone, 5000.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 35.0f},
            {kParameterWidth, 30.0f},
            {kParameterAccent, 50.0f},
            {kParameterVolume, -4.0f},
        }),
        linePattern({
            {0, 0, 0},
            {0, 0, 70},
            {-3, 0, 70, kAccent},
            {0, 0, 70, kAccent},
            {0, 0, 0},
            {0, 0, 70},
            {0, 0, 70, kAccent},
            {0, 0, 70, kAccent},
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
            {kParameterFilterCutoff, 150.0f},
            {kParameterFilterResonance, 25.0f},
            {kParameterFilterEnv, 62.0f},
            {kParameterFilterDecay, 280.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterAccent, 60.0f},
            {kParameterVolume, -9.0f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {5, 0, 80, kAccent},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {0, 0, 55},
            {5, 1, 80, kAccent},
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
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 12.0f},
            {kParameterOsc2Level, 25.0f},
            {kParameterFilterType, kFilterLowPass12},
            {kParameterFilterCutoff, 260.0f},
            {kParameterFilterResonance, 12.0f},
            {kParameterFilterEnv, 50.0f},
            {kParameterFilterDecay, 330.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 40.0f},
            {kParameterAccent, 35.0f},
            {kParameterVolume, -11.5f},
        }),
        linePattern({
            {0, -1, 70},
            {7, 0, 70, kAccent},
            {0, -1, 70},
            {4, 0, 70, kAccent},
            {0, -1, 70},
            {7, 0, 70, kAccent},
            {0, -1, 70},
            {2, 0, 70, kAccent},
        }),
    };
    setDelay(programs[24].values, 1);

    // Five sixteenths: the key two times, a minor seventh that slides to a
    // minor third, the key. Five steps: the pattern moves against the bar.
    programs[25] = {
        "Five roll",
        programValues({
            {kParameterSeqSteps, 5.0f},
            {kParameterOsc1Wave, kWaveTable},
            {kParameterOsc1Table, 13.0f},
            {kParameterOsc1Position, 25.0f},
            {kParameterOsc2Wave, kWaveSaw},
            {kParameterOsc2Tune, 0.0f},
            {kParameterOsc2Level, 30.0f},
            {kParameterFilterCutoff, 300.0f},
            {kParameterFilterResonance, 18.0f},
            {kParameterFilterEnv, 45.0f},
            {kParameterFilterDecay, 260.0f},
            {kParameterAmpRelease, 35.0f},
            {kParameterSubOctave, 0.0f},
            {kParameterSubLevel, 30.0f},
            {kParameterWidth, 40.0f},
            {kParameterSlideTime, 80.0f},
            {kParameterAccent, 45.0f},
            {kParameterVolume, -8.5f},
        }),
        linePattern({
            {0, 0, 55},
            {0, 0, 55},
            {10, 0, 55, kSlide | kAccent},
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
    // Four notes slide.
    programs[26] = {
        "Minor acid",
        programValues({
            {kParameterFilterCutoff, 180.0f},
            {kParameterFilterResonance, 68.0f},
            {kParameterFilterEnv, 58.0f},
            {kParameterFilterDecay, 330.0f},
            {kParameterAmpRelease, 40.0f},
            {kParameterDriveType, kDriveHard},
            {kParameterDriveAmount, 35.0f},
            {kParameterDriveTone, 6000.0f},
            {kParameterAccent, 70.0f},
            {kParameterVolume, -4.5f},
        }),
        linePattern({
            {0, 0, 50},
            {3, -1, 50},
            {5, 0, 50, kSlide},
            {0, 0, 50},
            {3, 0, 50},
            {7, 0, 50, kSlide | kAccent},
            {0, 0, 50},
            {3, 0, 50},
            {5, 0, 50},
            {3, 0, 50},
            {5, 0, 50},
            {8, 0, 50, kAccent},
            {3, 0, 50, kSlide},
            {0, 0, 50},
            {7, 0, 50, kSlide | kAccent},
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
