// The layout of the editor: what a click and a drop land on, the lists, and
// the text of the values.

#include <cstring>
#include <string>

#include "BasslinerUIModel.hpp"
#include "check.h"

using namespace bassliner::ui;
namespace dsp = bassliner::dsp;

namespace {

std::string text(const std::uint32_t index, const float value) {
    char buffer[32]{};
    formatValue(index, value, buffer, sizeof(buffer));
    return buffer;
}

bool inside(const Rect& inner, const Rect& outer) {
    return inner.x >= outer.x && inner.y >= outer.y &&
           inner.right() <= outer.right() && inner.bottom() <= outer.bottom();
}

} // namespace

int main() {
    const ParameterValues init = defaultValues();
    const Rect window{0.0f, 0.0f, kWidth, kHeight};

    // Everything is inside the window, with the padding at the sides.
    CHECK(inside(sequencerRect(), window));
    CHECK(inside(lfoRect(), window));
    CHECK_NEAR(lfoRect().right(), kWidth - kPadding, 1.0e-3);
    for (const Group& group : kGroups) {
        CHECK(group.x >= kPadding);
        CHECK(group.x + group.width <= kWidth - kPadding + 0.01f);
    }
    for (int step = 0; step < kStepCount; ++step) {
        CHECK(inside(stepColumnRect(step), sequencerRect()));
        if (step > 0)
            CHECK(stepX(step) >= stepX(step - 1) + kStepWidth);
    }
    for (int menu = 0; menu < kMenuCount; ++menu) {
        CHECK(menuCount(menu) > 0);
        CHECK(inside(menuRect(menu), window));
        CHECK(menuItemAt(menu, menuItemRect(menu, 0).centreX(),
                         menuItemRect(menu, 0).centreY()) == 0);
        const int last = menuCount(menu) - 1;
        CHECK(menuItemAt(menu, menuItemRect(menu, last).centreX(),
                         menuItemRect(menu, last).centreY()) == last);
        CHECK(menuItemAt(menu, -5.0, -5.0) == -1);
    }
    // A knob does not touch the next one.
    for (int a = 0; a < kKnobCount; ++a) {
        for (int b = a + 1; b < kKnobCount; ++b) {
            const double dx = kKnobs[a].cx - kKnobs[b].cx;
            const double dy = kKnobs[a].cy - kKnobs[b].cy;
            CHECK(dx * dx + dy * dy >= 60.0 * 60.0);
        }
    }

    // Every knob is found at its centre, and its value below it.
    for (int slot = 0; slot < kKnobCount; ++slot) {
        const Knob& knob = kKnobs[static_cast<std::size_t>(slot)];
        const Hit hit = hitTest(knob.cx, knob.cy, init, 0);
        CHECK(hit.target == Target::Knob && hit.index == slot);
        const Hit value = hitTest(knob.cx, knobValueY(slot), init, 0);
        CHECK(value.target == Target::Value && value.index == slot);
    }
    CHECK(knobParameter(kKnobCutoff, init, 0) == kParameterFilterCutoff);
    CHECK(knobParameter(kKnobLfoRate, init, 0) == kParameterLfo1Rate);
    CHECK(knobParameter(kKnobLfoFade, init, 2) == lfoParameter(2, kLfoFieldFade));

    // The second knob of Osc 1 is Width or Position.
    ParameterValues table = init;
    table[kParameterOsc1Wave] = dsp::kWaveTable;
    ParameterValues square = init;
    square[kParameterOsc1Wave] = dsp::kWaveSquare;
    CHECK(knobParameter(kKnobOsc1Shape, init, 0) == kParameterOsc1Width);
    CHECK(knobParameter(kKnobOsc1Shape, table, 0) == kParameterOsc1Position);
    CHECK(std::strcmp(knobCaption(kKnobOsc1Shape, table), "POSITION") == 0);
    CHECK(std::strcmp(knobCaption(kKnobOsc1Shape, square), "WIDTH") == 0);
    CHECK(!isParameterEnabled(kParameterOsc1Width, init));
    CHECK(isParameterEnabled(kParameterOsc1Width, square));
    CHECK(isParameterEnabled(kParameterOsc1Position, table));
    CHECK(!isParameterEnabled(kParameterDriveAmount, init));
    CHECK(!isParameterEnabled(kParameterDelayTime, init));

    // The steps.
    for (int step = 0; step < kStepCount; ++step) {
        const float x = stepX(step) + kStepWidth * 0.5f;
        CHECK(stepAt(x) == step);
        Hit hit = hitTest(x, stepNumberRect(step).centreY(), init, 0);
        CHECK(hit.target == Target::StepNumber && hit.index == step);
        for (const int offset : {12, 5, 0, -7, -12}) {
            hit = hitTest(x, pitchRowY(offset) + 4.0f, init, 0);
            CHECK(hit.target == Target::StepPitch && hit.index == step);
            CHECK(hit.value == offset);
        }
        hit = hitTest(x, stepOffsetRect(step).centreY(), init, 0);
        CHECK(hit.target == Target::StepOffset && hit.index == step);
        hit = hitTest(x, stepOctaveRect(step).centreY(), init, 0);
        CHECK(hit.target == Target::StepOctave && hit.index == step);
        hit = hitTest(x, stepGateRect(step).centreY(), init, 0);
        CHECK(hit.target == Target::StepGate && hit.index == step);
    }
    CHECK(stepAt(stepX(3) + kStepWidth + 4.0f) == -1);
    CHECK(pitchOffsetAt(0.0) == 12);
    CHECK(pitchOffsetAt(2000.0) == -12);

    // The settings of the sequencer.
    const auto fieldHit = [&](const std::size_t field) {
        const Rect r = seqFieldRect(field);
        return hitTest(r.centreX(), r.centreY(), init, 0);
    };
    CHECK(fieldHit(0).target == Target::Toggle && fieldHit(0).index == kParameterSeq);
    CHECK(fieldHit(1).target == Target::Menu && fieldHit(1).index == kMenuSeqRate);
    CHECK(fieldHit(2).target == Target::DragField &&
          fieldHit(2).index == kParameterSeqSteps);
    CHECK(fieldHit(3).target == Target::DragField &&
          fieldHit(3).index == kParameterSeqSwing);
    CHECK(fieldHit(4).target == Target::Toggle &&
          fieldHit(4).index == kParameterSeqLatch);
    CHECK(fieldHit(5).target == Target::Toggle &&
          fieldHit(5).index == kParameterSeqRestart);
    CHECK(hitTest(shiftLeftRect().centreX(), shiftLeftRect().centreY(), init, 0)
              .target == Target::ShiftLeft);
    CHECK(hitTest(clearRect().centreX(), clearRect().centreY(), init, 0).target ==
          Target::Clear);
    for (std::size_t field = 1; field < kSeqFieldCount; ++field)
        CHECK(seqFieldRect(field).x >= seqFieldRect(field - 1).right() + 8.0f);

    // The LFO panel.
    for (int lfo = 0; lfo < kLfoCount; ++lfo) {
        const Rect r = lfoTabRect(lfo);
        const Hit hit = hitTest(r.centreX(), r.centreY(), init, 0);
        CHECK(hit.target == Target::LfoTab && hit.index == lfo);
    }
    for (int slot = 0; slot < kLfoSlots; ++slot) {
        const Rect destination = lfoDestinationRect(slot);
        Hit hit = hitTest(destination.centreX(), destination.centreY(), init, 1);
        CHECK(hit.target == Target::Menu);
        CHECK(hit.index == (slot == 0 ? kMenuDestination1 : kMenuDestination2));
        const Rect amount = lfoAmountRect(slot);
        hit = hitTest(amount.centreX(), amount.centreY(), init, 1);
        CHECK(hit.target == Target::DragField);
        CHECK(hit.index == static_cast<int>(lfoAmount(1, slot)));
    }
    CHECK(menuParameter(kMenuLfoShape, 2) == static_cast<int>(kParameterLfo3Shape));
    CHECK(menuParameter(kMenuDestination2, 0) == static_cast<int>(kParameterLfo1Dest2));
    CHECK(menuParameter(kMenuProgram, 0) == -1);

    // The rows of choices.
    Hit hit = hitTest(choiceRect(0, 3).centreX(), choiceRect(0, 3).centreY(), init, 0);
    CHECK(hit.target == Target::Choice && hit.index == kParameterOsc1Wave);
    CHECK(hit.value == dsp::kWaveTable);
    hit = hitTest(choiceRect(2, 1).centreX(), choiceRect(2, 1).centreY(), init, 0);
    CHECK(hit.index == kParameterFilterType && hit.value == 1);
    hit = hitTest(driveRect(5).centreX(), driveRect(5).centreY(), init, 0);
    CHECK(hit.target == Target::Choice && hit.index == kParameterDriveType);
    CHECK(hit.value == dsp::kDriveRectify);
    CHECK(hitTest(5.0, 5.0, init, 0).target == Target::None);

    // A drop of an LFO on a knob: the first free slot gets the destination.
    Drop drop = dropOnKnob(0, kKnobCutoff, init);
    CHECK(drop.possible && drop.slot == 0);
    CHECK(drop.destination == dsp::kDestinationCutoff);
    CHECK(dropOnKnob(0, kKnobOsc2Tune, init).destination == dsp::kDestinationPitch);
    CHECK(dropOnKnob(0, kKnobVolume, init).destination == dsp::kDestinationVolume);
    // A knob that an LFO cannot move, and no knob.
    CHECK(!dropOnKnob(0, kKnobFilterEnv, init).possible);
    CHECK(!dropOnKnob(0, kKnobAmpDecay, init).possible);
    CHECK(!dropOnKnob(0, kKnobLfoRate, init).possible);
    CHECK(!dropOnKnob(0, -1, init).possible);
    // The second knob of Osc 1 takes an LFO for Square and Table only.
    CHECK(!dropOnKnob(0, kKnobOsc1Shape, init).possible);
    CHECK(dropOnKnob(0, kKnobOsc1Shape, square).destination ==
          dsp::kDestinationWidth);
    CHECK(dropOnKnob(0, kKnobOsc1Shape, table).destination ==
          dsp::kDestinationPosition);

    ParameterValues connected = init;
    connected[lfoDestination(0, 0)] = dsp::kDestinationCutoff;
    connected[lfoAmount(0, 0)] = 50.0f;
    // The same LFO does not take the same knob again.
    CHECK(!dropOnKnob(0, kKnobCutoff, connected).possible);
    drop = dropOnKnob(0, kKnobResonance, connected);
    CHECK(drop.possible && drop.slot == 1);
    // Another LFO takes the knob.
    CHECK(dropOnKnob(1, kKnobCutoff, connected).possible);
    // An LFO with two connections takes no third one.
    connected[lfoDestination(0, 1)] = dsp::kDestinationResonance;
    CHECK(!dropOnKnob(0, kKnobVolume, connected).possible);
    CHECK(freeSlot(0, connected) == -1);
    CHECK(freeSlot(1, connected) == 0);

    // The knob shows the connection: a ring and a box.
    Connection c = connection(0, connected);
    CHECK(c.lfo == 0 && c.slot == 0 && c.knob == kKnobCutoff && c.order == 0);
    CHECK(connection(1, connected).knob == kKnobResonance);
    CHECK(connection(2, connected).knob == -1);
    connected[lfoDestination(2, 1)] = dsp::kDestinationCutoff;
    c = connection(5, connected);
    CHECK(c.lfo == 2 && c.slot == 1 && c.knob == kKnobCutoff && c.order == 1);
    const Knob& cutoff = kKnobs[kKnobCutoff];
    hit = hitTest(cutoff.cx, cutoff.cy - ringRadius(0), connected, 0);
    CHECK(hit.target == Target::Ring && hit.index == 0);
    hit = hitTest(cutoff.cx - ringRadius(1), cutoff.cy, connected, 0);
    CHECK(hit.target == Target::Ring && hit.index == 5);
    // The ring has a gap at the bottom.
    CHECK(hitTest(cutoff.cx, cutoff.cy + ringRadius(0), connected, 0).target !=
          Target::Ring);
    hit = hitTest(badgeRect(c).centreX(), badgeRect(c).centreY(), connected, 0);
    CHECK(hit.target == Target::Badge && hit.index == 5);
    // The knob itself is still a knob.
    CHECK(hitTest(cutoff.cx, cutoff.cy, connected, 0).target == Target::Knob);
    // Pitch is on the Tune knob of Osc 1. Width has no knob while the wave
    // is a saw.
    CHECK(destinationKnob(dsp::kDestinationPitch, init) == kKnobOsc1Tune);
    CHECK(destinationKnob(dsp::kDestinationWidth, init) == -1);
    CHECK(destinationKnob(dsp::kDestinationWidth, square) == kKnobOsc1Shape);
    CHECK(destinationKnob(dsp::kDestinationNone, init) == -1);
    CHECK_NEAR(destinationSpan(dsp::kDestinationPitch), 0.25, 1.0e-6);
    CHECK_NEAR(destinationSpan(dsp::kDestinationCutoff), 0.5017, 1.0e-3);
    CHECK(destinationSpan(dsp::kDestinationNone) == 0.0f);

    // The text of the values.
    CHECK(text(kParameterSeqRate, 3.0f) == "1/16");
    CHECK(text(kParameterSeqSteps, 12.0f) == "12");
    CHECK(text(kParameterSeqRestart, 1.0f) == "Note");
    CHECK(text(kParameterOsc1Tune, -12.0f) == "-12 st");
    CHECK(text(kParameterOsc1Tune, 0.0f) == "0 st");
    CHECK(text(kParameterOsc2Detune, 7.0f) == "+7 ct");
    CHECK(text(kParameterOsc1Table, 3.0f) == "Vowel A");
    CHECK(text(kParameterFilterCutoff, 260.0f) == "260 Hz");
    CHECK(text(kParameterFilterCutoff, 20000.0f) == "20.00 kHz");
    CHECK(text(kParameterFilterEnv, -40.0f) == "-40%");
    CHECK(text(kParameterAmpAttack, 0.5f) == "0.5 ms");
    CHECK(text(kParameterAmpDecay, 240.0f) == "240 ms");
    CHECK(text(kParameterAmpRelease, 2500.0f) == "2.50 s");
    CHECK(text(kParameterDriveType, 5.0f) == "Rectify");
    CHECK(text(kParameterDelayTime, 5.0f) == "3/16");
    CHECK(text(kParameterVolume, -6.0f) == "-6.0 dB");
    CHECK(text(kParameterVolume, -60.0f) == "-inf dB");
    CHECK(text(kParameterLfo2Rate, 0.0f) == "4 bars");
    CHECK(text(kParameterLfo3Dest1, 6.0f) == "Filter cutoff");
    CHECK(text(kParameterLfo1Amount2, 50.0f) == "+50%");
    CHECK(text(kParameterLfo1Phase, 90.0f) == "90\xC2\xB0");
    CHECK(text(kParameterOsc2Level, 70.0f) == "70%");
    CHECK(text(kParameterCount, 1.0f).empty());

    float value = 0.0f;
    CHECK(parseValue(kParameterFilterCutoff, "1.2k", value));
    CHECK_NEAR(value, 1200.0, 0.01);
    CHECK(parseValue(kParameterAmpDecay, "1,5 s", value));
    CHECK_NEAR(value, 1500.0, 0.01);
    CHECK(parseValue(kParameterAmpDecay, "80 ms", value));
    CHECK_NEAR(value, 80.0, 0.01);
    CHECK(parseValue(kParameterVolume, "-200", value));
    CHECK(value == -60.0f);
    CHECK(!parseValue(kParameterVolume, "loud", value));
    CHECK(!parseValue(kParameterVolume, nullptr, value));
    CHECK(entryCharacter('7') && entryCharacter('-') && !entryCharacter('x'));

    CHECK(nextChoice(kParameterSeqLatch, 0.0f) == 1.0f);
    CHECK(nextChoice(kParameterSeqLatch, 1.0f) == 0.0f);
    CHECK(validScale(149) == 100 && validScale(150) == 150 && validScale(900) == 200);

    char note[8]{};
    formatNote(33, note, sizeof(note));
    CHECK(std::strcmp(note, "A1") == 0);
    formatNote(60, note, sizeof(note));
    CHECK(std::strcmp(note, "C4") == 0);
    formatNote(-1, note, sizeof(note));
    CHECK(std::strcmp(note, "--") == 0);

    // The picture of an envelope keeps its parts in order.
    for (const float time : {0.5f, 5000.0f}) {
        ParameterValues values = init;
        values[kParameterAmpAttack] = time;
        values[kParameterAmpDecay] = std::max(1.0f, time);
        values[kParameterAmpRelease] = std::max(1.0f, time);
        const EnvelopeShape shape = envelopeShape(kParameterAmpAttack, values);
        CHECK(shape.attack > 0.0f);
        CHECK(shape.decay > shape.attack);
        CHECK(shape.hold > shape.decay);
        CHECK(shape.release > shape.hold);
        CHECK(shape.release <= 1.0f);
    }
    return test::result("ui_model");
}
