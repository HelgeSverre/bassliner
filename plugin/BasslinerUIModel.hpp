#pragma once

// The geometry and the text of the editor. Nothing here draws or needs a
// window, so a test can check what a click or a drop lands on.
//
// All positions are in logical units: the editor is 1240 by 934 units at a
// size of 100 %.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "BasslinerDSP.hpp"
#include "Parameters.hpp"
#include "Pattern.hpp"
#include "Presets.hpp"
#include "delay.h"
#include "drive.h"
#include "lfo.h"
#include "oscillator.h"
#include "ui/UIInteraction.hpp"
#include "wavetable.h"

namespace bassliner::ui {

using namespace bassliner::plugin;
using shared::Rect;

inline constexpr float kWidth = 1240.0f;
inline constexpr float kHeight = 934.0f;
inline constexpr float kPadding = 28.0f;

inline constexpr std::array<int, 3> kScaleSteps{{100, 150, 200}};

inline constexpr int validScale(const int percent) noexcept {
    return percent >= 200 ? 200 : percent >= 150 ? 150 : 100;
}

// ---------------------------------------------------------------- header

inline constexpr float kHeaderY = 28.0f;

inline constexpr Rect programRect() noexcept {
    return {470.0f, kHeaderY, 300.0f, 32.0f};
}
inline constexpr Rect programPreviousRect() noexcept {
    return {432.0f, kHeaderY, 32.0f, 32.0f};
}
inline constexpr Rect programNextRect() noexcept {
    return {776.0f, kHeaderY, 32.0f, 32.0f};
}
inline constexpr Rect scaleRect() noexcept {
    return {1148.0f, kHeaderY, 64.0f, 32.0f};
}

// ------------------------------------------------------------- sequencer

inline constexpr Rect sequencerRect() noexcept {
    return {28.0f, 76.0f, 872.0f, 388.0f};
}

// The row of settings above the steps.
inline constexpr float kSeqRowY = 88.0f;
inline constexpr float kSeqRowHeight = 28.0f;

struct SeqField {
    std::uint32_t parameter;
    const char* caption; // left of the box. Empty: the name is in the box.
    float captionX;
    float x;
    float width;
};

inline constexpr std::size_t kSeqFieldCount = 6;
inline constexpr std::array<SeqField, kSeqFieldCount> kSeqFields{{
    {kParameterSeq, "", 0.0f, 44.0f, 104.0f},
    {kParameterSeqRate, "RATE", 164.0f, 202.0f, 76.0f},
    {kParameterSeqSteps, "STEPS", 292.0f, 340.0f, 46.0f},
    {kParameterSeqSwing, "SWING", 400.0f, 450.0f, 56.0f},
    {kParameterSeqLatch, "LATCH", 520.0f, 568.0f, 48.0f},
    {kParameterSeqRestart, "RESTART", 630.0f, 696.0f, 60.0f},
}};

inline constexpr Rect seqFieldRect(const std::size_t field) noexcept {
    return {kSeqFields[field].x, kSeqRowY, kSeqFields[field].width,
            kSeqRowHeight};
}

inline constexpr Rect shiftLeftRect() noexcept {
    return {774.0f, kSeqRowY, 28.0f, kSeqRowHeight};
}
inline constexpr Rect shiftRightRect() noexcept {
    return {806.0f, kSeqRowY, 28.0f, kSeqRowHeight};
}
inline constexpr Rect clearRect() noexcept {
    return {840.0f, kSeqRowY, 48.0f, kSeqRowHeight};
}

// The steps: 16 columns in 4 groups of one beat.
inline constexpr float kStepX = 134.0f;
inline constexpr float kStepWidth = 43.0f;
inline constexpr float kStepNumberY = 124.0f;
inline constexpr float kStepNumberHeight = 16.0f;
inline constexpr float kPitchY = 144.0f;
inline constexpr float kPitchRow = 7.0f;
inline constexpr int kPitchRows = 2 * kOffsetRange + 1;
inline constexpr float kPitchHeight = kPitchRow * kPitchRows;
inline constexpr float kCellHeight = 22.0f;
inline constexpr float kOffsetY = 325.0f;
inline constexpr float kOctaveY = 351.0f;
inline constexpr float kGateY = 377.0f;
inline constexpr float kSlideY = 403.0f;
inline constexpr float kAccentY = 429.0f;

inline constexpr float stepX(const int step) noexcept {
    return kStepX + static_cast<float>(step) * 46.0f +
           static_cast<float>(step / 4) * 7.0f;
}

inline constexpr Rect stepNumberRect(const int step) noexcept {
    return {stepX(step), kStepNumberY, kStepWidth, kStepNumberHeight};
}
inline constexpr Rect stepPitchRect(const int step) noexcept {
    return {stepX(step), kPitchY, kStepWidth, kPitchHeight};
}
inline constexpr Rect stepOffsetRect(const int step) noexcept {
    return {stepX(step), kOffsetY, kStepWidth, kCellHeight};
}
inline constexpr Rect stepOctaveRect(const int step) noexcept {
    return {stepX(step), kOctaveY, kStepWidth, kCellHeight};
}
inline constexpr Rect stepGateRect(const int step) noexcept {
    return {stepX(step), kGateY, kStepWidth, kCellHeight};
}
inline constexpr Rect stepSlideRect(const int step) noexcept {
    return {stepX(step), kSlideY, kStepWidth, kCellHeight};
}
inline constexpr Rect stepAccentRect(const int step) noexcept {
    return {stepX(step), kAccentY, kStepWidth, kCellHeight};
}
// Slide Time and Accent: left of their rows.
inline constexpr Rect slideTimeRect() noexcept {
    return {82.0f, kSlideY, 46.0f, kCellHeight};
}
inline constexpr Rect accentAmountRect() noexcept {
    return {92.0f, kAccentY, 36.0f, kCellHeight};
}
// The whole column of a step.
inline constexpr Rect stepColumnRect(const int step) noexcept {
    return {stepX(step) - 2.0f, kStepNumberY - 2.0f, kStepWidth + 4.0f,
            kAccentY + kCellHeight - kStepNumberY + 4.0f};
}

// The top of the row of an offset in the pitch cell.
inline constexpr float pitchRowY(const int offset) noexcept {
    return kPitchY + static_cast<float>(kOffsetRange - offset) * kPitchRow;
}

// The offset of the row at a position in the pitch cell.
inline int pitchOffsetAt(const double y) noexcept {
    const int row = static_cast<int>(std::floor((y - kPitchY) / kPitchRow));
    return kOffsetRange - std::clamp(row, 0, kPitchRows - 1);
}

// The step whose column is at a horizontal position. -1: between two steps.
inline int stepAt(const double x) noexcept {
    for (int step = 0; step < kStepCount; ++step) {
        if (x >= stepX(step) && x <= stepX(step) + kStepWidth)
            return step;
    }
    return -1;
}

// ------------------------------------------------------------------ LFOs

inline constexpr Rect lfoRect() noexcept {
    return {912.0f, 76.0f, 300.0f, 388.0f};
}
inline constexpr Rect lfoTabRect(const int lfo) noexcept {
    return {924.0f + static_cast<float>(lfo) * 94.0f, 88.0f, 88.0f, 28.0f};
}
inline constexpr Rect lfoPlotRect() noexcept {
    return {924.0f, 126.0f, 276.0f, 84.0f};
}
inline constexpr float kLfoFieldCaptionY = 224.0f;
inline constexpr Rect lfoShapeRect() noexcept {
    return {924.0f, 234.0f, 134.0f, 28.0f};
}
inline constexpr Rect lfoRestartRect() noexcept {
    return {1066.0f, 234.0f, 134.0f, 28.0f};
}
// The two connections of the LFO: what it moves, and how far.
inline constexpr Rect lfoDestinationRect(const int slot) noexcept {
    return {924.0f, 384.0f + static_cast<float>(slot) * 34.0f, 176.0f, 28.0f};
}
inline constexpr Rect lfoAmountRect(const int slot) noexcept {
    return {1106.0f, 384.0f + static_cast<float>(slot) * 34.0f, 94.0f, 28.0f};
}

// ----------------------------------------------------------------- knobs

inline constexpr float kKnobRadius = 20.0f;
// The pointer is on a knob inside this radius.
inline constexpr float kKnobHitRadius = 30.0f;
inline constexpr float kRowOneY = 482.0f;
inline constexpr float kRowTwoY = 686.0f;
inline constexpr float kKnobOneY = 616.0f;
inline constexpr float kKnobTwoY = 806.0f;
inline constexpr float kKnobLfoY = 322.0f;

enum KnobSlot : int {
    kKnobOsc1Tune = 0,
    kKnobOsc1Shape, // Width for Square, Position for Table
    kKnobOsc2Tune,
    kKnobOsc2Detune,
    kKnobOsc2Level,
    kKnobCutoff,
    kKnobResonance,
    kKnobFilterEnv,
    kKnobFilterKey,
    kKnobDriveAmount,
    kKnobDriveMix,
    kKnobAmpAttack,
    kKnobAmpDecay,
    kKnobAmpSustain,
    kKnobAmpRelease,
    kKnobFilterAttack,
    kKnobFilterDecay,
    kKnobFilterSustain,
    kKnobFilterRelease,
    kKnobDelayTime,
    kKnobDelayFeedback,
    kKnobDelayLowCut,
    kKnobDelayMix,
    kKnobVolume,
    kKnobSubLevel,
    kKnobDriveTone,
    kKnobPitchAmount,
    kKnobPitchDecay,
    kKnobWidth,
    kKnobLfoRate,
    kKnobLfoPhase,
    kKnobLfoFade,
    kKnobCount
};

struct Knob {
    float cx;
    float cy;
    const char* caption;
    std::uint32_t parameter; // for the LFO knobs: the field of the LFO
};

inline constexpr std::array<Knob, kKnobCount> kKnobs{{
    {196.0f, kKnobOneY, "TUNE", kParameterOsc1Tune},
    {282.0f, kKnobOneY, "WIDTH", kParameterOsc1Width},
    {377.0f, kKnobOneY, "TUNE", kParameterOsc2Tune},
    {442.0f, kKnobOneY, "DETUNE", kParameterOsc2Detune},
    {507.0f, kKnobOneY, "LEVEL", kParameterOsc2Level},
    {744.0f, kKnobOneY, "CUTOFF", kParameterFilterCutoff},
    {808.0f, kKnobOneY, "RESO", kParameterFilterResonance},
    {872.0f, kKnobOneY, "ENV", kParameterFilterEnv},
    {936.0f, kKnobOneY, "KEY", kParameterFilterKey},
    {1022.0f, kKnobOneY, "AMOUNT", kParameterDriveAmount},
    {1174.0f, kKnobOneY, "MIX", kParameterDriveMix},
    {136.0f, kKnobTwoY, "ATTACK", kParameterAmpAttack},
    {196.0f, kKnobTwoY, "DECAY", kParameterAmpDecay},
    {256.0f, kKnobTwoY, "SUSTAIN", kParameterAmpSustain},
    {316.0f, kKnobTwoY, "RELEASE", kParameterAmpRelease},
    {464.0f, kKnobTwoY, "ATTACK", kParameterFilterAttack},
    {524.0f, kKnobTwoY, "DECAY", kParameterFilterDecay},
    {584.0f, kKnobTwoY, "SUSTAIN", kParameterFilterSustain},
    {644.0f, kKnobTwoY, "RELEASE", kParameterFilterRelease},
    {855.0f, kKnobTwoY, "TIME", kParameterDelayTime},
    {916.0f, kKnobTwoY, "FEEDBACK", kParameterDelayFeedback},
    {977.0f, kKnobTwoY, "LOW CUT", kParameterDelayLowCut},
    {1038.0f, kKnobTwoY, "MIX", kParameterDelayMix},
    {1180.0f, kKnobTwoY, "VOLUME", kParameterVolume},
    {626.0f, kKnobOneY, "LEVEL", kParameterSubLevel},
    {1098.0f, kKnobOneY, "TONE", kParameterDriveTone},
    {716.0f, kKnobTwoY, "AMOUNT", kParameterPitchEnvAmount},
    {776.0f, kKnobTwoY, "DECAY", kParameterPitchEnvDecay},
    {1116.0f, kKnobTwoY, "WIDTH", kParameterWidth},
    {970.0f, kKnobLfoY, "RATE", kLfoFieldRate},
    {1062.0f, kKnobLfoY, "PHASE", kLfoFieldPhase},
    {1154.0f, kKnobLfoY, "FADE", kLfoFieldFade},
}};

// The parameter of a knob. `lfo` is the LFO that the panel shows.
inline std::uint32_t knobParameter(const int slot, const ParameterValues& values,
                                   const int lfo) noexcept {
    const Knob& knob = kKnobs[static_cast<std::size_t>(slot)];
    if (slot >= kKnobLfoRate)
        return lfoParameter(lfo, knob.parameter);
    if (slot == kKnobOsc1Shape &&
        static_cast<int>(values[kParameterOsc1Wave]) == dsp::kWaveTable)
        return kParameterOsc1Position;
    return knob.parameter;
}

inline const char* knobCaption(const int slot,
                               const ParameterValues& values) noexcept {
    if (slot == kKnobOsc1Shape &&
        static_cast<int>(values[kParameterOsc1Wave]) == dsp::kWaveTable)
        return "POSITION";
    return kKnobs[static_cast<std::size_t>(slot)].caption;
}

inline constexpr float knobCaptionY(const int slot) noexcept {
    return kKnobs[static_cast<std::size_t>(slot)].cy - 38.0f;
}
inline constexpr float knobValueY(const int slot) noexcept {
    return kKnobs[static_cast<std::size_t>(slot)].cy + 38.0f;
}
inline constexpr Rect knobValueRect(const int slot) noexcept {
    return {kKnobs[static_cast<std::size_t>(slot)].cx - 27.0f,
            knobValueY(slot) - 11.0f, 54.0f, 22.0f};
}

// The knob at a position. -1: none.
inline int knobAt(const double x, const double y) noexcept {
    for (int slot = 0; slot < kKnobCount; ++slot) {
        const Knob& knob = kKnobs[static_cast<std::size_t>(slot)];
        const double dx = x - knob.cx;
        const double dy = y - knob.cy;
        if (dx * dx + dy * dy <= kKnobHitRadius * kKnobHitRadius)
            return slot;
    }
    return -1;
}

// ------------------------------------------------- selectors of the sound

// A row of choices for one parameter. One of them is in use.
struct Choices {
    std::uint32_t parameter;
    Rect rect;
    int count;
    std::array<const char*, 4> labels;
};

inline constexpr std::size_t kChoicesCount = 5;
inline constexpr std::array<Choices, kChoicesCount> kChoices{{
    {kParameterOsc1Wave,
     {28.0f, 512.0f, 184.0f, 28.0f},
     4,
     {{"Saw", "Square", "Tri", "Table"}}},
    {kParameterOsc2Wave,
     {344.0f, 512.0f, 196.0f, 28.0f},
     3,
     {{"Saw", "Square", "Tri", ""}}},
    {kParameterFilterType,
     {712.0f, 512.0f, 256.0f, 28.0f},
     4,
     {{"LP 24", "LP 12", "BP 12", "HP 12"}}},
    {kParameterSubWave,
     {556.0f, 512.0f, 140.0f, 28.0f},
     3,
     {{"Sine", "Tri", "Square", ""}}},
    // The octave of the sub oscillator: the value is the octaves down.
    {kParameterSubOctave,
     {556.0f, 546.0f, 140.0f, 22.0f},
     3,
     {{"0", "-1", "-2", ""}}},
}};

inline constexpr Rect choiceRect(const std::size_t row,
                                 const int choice) noexcept {
    const Choices& choices = kChoices[row];
    const float width = choices.rect.width / static_cast<float>(choices.count);
    return {choices.rect.x + width * static_cast<float>(choice), choices.rect.y,
            width, choices.rect.height};
}

inline constexpr Rect tableRect() noexcept {
    return {220.0f, 512.0f, 108.0f, 28.0f};
}
inline constexpr Rect oscPlotRect() noexcept {
    return {28.0f, 552.0f, 110.0f, 110.0f};
}
// The eight drive processes: two rows of four.
inline constexpr Rect driveRect(const int type) noexcept {
    return {984.0f + static_cast<float>(type % 4) * 58.0f,
            510.0f + static_cast<float>(type / 4) * 28.0f, 54.0f, 24.0f};
}
inline constexpr Rect envelopePlotRect(const bool filter) noexcept {
    return {filter ? 356.0f : 28.0f, 716.0f, 76.0f, 140.0f};
}
inline constexpr Rect delayPresetRect() noexcept {
    return {824.0f, 716.0f, 244.0f, 28.0f};
}

// The groups: a line and a title above the controls.
struct Group {
    const char* title;
    float x;
    float y;
    float width;
};

inline constexpr std::size_t kGroupCount = 10;
inline constexpr std::array<Group, kGroupCount> kGroups{{
    {"OSC 1", 28.0f, kRowOneY, 300.0f},
    {"OSC 2", 344.0f, kRowOneY, 196.0f},
    {"SUB", 556.0f, kRowOneY, 140.0f},
    {"FILTER", 712.0f, kRowOneY, 256.0f},
    {"DRIVE", 984.0f, kRowOneY, 228.0f},
    {"AMP ENVELOPE", 28.0f, kRowTwoY, 312.0f},
    {"FILTER ENVELOPE", 356.0f, kRowTwoY, 312.0f},
    {"PITCH ENVELOPE", 684.0f, kRowTwoY, 124.0f},
    {"PING-PONG DELAY", 824.0f, kRowTwoY, 244.0f},
    {"OUTPUT", 1084.0f, kRowTwoY, 128.0f},
}};

inline constexpr float kStatusLineY = 884.0f;
inline constexpr float kStatusY = 908.0f;

// ------------------------------------------------------- LFO connections

// The destination that a knob stands for. kDestinationNone: an LFO cannot
// move this knob.
inline int knobDestination(const int slot,
                           const ParameterValues& values) noexcept {
    const int wave = static_cast<int>(values[kParameterOsc1Wave]);
    switch (slot) {
    case kKnobOsc1Tune:
    case kKnobOsc2Tune:
        return dsp::kDestinationPitch;
    case kKnobOsc1Shape:
        return wave == dsp::kWaveTable    ? dsp::kDestinationPosition
               : wave == dsp::kWaveSquare ? dsp::kDestinationWidth
                                          : dsp::kDestinationNone;
    case kKnobOsc2Detune:
        return dsp::kDestinationDetune;
    case kKnobOsc2Level:
        return dsp::kDestinationLevel;
    case kKnobCutoff:
        return dsp::kDestinationCutoff;
    case kKnobResonance:
        return dsp::kDestinationResonance;
    case kKnobDriveAmount:
        return dsp::kDestinationDrive;
    case kKnobDelayMix:
        return dsp::kDestinationDelayMix;
    case kKnobVolume:
        return dsp::kDestinationVolume;
    default:
        return dsp::kDestinationNone;
    }
}

// The knob that shows a destination. -1: no knob shows it now. Pitch is on
// the Tune knob of Osc 1.
inline int destinationKnob(const int destination,
                           const ParameterValues& values) noexcept {
    if (destination <= dsp::kDestinationNone)
        return -1;
    for (int slot = 0; slot < kKnobLfoRate; ++slot) {
        if (knobDestination(slot, values) == destination)
            return slot;
    }
    return -1;
}

// How far an Amount of 100 % moves the knob of a destination, as a share
// of the travel of the knob.
inline float destinationSpan(const int destination) noexcept {
    if (destination <= 0 || destination >= dsp::kDestinationCount)
        return 0.0f;
    const auto range = static_cast<float>(
        kDestinationRange[static_cast<std::size_t>(destination)]);
    switch (destination) {
    case dsp::kDestinationPitch:
        return range / 48.0f;
    case dsp::kDestinationWidth:
        return range / 0.9f;
    case dsp::kDestinationDetune:
        return range / 100.0f;
    case dsp::kDestinationCutoff:
        // The knob has log2(20000 / 20) octaves.
        return range / 9.9658f;
    case dsp::kDestinationVolume:
        return range / 66.0f;
    default:
        return range;
    }
}

// The slot of an LFO that a new connection gets. -1: both slots are in use.
inline int freeSlot(const int lfo, const ParameterValues& values) noexcept {
    for (int slot = 0; slot < kLfoSlots; ++slot) {
        if (static_cast<int>(values[lfoDestination(lfo, slot)]) ==
            dsp::kDestinationNone)
            return slot;
    }
    return -1;
}

// What a drop of an LFO on a knob does.
struct Drop {
    bool possible = false;
    int slot = -1;        // the slot of the LFO that gets the connection
    int destination = 0;
};

// The Amount of a new connection in percent.
inline constexpr float kDropAmount = 50.0f;

inline Drop dropOnKnob(const int lfo, const int knob,
                       const ParameterValues& values) noexcept {
    Drop drop;
    if (knob < 0 || knob >= kKnobLfoRate)
        return drop;
    drop.destination = knobDestination(knob, values);
    if (drop.destination == dsp::kDestinationNone)
        return drop;
    // An LFO moves a control one time only.
    for (int slot = 0; slot < kLfoSlots; ++slot) {
        if (static_cast<int>(values[lfoDestination(lfo, slot)]) ==
            drop.destination)
            return drop;
    }
    drop.slot = freeSlot(lfo, values);
    drop.possible = drop.slot >= 0;
    return drop;
}

// A connection that a knob shows: a ring and a box with the LFO number.
struct Connection {
    int lfo = -1;
    int slot = -1;
    int knob = -1;
    int order = 0; // 0 for the first connection of the knob, then 1, 2
};

inline constexpr int kConnectionCount = kLfoCount * kLfoSlots;

inline Connection connection(const int id,
                             const ParameterValues& values) noexcept {
    Connection result;
    result.lfo = id / kLfoSlots;
    result.slot = id % kLfoSlots;
    result.knob = destinationKnob(
        static_cast<int>(values[lfoDestination(result.lfo, result.slot)]),
        values
    );
    if (result.knob < 0)
        return result;
    for (int other = 0; other < id; ++other) {
        const int knob = destinationKnob(
            static_cast<int>(
                values[lfoDestination(other / kLfoSlots, other % kLfoSlots)]),
            values
        );
        if (knob == result.knob)
            ++result.order;
    }
    return result;
}

inline constexpr float ringRadius(const int order) noexcept {
    return 35.0f + 6.0f * static_cast<float>(order);
}

inline Rect badgeRect(const Connection& c) noexcept {
    const Knob& knob = kKnobs[static_cast<std::size_t>(c.knob)];
    return {knob.cx + 31.0f + 15.0f * static_cast<float>(c.order),
            knob.cy + 18.0f, 13.0f, 13.0f};
}

// --------------------------------------------------------------- the lists

enum Menu : int {
    kMenuNone = -1,
    kMenuProgram,
    kMenuScale,
    kMenuSeqRate,
    kMenuTable,
    kMenuLfoShape,
    kMenuLfoRestart,
    kMenuDestination1,
    kMenuDestination2,
    kMenuDelay,
    kMenuCount
};

inline constexpr float kMenuItemHeight = 24.0f;

// The control that opens a list.
inline constexpr Rect menuAnchor(const int menu) noexcept {
    switch (menu) {
    case kMenuProgram:
        return programRect();
    case kMenuScale:
        return scaleRect();
    case kMenuSeqRate:
        return seqFieldRect(1);
    case kMenuTable:
        return tableRect();
    case kMenuLfoShape:
        return lfoShapeRect();
    case kMenuLfoRestart:
        return lfoRestartRect();
    case kMenuDestination1:
        return lfoDestinationRect(0);
    case kMenuDestination2:
        return lfoDestinationRect(1);
    default:
        return delayPresetRect();
    }
}

// The parameter that a list sets. -1: the list is not for one parameter.
inline int menuParameter(const int menu, const int lfo) noexcept {
    switch (menu) {
    case kMenuSeqRate:
        return kParameterSeqRate;
    case kMenuTable:
        return kParameterOsc1Table;
    case kMenuLfoShape:
        return static_cast<int>(lfoParameter(lfo, kLfoFieldShape));
    case kMenuLfoRestart:
        return static_cast<int>(lfoParameter(lfo, kLfoFieldRestart));
    case kMenuDestination1:
        return static_cast<int>(lfoDestination(lfo, 0));
    case kMenuDestination2:
        return static_cast<int>(lfoDestination(lfo, 1));
    default:
        return -1;
    }
}

inline int menuCount(const int menu) noexcept {
    switch (menu) {
    case kMenuProgram:
        return static_cast<int>(kPrograms.size());
    case kMenuScale:
        return static_cast<int>(kScaleSteps.size());
    case kMenuSeqRate:
        return static_cast<int>(kSeqRates.size());
    case kMenuTable:
        return dsp::kTableCount;
    case kMenuLfoShape:
        return dsp::kLfoShapeCount;
    case kMenuLfoRestart:
        return static_cast<int>(dsp::kLfoRestartNames.size());
    case kMenuDestination1:
    case kMenuDestination2:
        return dsp::kDestinationCount;
    case kMenuDelay:
        return static_cast<int>(kDelayPresets.size());
    default:
        return 0;
    }
}

// The list opens below its control, or above it when it does not fit. A
// list that fits on neither side goes as low as it can, over its control.
inline Rect menuRect(const int menu) noexcept {
    const Rect anchor = menuAnchor(menu);
    const float width = std::max(anchor.width, 96.0f);
    const float height =
        static_cast<float>(menuCount(menu)) * kMenuItemHeight + 8.0f;
    const float x = std::min(anchor.x, kWidth - 8.0f - width);
    const float below = anchor.bottom() + 4.0f;
    const float above = anchor.y - 4.0f - height;
    const float y = below + height <= kHeight - 8.0f
                        ? below
                        : above >= 8.0f ? above : kHeight - 8.0f - height;
    return {x, y, width, height};
}

inline Rect menuItemRect(const int menu, const int item) noexcept {
    const Rect r = menuRect(menu);
    return {r.x + 4.0f,
            r.y + 4.0f + static_cast<float>(item) * kMenuItemHeight,
            r.width - 8.0f, kMenuItemHeight};
}

inline int menuItemAt(const int menu, const double x, const double y) noexcept {
    for (int item = 0; item < menuCount(menu); ++item) {
        if (menuItemRect(menu, item).contains(x, y))
            return item;
    }
    return -1;
}

// ------------------------------------------------------------- hit test

enum class Target {
    None,
    Knob,       // index: the knob
    Value,      // index: the knob
    Ring,       // index: the connection
    Badge,      // index: the connection
    Choice,     // index: the parameter, value: the choice
    Menu,       // index: the list
    Toggle,     // index: the parameter
    DragField,  // index: the parameter
    StepNumber, // index: the step
    StepPitch,  // index: the step, value: the offset
    StepOffset, // index: the step
    StepOctave, // index: the step
    StepGate,   // index: the step
    StepSlide,  // index: the step
    StepAccent, // index: the step
    ShiftLeft,
    ShiftRight,
    Clear,
    LfoTab, // index: the LFO
    Program,
    ProgramPrevious,
    ProgramNext
};

struct Hit {
    Target target = Target::None;
    int index = -1;
    int value = 0;

