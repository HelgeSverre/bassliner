// The envelope: the times and the levels.

#include <cmath>

#include "check.h"
#include "envelope.h"

using namespace bassliner::dsp;

int main() {
    const double rate = 48000.0;
    Envelope envelope;
    envelope.setSampleRate(rate);
    envelope.set(10.0, 100.0, 0.5, 200.0);
    CHECK(!envelope.active());
    CHECK(envelope.next() == 0.0);
    envelope.gate(false);
    CHECK(!envelope.active());

    // The attack is a straight line of 10 ms.
    envelope.gate(true);
    for (int i = 0; i < 240; ++i)
        envelope.next();
    CHECK_NEAR(envelope.level(), 0.5, 0.01);
    for (int i = 0; i < 240; ++i)
        envelope.next();
    CHECK_NEAR(envelope.level(), 1.0, 0.01);

    // After the decay time, 0.1 % of the way to Sustain is left.
    for (int i = 0; i < 4800; ++i)
        envelope.next();
    CHECK_NEAR(envelope.level(), 0.5 + 0.5 * 0.001, 0.0005);
    for (int i = 0; i < 48000; ++i)
        envelope.next();
    CHECK_NEAR(envelope.level(), 0.5, 1.0e-6);
    CHECK(envelope.active());

    // The release ends in silence.
    envelope.gate(false);
    for (int i = 0; i < 9600; ++i)
        envelope.next();
    CHECK_NEAR(envelope.level(), 0.5 * 0.001, 0.0005);
    for (int i = 0; i < 9600; ++i)
        envelope.next();
    CHECK(envelope.level() == 0.0);
    CHECK(!envelope.active());

    // A new note starts from the current level, so there is no step.
    envelope.gate(true);
    for (int i = 0; i < 480; ++i)
        envelope.next();
    const double before = envelope.level();
    envelope.gate(true);
    CHECK(envelope.next() >= before);

    // The shortest attack is not one sample.
    Envelope fast;
    fast.setSampleRate(rate);
    fast.set(0.5, 1.0, 1.0, 1.0);
    fast.gate(true);
    CHECK(fast.next() < 0.1);
    for (int i = 0; i < 24; ++i)
        fast.next();
    CHECK(fast.level() == 1.0);
    return test::result("envelope");
}
