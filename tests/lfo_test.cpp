// The LFO: the shapes, the cycle, the fade, and the lists.

#include <cmath>
#include <cstring>

#include "check.h"
#include "lfo.h"

using namespace bassliner::dsp;

int main() {
    CHECK(kLfoRates.size() == 11);
    CHECK_NEAR(kLfoRates[0].quarters, 16.0, 1.0e-12);
    CHECK_NEAR(kLfoRates[6].quarters, 0.5, 1.0e-12);
    CHECK(kDestinationCount == 11);
    CHECK(std::strcmp(kDestinationNames[kDestinationCutoff], "Filter cutoff") == 0);
    CHECK(std::strcmp(kDestinationNames[kDestinationVolume], "Volume") == 0);

    CHECK_NEAR(lfoValue(kLfoSine, 0.25, 0.0), 1.0, 1.0e-12);
    CHECK_NEAR(lfoValue(kLfoTriangle, 0.0, 0.0), 0.0, 1.0e-12);
    CHECK_NEAR(lfoValue(kLfoTriangle, 0.25, 0.0), 1.0, 1.0e-12);
    CHECK_NEAR(lfoValue(kLfoTriangle, 0.75, 0.0), -1.0, 1.0e-12);
    CHECK_NEAR(lfoValue(kLfoSawDown, 0.0, 0.0), 1.0, 1.0e-12);
    CHECK_NEAR(lfoValue(kLfoSawUp, 0.0, 0.0), -1.0, 1.0e-12);
    CHECK(lfoValue(kLfoSquare, 0.1, 0.0) == 1.0);
    CHECK(lfoValue(kLfoSquare, 0.6, 0.0) == -1.0);
    CHECK(lfoValue(kLfoRandom, 0.6, 0.37) == 0.37);
    for (int shape = 0; shape < kLfoShapeCount; ++shape) {
        for (int i = 0; i < 100; ++i)
            CHECK(std::abs(lfoValue(shape, i / 100.0, 0.5)) <= 1.0);
    }

    Lfo lfo;
    lfo.reset();
    lfo.restart(0.25);
    CHECK_NEAR(lfo.phase(), 0.25, 1.0e-12);
    CHECK_NEAR(lfo.value(kLfoSine), 1.0, 1.0e-12);
    lfo.restart(1.5);
    CHECK_NEAR(lfo.phase(), 0.5, 1.0e-12);

    // Random holds one value for a cycle, and takes a new one after it.
    lfo.restart(0.0);
    const double first = lfo.value(kLfoRandom);
    lfo.advance(0.6, 0.0);
    CHECK(lfo.value(kLfoRandom) == first);
    lfo.advance(0.6, 0.0);
    CHECK(lfo.value(kLfoRandom) != first);
    CHECK_NEAR(lfo.phase(), 0.2, 1.0e-12);
    const double second = lfo.value(kLfoRandom);
    lfo.setPhase(0.9);
    CHECK(lfo.value(kLfoRandom) == second);
    lfo.setPhase(0.1);
    CHECK(lfo.value(kLfoRandom) != second);

    // The fade.
    lfo.restart(0.0);
    CHECK(lfo.fade(0.0) == 1.0);
    CHECK(lfo.fade(1.0) == 0.0);
    lfo.advance(0.1, 0.25);
    CHECK_NEAR(lfo.fade(1.0), 0.25, 1.0e-12);
    lfo.advance(0.1, 2.0);
    CHECK(lfo.fade(1.0) == 1.0);
    return test::result("lfo");
}