    bool operator==(const Hit& other) const noexcept {
        return target == other.target && index == other.index &&
               value == other.value;
    }
    bool operator!=(const Hit& other) const noexcept {
        return !(*this == other);
    }
};

// What is at a position. `lfo` is the LFO that the panel shows.
inline Hit hitTest(const double x, const double y,
                   const ParameterValues& values, const int lfo) noexcept {
    if (programRect().contains(x, y))
        return {Target::Program, -1, 0};
    if (programPreviousRect().contains(x, y))
        return {Target::ProgramPrevious, -1, 0};
    if (programNextRect().contains(x, y))
        return {Target::ProgramNext, -1, 0};
    if (scaleRect().contains(x, y))
        return {Target::Menu, kMenuScale, 0};

    // The sequencer.
    if (sequencerRect().contains(x, y)) {
        for (std::size_t field = 0; field < kSeqFieldCount; ++field) {
            if (!seqFieldRect(field).contains(x, y))
                continue;
            const auto parameter = static_cast<int>(kSeqFields[field].parameter);
            switch (kSeqFields[field].parameter) {
            case kParameterSeqRate:
                return {Target::Menu, kMenuSeqRate, 0};
            case kParameterSeqSteps:
            case kParameterSeqSwing:
                return {Target::DragField, parameter, 0};
            default:
                return {Target::Toggle, parameter, 0};
            }
        }
        if (shiftLeftRect().contains(x, y))
            return {Target::ShiftLeft, -1, 0};
        if (shiftRightRect().contains(x, y))
            return {Target::ShiftRight, -1, 0};
        if (clearRect().contains(x, y))
            return {Target::Clear, -1, 0};
        if (slideTimeRect().contains(x, y))
            return {Target::DragField, kParameterSlideTime, 0};
        if (accentAmountRect().contains(x, y))
            return {Target::DragField, kParameterAccent, 0};
        const int step = stepAt(x);
        if (step < 0)
            return {};
        if (stepNumberRect(step).contains(x, y))
            return {Target::StepNumber, step, 0};
        if (stepPitchRect(step).contains(x, y))
            return {Target::StepPitch, step, pitchOffsetAt(y)};
        if (stepOffsetRect(step).contains(x, y))
            return {Target::StepOffset, step, 0};
        if (stepOctaveRect(step).contains(x, y))
            return {Target::StepOctave, step, 0};
        if (stepGateRect(step).contains(x, y))
            return {Target::StepGate, step, 0};
        if (stepSlideRect(step).contains(x, y))
            return {Target::StepSlide, step, 0};
        if (stepAccentRect(step).contains(x, y))
            return {Target::StepAccent, step, 0};
        return {};
    }

    // The LFO panel.
    if (lfoRect().contains(x, y)) {
        for (int tab = 0; tab < kLfoCount; ++tab) {
            if (lfoTabRect(tab).contains(x, y))
                return {Target::LfoTab, tab, 0};
        }
        if (lfoShapeRect().contains(x, y))
            return {Target::Menu, kMenuLfoShape, 0};
        if (lfoRestartRect().contains(x, y))
            return {Target::Menu, kMenuLfoRestart, 0};
        for (int slot = 0; slot < kLfoSlots; ++slot) {
            if (lfoDestinationRect(slot).contains(x, y))
                return {Target::Menu,
                        slot == 0 ? kMenuDestination1 : kMenuDestination2, 0};
            if (lfoAmountRect(slot).contains(x, y))
                return {Target::DragField,
                        static_cast<int>(lfoAmount(lfo, slot)), 0};
        }
    }

    // The boxes and the rings of the connections are above the knobs.
    for (int id = 0; id < kConnectionCount; ++id) {
        const Connection c = connection(id, values);
        if (c.knob >= 0 && badgeRect(c).contains(x, y))
            return {Target::Badge, id, 0};
    }
    for (int id = 0; id < kConnectionCount; ++id) {
        const Connection c = connection(id, values);
        if (c.knob < 0)
            continue;
        const Knob& knob = kKnobs[static_cast<std::size_t>(c.knob)];
        const double dx = x - knob.cx;
        const double dy = y - knob.cy;
        const double distance = std::sqrt(dx * dx + dy * dy);
        // The ring has a gap at the bottom, as the knob has.
        if (std::abs(distance - ringRadius(c.order)) <= 3.0 &&
            dy < std::abs(dx) + 1.0)
            return {Target::Ring, id, 0};
    }

    for (int slot = 0; slot < kKnobCount; ++slot) {
        if (knobValueRect(slot).contains(x, y))
            return {Target::Value, slot, 0};
    }
    const int knob = knobAt(x, y);
    if (knob >= 0)
        return {Target::Knob, knob, 0};

    for (std::size_t row = 0; row < kChoicesCount; ++row) {
        if (!kChoices[row].rect.contains(x, y))
            continue;
        for (int choice = 0; choice < kChoices[row].count; ++choice) {
            if (choiceRect(row, choice).contains(x, y))
                return {Target::Choice,
                        static_cast<int>(kChoices[row].parameter), choice};
        }
    }
    for (int type = 0; type < dsp::kDriveTypeCount; ++type) {
        if (driveRect(type).contains(x, y))
            return {Target::Choice, kParameterDriveType, type};
    }
    if (tableRect().contains(x, y))
        return {Target::Menu, kMenuTable, 0};
    if (delayPresetRect().contains(x, y))
        return {Target::Menu, kMenuDelay, 0};
    return {};
}

// ---------------------------------------------------------------- values

// A control that has no effect with the current values is dimmed.
inline bool isParameterEnabled(const std::uint32_t index,
                               const ParameterValues& values) noexcept {
    const int wave = static_cast<int>(values[kParameterOsc1Wave]);
    switch (index) {
    case kParameterSeqRate:
    case kParameterSeqSteps:
    case kParameterSeqSwing:
    case kParameterSeqLatch:
    case kParameterSeqRestart:
        return values[kParameterSeq] >= 0.5f;
    case kParameterOsc1Width:
        return wave == dsp::kWaveSquare;
    case kParameterOsc1Table:
    case kParameterOsc1Position:
        return wave == dsp::kWaveTable;
    case kParameterOsc2Tune:
    case kParameterOsc2Detune:
        return values[kParameterOsc2Level] > 0.0f;
    case kParameterDriveAmount:
    case kParameterDriveMix:
        return static_cast<int>(values[kParameterDriveType]) != dsp::kDriveOff;
    case kParameterDelayTime:
    case kParameterDelayFeedback:
    case kParameterDelayLowCut:
        return values[kParameterDelayMix] > 0.0f;
    case kParameterSubWave:
    case kParameterSubOctave:
        return values[kParameterSubLevel] > 0.0f;
    case kParameterPitchEnvDecay:
        return values[kParameterPitchEnvAmount] != 0.0f;
    default:
        return true;
    }
}

inline void formatTime(const float milliseconds, char* const result,
                       const std::size_t size) noexcept {
    const auto value = static_cast<double>(milliseconds);
    if (value < 0.05)
        std::snprintf(result, size, "0 ms");
    else if (value >= 999.5)
        std::snprintf(result, size, "%.2f s", value / 1000.0);
    else if (value < 9.95)
        std::snprintf(result, size, "%.1f ms", value);
    else
        std::snprintf(result, size, "%.0f ms", value);
}

// A number with a sign. Zero has no sign.
inline void formatSigned(const float value, const char* const unit,
                         char* const result, const std::size_t size) noexcept {
    if (value > -0.5f && value < 0.5f)
        std::snprintf(result, size, "0%s", unit);
    else
        std::snprintf(result, size, "%+.0f%s", static_cast<double>(value), unit);
}

// The text of a parameter value, as the editor shows it.
inline void formatValue(const std::uint32_t index, const float parameter,
                        char* const result, const std::size_t size) noexcept {
    if (index >= kParameterCount) {
        if (size > 0)
            result[0] = '\0';
        return;
    }
    const float value = clampParameter(index, parameter);
    const auto number = static_cast<double>(value);
    const auto choice = static_cast<std::size_t>(value);
    const auto name = [&](const char* const text) {
        std::snprintf(result, size, "%s", text);
    };
    switch (index) {
    case kParameterSeq:
    case kParameterSeqLatch:
        return name(kSwitchNames[choice]);
    case kParameterSeqRate:
        return name(kSeqRates[choice].name);
    case kParameterSeqSteps:
        std::snprintf(result, size, "%d", static_cast<int>(value));
        return;
    case kParameterSeqRestart:
        return name(kSeqRestartNames[choice]);
    case kParameterOsc1Wave:
        return name(kOsc1WaveNames[choice]);
    case kParameterOsc2Wave:
        return name(kOsc2WaveNames[choice]);
    case kParameterOsc1Table:
        return name(dsp::kTableNames[choice]);
    case kParameterSubWave:
        return name(kSubWaveNames[choice]);
    case kParameterSubOctave:
        return name(kSubOctaveNames[choice]);
    case kParameterOsc1Tune:
    case kParameterOsc2Tune:
    case kParameterPitchEnvAmount:
        return formatSigned(value, " st", result, size);
    case kParameterOsc2Detune:
        return formatSigned(value, " ct", result, size);
    case kParameterFilterType:
        return name(kFilterTypeNames[choice]);
    case kParameterFilterCutoff:
    case kParameterDelayLowCut:
    case kParameterDriveTone:
        if (number >= 999.5)
            std::snprintf(result, size, "%.2f kHz", number / 1000.0);
        else
            std::snprintf(result, size, "%.0f Hz", number);
        return;
    case kParameterFilterEnv:
        return formatSigned(value, "%", result, size);
    case kParameterAmpAttack:
    case kParameterAmpDecay:
    case kParameterAmpRelease:
    case kParameterFilterAttack:
    case kParameterFilterDecay:
    case kParameterFilterRelease:
    case kParameterPitchEnvDecay:
    case kParameterSlideTime:
        return formatTime(value, result, size);
    case kParameterDriveType:
        return name(dsp::kDriveNames[choice]);
    case kParameterDelayTime:
        return name(dsp::kDelayTimes[choice].name);
    case kParameterVolume:
        if (value <= -60.0f)
            std::snprintf(result, size, "-inf dB");
        else if (value > -0.05f && value < 0.05f)
            std::snprintf(result, size, "0.0 dB");
        else
            std::snprintf(result, size, "%+.1f dB", number);
        return;
    default:
        break;
    }
    if (index >= kParameterLfo1Shape && index <= kParameterLfo3Amount2) {
        switch ((index - kParameterLfo1Shape) % kLfoFieldCount) {
        case kLfoFieldShape:
            return name(dsp::kLfoShapeNames[choice]);
        case kLfoFieldRate:
            return name(dsp::kLfoRates[choice].name);
        case kLfoFieldPhase:
            std::snprintf(result, size, "%.0f\xC2\xB0", number);
            return;
        case kLfoFieldFade:
            return formatTime(value, result, size);
        case kLfoFieldRestart:
            return name(dsp::kLfoRestartNames[choice]);
        case kLfoFieldDest1:
        case kLfoFieldDest2:
            return name(dsp::kDestinationNames[choice]);
        default:
            return formatSigned(value, "%", result, size);
        }
    }
    // All other parameters are a share in percent.
    std::snprintf(result, size, "%.0f%%", number);
}

// Read a typed value: a number with a point or a comma, then an optional
// unit. "k" multiplies by 1000, so "1.2k" is 1200 Hz. For a time, "s"
// without "m" is seconds. Returns false when the text has no number. The
// result is inside the range of the parameter.
inline bool parseValue(const std::uint32_t index, const char* const text,
                       float& result) noexcept {
    if (index >= kParameterCount || text == nullptr)
        return false;
    char buffer[32]{};
    std::size_t length = 0;
    for (const char* c = text; *c != '\0' && length + 1 < sizeof(buffer); ++c)
        buffer[length++] = *c == ',' ? '.' : *c;
    char* end = nullptr;
    const double number = std::strtod(buffer, &end);
    if (end == buffer || !std::isfinite(number))
        return false;
    while (*end == ' ')
        ++end;
    double scale = 1.0;
    if (*end == 'k' || *end == 'K')
        scale = 1000.0;
    else if ((*end == 's' || *end == 'S') &&
             kParameterSpecs[index].unit[0] == 'm')
        scale = 1000.0;
    result = clampParameter(index, static_cast<float>(number * scale));
    return true;
}

// The characters that the value entry accepts.
inline constexpr bool entryCharacter(const unsigned character) noexcept {
    return (character >= '0' && character <= '9') || character == '.' ||
           character == ',' || character == '-' || character == '+' ||
           character == 'k' || character == 'K' || character == 's' ||
           character == 'm';
}

// The value after a click on a switch: the next one, and the first after
// the last.
inline float nextChoice(const std::uint32_t index, const float value) noexcept {
    if (index >= kParameterCount)
        return 0.0f;
    const ParameterSpec& spec = kParameterSpecs[index];
    const float next = clampParameter(index, value) + 1.0f;
    return next > spec.maximum ? spec.minimum : next;
}

// The name of a MIDI note: 33 is "A1", 60 is "C4".
inline void formatNote(const int note, char* const result,
                       const std::size_t size) noexcept {
    static constexpr const char* kNames[12] = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (note < 0 || note > 127)
        std::snprintf(result, size, "--");
    else
        std::snprintf(result, size, "%s%d", kNames[note % 12], note / 12 - 1);
}

inline void formatTempo(const double tempo, char* const result,
                        const std::size_t size) noexcept {
    std::snprintf(result, size, "%.1f BPM", tempo);
}

// One point of an envelope picture: `time` from 0 to 1 over the width,
// `level` from 0 to 1.
struct EnvelopeShape {
    float attack;  // the end of the attack
    float decay;   // the end of the decay
    float hold;    // the end of the sustain part
    float release; // the end of the release
    float sustain; // the level of the sustain part
};

// Where the parts of an envelope are in its picture. A longer time gets a
// wider part. `first` is the Attack parameter of the envelope.
inline EnvelopeShape envelopeShape(const std::uint32_t first,
                                   const ParameterValues& values) noexcept {
    const float attack = 0.03f + 0.25f * normaliseParameter(first, values[first]);
    const float decay =
        0.04f + 0.25f * normaliseParameter(first + 1, values[first + 1]);
    const float release =
        0.04f + 0.25f * normaliseParameter(first + 3, values[first + 3]);
    EnvelopeShape shape{};
    shape.attack = attack;
    shape.decay = attack + decay;
    shape.release = 1.0f;
    shape.hold = 1.0f - release;
    shape.sustain = values[first + 2] / 100.0f;
    return shape;
}

} // namespace bassliner::ui
