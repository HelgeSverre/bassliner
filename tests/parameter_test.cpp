// The parameter list: the IDs and symbols of the README, the ranges, and the
// scale of a control.

#include <cmath>
#include <cstring>

#include "Parameters.hpp"
#include "check.h"

using namespace bassliner::plugin;

int main() {
    // The IDs and the symbols are a contract with host sessions.
    CHECK(kParameterCount == 72);
    const char* const symbols[kParameterCount] = {
        "seq", "seq_rate", "seq_steps", "seq_swing", "seq_latch", "seq_restart",
        "osc1_wave", "osc1_tune", "osc1_width", "osc1_table", "osc1_position",
        "osc2_wave", "osc2_tune", "osc2_detune", "osc2_level",
        "filter_type", "filter_cutoff", "filter_resonance", "filter_env",
        "filter_key",
        "amp_attack", "amp_decay", "amp_sustain", "amp_release",
        "filter_attack", "filter_decay", "filter_sustain", "filter_release",
        "drive_type", "drive_amount", "drive_mix",
        "delay_time", "delay_feedback", "delay_low_cut", "delay_mix",
        "volume",
        "lfo1_shape", "lfo1_rate", "lfo1_phase", "lfo1_fade", "lfo1_restart",
        "lfo1_dest1", "lfo1_amount1", "lfo1_dest2", "lfo1_amount2",
        "lfo2_shape", "lfo2_rate", "lfo2_phase", "lfo2_fade", "lfo2_restart",
        "lfo2_dest1", "lfo2_amount1", "lfo2_dest2", "lfo2_amount2",
        "lfo3_shape", "lfo3_rate", "lfo3_phase", "lfo3_fade", "lfo3_restart",
        "lfo3_dest1", "lfo3_amount1", "lfo3_dest2", "lfo3_amount2",
        "sub_wave", "sub_octave", "sub_level", "pitch_env_amount",
        "pitch_env_decay", "drive_tone", "width", "slide_time", "accent",
    };
    for (std::uint32_t i = 0; i < kParameterCount; ++i)
        CHECK(std::strcmp(kParameterSpecs[i].symbol, symbols[i]) == 0);
    CHECK(kParameterSeq == 0);
    CHECK(kParameterOsc1Wave == 6);
    CHECK(kParameterFilterType == 15);
    CHECK(kParameterAmpAttack == 20);
    CHECK(kParameterDriveType == 28);
    CHECK(kParameterDelayTime == 31);
    CHECK(kParameterVolume == 35);
    CHECK(kParameterLfo1Shape == 36);
    CHECK(kParameterLfo2Shape == 45);
    CHECK(kParameterLfo3Amount2 == 62);
    CHECK(kParameterSubWave == 63);
    CHECK(kParameterAccent == 71);
    CHECK(lfoParameter(1, kLfoFieldRate) == kParameterLfo2Rate);
    CHECK(lfoDestination(2, 0) == kParameterLfo3Dest1);
    CHECK(lfoDestination(0, 1) == kParameterLfo1Dest2);
    CHECK(lfoAmount(2, 1) == kParameterLfo3Amount2);

    for (std::uint32_t i = 0; i < kParameterCount; ++i) {
        const ParameterSpec& spec = kParameterSpecs[i];
        CHECK(spec.minimum < spec.maximum);
        CHECK(spec.defaultValue >= spec.minimum);
        CHECK(spec.defaultValue <= spec.maximum);
        CHECK(clampParameter(i, spec.minimum - 1000.0f) == spec.minimum);
        CHECK(clampParameter(i, spec.maximum + 1000.0f) == spec.maximum);
        CHECK(clampParameter(i, std::nanf("")) == spec.defaultValue);
        CHECK(!spec.logarithmic || spec.minimum > 0.0f);
        CHECK_NEAR(normaliseParameter(i, spec.minimum), 0.0, 1.0e-6);
        CHECK_NEAR(normaliseParameter(i, spec.maximum), 1.0, 1.0e-6);
        for (const float position : {0.0f, 0.25f, 0.5f, 1.0f}) {
            const float value = denormaliseParameter(i, position);
            CHECK(value >= spec.minimum && value <= spec.maximum);
            if (!spec.integer)
                CHECK_NEAR(normaliseParameter(i, value), position, 1.0e-4);
        }
    }

    // A host cannot automate the table and the destinations.
    for (std::uint32_t i = 0; i < kParameterCount; ++i) {
        const bool fixed =
            i == kParameterOsc1Table ||
            (i >= kParameterLfo1Shape && i <= kParameterLfo3Amount2 &&
             ((i - kParameterLfo1Shape) % kLfoFieldCount == kLfoFieldDest1 ||
              (i - kParameterLfo1Shape) % kLfoFieldCount == kLfoFieldDest2));
        CHECK(kParameterSpecs[i].automatable == !fixed);
    }

    CHECK(clampParameter(kParameterSeqSteps, 7.6f) == 8.0f);
    CHECK(clampParameter(kParameterOsc1Tune, -3.4f) == -3.0f);
    CHECK(clampParameter(kParameterCount, 1.0f) == 0.0f);
    // A logarithmic control: the middle of Cutoff is 632 Hz.
    CHECK_NEAR(denormaliseParameter(kParameterFilterCutoff, 0.5f), 632.46, 0.1);

    const ParameterValues values = defaultValues();
    CHECK(values[kParameterSeqRate] == 3.0f);
    CHECK(values[kParameterVolume] == -6.0f);
    CHECK(kSeqRates.size() == 6);
    CHECK(kSeqRates[3].stepsPerQuarter == 4.0);
    return test::result("parameter");
}
