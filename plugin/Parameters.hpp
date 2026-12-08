#pragma once

// The parameter list. README.md has the same list: change that file first.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include "wavetable.h"

namespace bassliner::plugin {

// Hosts store these IDs in sessions. Do not rename, reorder, or remove an
// entry. Add new parameters at the end.
enum ParameterId : std::uint32_t {
    kParameterSeq = 0,
    kParameterSeqRate,
    kParameterSeqSteps,
    kParameterSeqSwing,
    kParameterSeqLatch,
    kParameterSeqRestart,
    kParameterOsc1Wave,
    kParameterOsc1Tune,
    kParameterOsc1Width,
    kParameterOsc1Table,
    kParameterOsc1Position,
    kParameterOsc2Wave,
    kParameterOsc2Tune,
    kParameterOsc2Detune,
    kParameterOsc2Level,
    kParameterFilterType,
    kParameterFilterCutoff,
    kParameterFilterResonance,
    kParameterFilterEnv,
    kParameterFilterKey,
    kParameterAmpAttack,
    kParameterAmpDecay,
    kParameterAmpSustain,
    kParameterAmpRelease,
    kParameterFilterAttack,
    kParameterFilterDecay,
    kParameterFilterSustain,
    kParameterFilterRelease,
    kParameterDriveType,
    kParameterDriveAmount,
    kParameterDriveMix,
    kParameterDelayTime,
    kParameterDelayFeedback,
    kParameterDelayLowCut,
    kParameterDelayMix,
    kParameterVolume,
    kParameterLfo1Shape,
    kParameterLfo1Rate,
    kParameterLfo1Phase,
    kParameterLfo1Fade,
    kParameterLfo1Restart,
    kParameterLfo1Dest1,
    kParameterLfo1Amount1,
    kParameterLfo1Dest2,
    kParameterLfo1Amount2,
    kParameterLfo2Shape,
    kParameterLfo2Rate,
    kParameterLfo2Phase,
    kParameterLfo2Fade,
    kParameterLfo2Restart,
    kParameterLfo2Dest1,
    kParameterLfo2Amount1,
    kParameterLfo2Dest2,
    kParameterLfo2Amount2,
    kParameterLfo3Shape,
    kParameterLfo3Rate,
    kParameterLfo3Phase,
    kParameterLfo3Fade,
    kParameterLfo3Restart,
    kParameterLfo3Dest1,
    kParameterLfo3Amount1,
    kParameterLfo3Dest2,
    kParameterLfo3Amount2,
    kParameterSubWave,
    kParameterSubOctave,
    kParameterSubLevel,
    kParameterPitchEnvAmount,
    kParameterPitchEnvDecay,
    kParameterDriveTone,
    kParameterWidth,
    kParameterSlideTime,
    kParameterAccent,
    kParameterCount
};

inline constexpr int kLfoCount = 3;
// Each LFO can move this many controls.
inline constexpr int kLfoSlots = 2;

// The parameters of one LFO, in the order of the list.
enum LfoField : std::uint32_t {
    kLfoFieldShape = 0,
    kLfoFieldRate,
    kLfoFieldPhase,
    kLfoFieldFade,
    kLfoFieldRestart,
    kLfoFieldDest1,
    kLfoFieldAmount1,
    kLfoFieldDest2,
    kLfoFieldAmount2,
    kLfoFieldCount
};

constexpr std::uint32_t lfoParameter(const int lfo,
                                     const std::uint32_t field) noexcept {
    return kParameterLfo1Shape +
           static_cast<std::uint32_t>(lfo) * kLfoFieldCount + field;
}

// The destination and the amount of one connection. `slot` is 0 or 1.
constexpr std::uint32_t lfoDestination(const int lfo, const int slot) noexcept {
    return lfoParameter(lfo, slot == 0 ? kLfoFieldDest1 : kLfoFieldDest2);
}

constexpr std::uint32_t lfoAmount(const int lfo, const int slot) noexcept {
    return lfoParameter(lfo, slot == 0 ? kLfoFieldAmount1 : kLfoFieldAmount2);
}

struct ParameterSpec {
    const char* name;
    const char* symbol;
    const char* unit;
    float minimum;
    float maximum;
    float defaultValue;
    bool integer;
    bool logarithmic;
    bool automatable;
};

#define BASSLINER_LFO_SPECS(n)                                                 \
    {"LFO " #n " Shape", "lfo" #n "_shape", "", 0.0f, 5.0f, 0.0f, true, false, \
     true},                                                                    \
        {"LFO " #n " Rate", "lfo" #n "_rate", "", 0.0f, 10.0f, 6.0f, true,     \
         false, true},                                                         \
        {"LFO " #n " Phase", "lfo" #n "_phase", "deg", 0.0f, 360.0f, 0.0f,     \
         false, false, true},                                                  \
        {"LFO " #n " Fade", "lfo" #n "_fade", "ms", 0.0f, 2000.0f, 0.0f,       \
         false, false, true},                                                  \
        {"LFO " #n " Restart", "lfo" #n "_restart", "", 0.0f, 2.0f, 0.0f,      \
         true, false, true},                                                   \
        {"LFO " #n " Destination 1", "lfo" #n "_dest1", "", 0.0f, 10.0f, 0.0f, \
         true, false, false},                                                  \
        {"LFO " #n " Amount 1", "lfo" #n "_amount1", "%", -100.0f, 100.0f,     \
         0.0f, false, false, true},                                            \
        {"LFO " #n " Destination 2", "lfo" #n "_dest2", "", 0.0f, 10.0f, 0.0f, \
         true, false, false},                                                  \
        {"LFO " #n " Amount 2", "lfo" #n "_amount2", "%", -100.0f, 100.0f,     \
         0.0f, false, false, true}

inline constexpr std::array<ParameterSpec, kParameterCount> kParameterSpecs{{
    {"Sequencer", "seq", "", 0.0f, 1.0f, 1.0f, true, false, true},
    {"Seq Rate", "seq_rate", "", 0.0f, 5.0f, 3.0f, true, false, true},
    {"Seq Steps", "seq_steps", "", 1.0f, 16.0f, 16.0f, true, false, true},
    {"Seq Swing", "seq_swing", "%", 0.0f, 100.0f, 0.0f, false, false, true},
    {"Seq Latch", "seq_latch", "", 0.0f, 1.0f, 0.0f, true, false, true},
    {"Seq Restart", "seq_restart", "", 0.0f, 1.0f, 0.0f, true, false, true},
    {"Osc 1 Wave", "osc1_wave", "", 0.0f, 3.0f, 0.0f, true, false, true},
    {"Osc 1 Tune", "osc1_tune", "st", -24.0f, 24.0f, 0.0f, true, false, true},
    {"Osc 1 Width", "osc1_width", "%", 5.0f, 95.0f, 50.0f, false, false, true},
    // A change of table while a note plays makes a click.
    {"Osc 1 Table", "osc1_table", "", 0.0f, dsp::kTableCount - 1.0f, 0.0f, true,
     false, false},
    {"Osc 1 Position", "osc1_position", "%", 0.0f, 100.0f, 0.0f, false, false,
     true},
    {"Osc 2 Wave", "osc2_wave", "", 0.0f, 2.0f, 1.0f, true, false, true},
    {"Osc 2 Tune", "osc2_tune", "st", -24.0f, 24.0f, -12.0f, true, false, true},
    {"Osc 2 Detune", "osc2_detune", "ct", -50.0f, 50.0f, 0.0f, false, false,
     true},
    {"Osc 2 Level", "osc2_level", "%", 0.0f, 100.0f, 0.0f, false, false, true},
    {"Filter Type", "filter_type", "", 0.0f, 3.0f, 0.0f, true, false, true},
    {"Filter Cutoff", "filter_cutoff", "Hz", 20.0f, 20000.0f, 20000.0f, false,
     true, true},
    {"Filter Resonance", "filter_resonance", "%", 0.0f, 100.0f, 0.0f, false,
     false, true},
    {"Filter Env Amount", "filter_env", "%", -100.0f, 100.0f, 0.0f, false,
     false, true},
    {"Filter Key Follow", "filter_key", "%", 0.0f, 100.0f, 100.0f, false, false,
     true},
    {"Amp Attack", "amp_attack", "ms", 0.5f, 5000.0f, 0.5f, false, true, true},
    {"Amp Decay", "amp_decay", "ms", 1.0f, 5000.0f, 240.0f, false, true, true},
    {"Amp Sustain", "amp_sustain", "%", 0.0f, 100.0f, 100.0f, false, false,
     true},
    {"Amp Release", "amp_release", "ms", 1.0f, 5000.0f, 60.0f, false, true,
     true},
    {"Filter Attack", "filter_attack", "ms", 0.5f, 5000.0f, 0.5f, false, true,
     true},
    {"Filter Decay", "filter_decay", "ms", 1.0f, 5000.0f, 180.0f, false, true,
     true},
    {"Filter Sustain", "filter_sustain", "%", 0.0f, 100.0f, 0.0f, false, false,
     true},
    {"Filter Release", "filter_release", "ms", 1.0f, 5000.0f, 90.0f, false,
     true, true},
    {"Drive Type", "drive_type", "", 0.0f, 7.0f, 0.0f, true, false, true},
    {"Drive Amount", "drive_amount", "%", 0.0f, 100.0f, 0.0f, false, false,
     true},
    {"Drive Mix", "drive_mix", "%", 0.0f, 100.0f, 100.0f, false, false, true},
    {"Delay Time", "delay_time", "", 0.0f, 8.0f, 5.0f, true, false, true},
    {"Delay Feedback", "delay_feedback", "%", 0.0f, 90.0f, 0.0f, false, false,
     true},
    {"Delay Low Cut", "delay_low_cut", "Hz", 20.0f, 2000.0f, 250.0f, false,
     true, true},
    {"Delay Mix", "delay_mix", "%", 0.0f, 100.0f, 0.0f, false, false, true},
    {"Volume", "volume", "dB", -60.0f, 6.0f, -6.0f, false, false, true},
    BASSLINER_LFO_SPECS(1),
    BASSLINER_LFO_SPECS(2),
    BASSLINER_LFO_SPECS(3),
    {"Sub Wave", "sub_wave", "", 0.0f, 2.0f, 0.0f, true, false, true},
    {"Sub Octave", "sub_octave", "", 0.0f, 2.0f, 1.0f, true, false, true},
    {"Sub Level", "sub_level", "%", 0.0f, 100.0f, 0.0f, false, false, true},
    {"Pitch Env Amount", "pitch_env_amount", "st", -24.0f, 24.0f, 0.0f, false,
     false, true},
    {"Pitch Env Decay", "pitch_env_decay", "ms", 1.0f, 1000.0f, 40.0f, false,
     true, true},
    {"Drive Tone", "drive_tone", "Hz", 200.0f, 20000.0f, 20000.0f, false, true,
     true},
    {"Width", "width", "%", 0.0f, 100.0f, 0.0f, false, false, true},
    {"Slide Time", "slide_time", "ms", 5.0f, 1000.0f, 150.0f, false, true,
     true},
    {"Accent", "accent", "%", 0.0f, 100.0f, 50.0f, false, false, true},
}};

#undef BASSLINER_LFO_SPECS

using ParameterValues = std::array<float, kParameterCount>;

// The length of one step of the sequencer.
struct SeqRate {
    const char* name;
    double stepsPerQuarter;
};

inline constexpr std::array<SeqRate, 6> kSeqRates{{
    {"1/4", 1.0},
    {"1/8", 2.0},
    {"1/8T", 3.0},
    {"1/16", 4.0},
    {"1/16T", 6.0},
    {"1/32", 8.0},
}};

inline constexpr std::array<const char*, 2> kSwitchNames{{"Off", "On"}};
inline constexpr std::array<const char*, 2> kSeqRestartNames{{"Bar", "Note"}};
inline constexpr std::array<const char*, 4> kOsc1WaveNames{{
    "Saw",
    "Square",
    "Triangle",
    "Table",
}};
inline constexpr std::array<const char*, 3> kOsc2WaveNames{{
    "Saw",
    "Square",
    "Triangle",
}};
inline constexpr std::array<const char*, 3> kSubWaveNames{{
    "Sine",
    "Triangle",
    "Square",
}};
enum SubWave : int { kSubSine = 0, kSubTriangle, kSubSquare };
// The value is the number of octaves below the note.
inline constexpr std::array<const char*, 3> kSubOctaveNames{{"0", "-1", "-2"}};
inline constexpr std::array<const char*, 4> kFilterTypeNames{{
    "Low-pass 24 dB",
    "Low-pass 12 dB",
    "Band-pass 12 dB",
    "High-pass 12 dB",
}};

constexpr float clampParameter(const std::uint32_t index,
                               const float value) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    // A value that is not a number becomes the default value.
    if (!(value == value))
        return spec.defaultValue;
    float limited = value < spec.minimum   ? spec.minimum
                    : value > spec.maximum ? spec.maximum
                                           : value;
    if (spec.integer) {
        const float shifted = limited - spec.minimum + 0.5f;
        limited = spec.minimum + static_cast<float>(static_cast<int>(shifted));
    }
    return limited;
}

// The position of a control from 0 to 1 for a value.
inline float normaliseParameter(const std::uint32_t index,
                                const float value) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    const float limited = std::clamp(value, spec.minimum, spec.maximum);
    if (spec.logarithmic)
        return std::log(limited / spec.minimum) /
               std::log(spec.maximum / spec.minimum);
    return (limited - spec.minimum) / (spec.maximum - spec.minimum);
}

// The value for a position of a control from 0 to 1.
inline float denormaliseParameter(const std::uint32_t index,
                                  const float position) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    const float limited = std::clamp(position, 0.0f, 1.0f);
    const float value =
        spec.logarithmic
            ? spec.minimum * std::pow(spec.maximum / spec.minimum, limited)
            : spec.minimum + (spec.maximum - spec.minimum) * limited;
    return clampParameter(index, value);
}

inline ParameterValues defaultValues() noexcept {
    ParameterValues values{};
    for (std::uint32_t i = 0; i < kParameterCount; ++i)
        values[i] = kParameterSpecs[i].defaultValue;
    return values;
}

} // namespace bassliner::plugin
