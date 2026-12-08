// The factory presets and the delay presets.

#include <cstring>

#include "Presets.hpp"
#include "check.h"

using namespace bassliner::plugin;

int main() {
    const char* const names[] = {
        "Init", "Offbeat classic", "Rolling midbass", "Triplet bass",
        "Gallop", "Octave jumper", "Growl", "Sub and click",
        "Rolling octave", "Offbeat lift", "Skip roll", "Acid seventh",
        "Minor climb", "Wide arp", "Low drop", "Top hop",
        "Ramp roll", "Dotted push", "Three three two", "Octave weave",
        "Phrygian line", "Rolling line", "Third drop", "Fourth hit",
        "Low and high", "Five roll", "Minor acid",
    };
    CHECK(kPrograms.size() == 27);
    for (std::size_t i = 0; i < kPrograms.size(); ++i) {
        const Program& program = kPrograms[i];
        CHECK(std::strcmp(program.name, names[i]) == 0);
        for (std::uint32_t p = 0; p < kParameterCount; ++p)
            CHECK(clampParameter(p, program.values[p]) == program.values[p]);
        for (const Step& step : program.pattern.steps)
            CHECK(limitStep(step) == step);
        // Each preset is found again, also after a small rounding error.
        CHECK(programIndex(program.values, program.pattern) ==
              static_cast<int>(i));
        ParameterValues rounded = program.values;
        rounded[kParameterFilterCutoff] *= 1.0001f;
        rounded[kParameterVolume] += 0.001f;
        CHECK(programIndex(rounded, program.pattern) == static_cast<int>(i));
        // A preset has at least one note in the length of its pattern.
        bool note = false;
        for (int s = 0; s < static_cast<int>(program.values[kParameterSeqSteps]); ++s)
            note = note || program.pattern.steps[static_cast<std::size_t>(s)].on;
        CHECK(note);
    }

    // Init is the list of default values.
    CHECK(kPrograms[0].values == defaultValues());
    CHECK(kPrograms[0].pattern == Pattern{});

    // A change makes "Custom".
    ParameterValues changed = kPrograms[1].values;
    changed[kParameterFilterCutoff] = 900.0f;
    CHECK(programIndex(changed, kPrograms[1].pattern) == -1);
    Pattern pattern = kPrograms[1].pattern;
    pattern.steps[3].offset = 3;
    CHECK(programIndex(kPrograms[1].values, pattern) == -1);

    // The patterns that the README names.
    CHECK(!kPrograms[1].pattern.steps[0].on && kPrograms[1].pattern.steps[1].on);
    CHECK(kPrograms[1].values[kParameterSeqRate] == 1.0f);
    CHECK(!kPrograms[2].pattern.steps[4].on && kPrograms[2].pattern.steps[7].on);
    CHECK(kPrograms[3].values[kParameterSeqSteps] == 12.0f);
    CHECK(kPrograms[5].pattern.steps[2].octave == 1);
    CHECK(kPrograms[6].values[kParameterOsc1Table] == 11.0f);
    CHECK(kPrograms[8].pattern.steps[2].octave == 1);
    CHECK(kPrograms[11].pattern.steps[3].offset == 10);
    CHECK(kPrograms[11].pattern.steps[5].slide);
    CHECK(kPrograms[2].pattern.steps[2].accent && !kPrograms[2].pattern.steps[1].accent);
    CHECK(kPrograms[13].pattern.steps[7].octave == 2);
    CHECK(!kPrograms[13].pattern.steps[15].on);
    CHECK(!kPrograms[14].pattern.steps[7].on);
    CHECK(delayPresetIndex(kPrograms[11].values) == 1);
    CHECK(kPrograms[16].pattern.steps[3].gate == 90);
    CHECK(kPrograms[17].values[kParameterSeqSteps] == 12.0f);
    CHECK(kPrograms[17].pattern.steps[10].octave == 1);
    CHECK(kPrograms[18].pattern.steps[14].offset == -2);
    CHECK(kPrograms[19].pattern.steps[1].octave == -1);
    CHECK(kPrograms[20].pattern.steps[6].offset == 3);
    CHECK(kPrograms[21].pattern.steps[1].octave == -1);
    CHECK(kPrograms[22].pattern.steps[2].offset == -3);
    CHECK(kPrograms[23].values[kParameterSeqSteps] == 12.0f);
    CHECK(kPrograms[23].pattern.steps[11].octave == 1);
    CHECK(kPrograms[24].pattern.steps[1].offset == 7);
    CHECK(kPrograms[25].values[kParameterSeqSteps] == 5.0f);
    CHECK(kPrograms[26].pattern.steps[11].offset == 8);

    // No two presets are the same.
    for (std::size_t a = 0; a < kPrograms.size(); ++a) {
        for (std::size_t b = a + 1; b < kPrograms.size(); ++b)
            CHECK(std::strcmp(kPrograms[a].name, kPrograms[b].name) != 0);
    }

    // The delay presets.
    CHECK(kDelayPresets.size() == 8);
    CHECK(delayPresetIndex(defaultValues()) == 0);
    for (std::size_t i = 0; i < kDelayPresets.size(); ++i) {
        ParameterValues values = defaultValues();
        detail::setDelay(values, i);
        CHECK(delayPresetIndex(values) == static_cast<int>(i));
        for (const auto parameter : {kParameterDelayTime, kParameterDelayFeedback,
                                     kParameterDelayLowCut, kParameterDelayMix})
            CHECK(clampParameter(parameter, values[parameter]) ==
                  values[parameter]);
    }
    CHECK(delayPresetIndex(kPrograms[2].values) == 0);
    CHECK(delayPresetIndex(kPrograms[5].values) == 1);
    ParameterValues custom = kPrograms[5].values;
    custom[kParameterDelayFeedback] = 60.0f;
    CHECK(delayPresetIndex(custom) == -1);
    return test::result("preset");
}
