// The ping-pong delay: where the repeats come, and the low cut.

#include <cmath>

#include "check.h"
#include "delay.h"

using namespace bassliner::dsp;

int main() {
    CHECK(kDelayTimes.size() == 9);
    CHECK_NEAR(kDelayTimes[5].quarters, 0.75, 1.0e-12); // 3/16

    const double rate = 48000.0;
    PingPongDelay delay;
    delay.setSampleRate(rate);

    // A short burst at 2 kHz. The repeats come left, right, left.
    const int time = 6000;
    double leftPeak[4]{};
    double rightPeak[4]{};
    for (int i = 0; i < 4 * time; ++i) {
        const double in =
            i < 480 ? std::sin(6.28318530717958647692 * 2000.0 * i / rate) : 0.0;
        double left = 0.0;
        double right = 0.0;
        delay.process(in, time, 0.5, 20.0, left, right);
        leftPeak[i / time] = std::max(leftPeak[i / time], std::abs(left));
        rightPeak[i / time] = std::max(rightPeak[i / time], std::abs(right));
    }
    CHECK(leftPeak[0] == 0.0);
    CHECK(rightPeak[0] == 0.0);
    CHECK(leftPeak[1] > 0.5);
    CHECK(rightPeak[1] == 0.0);
    CHECK(leftPeak[2] < 1.0e-3);
    CHECK(rightPeak[2] > 0.5);
    // The third repeat has the feedback gain.
    CHECK_NEAR(leftPeak[3] / leftPeak[1], 0.5, 0.1);
    CHECK(rightPeak[3] < 1.0e-3);

    // Without feedback there are two repeats.
    delay.reset();
    double late = 0.0;
    for (int i = 0; i < 5 * time; ++i) {
        double left = 0.0;
        double right = 0.0;
        delay.process(i < 480 ? 1.0 : 0.0, time, 0.0, 20.0, left, right);
        if (i >= 3 * time)
            late = std::max(late, std::max(std::abs(left), std::abs(right)));
    }
    CHECK(late < 1.0e-6);

    // The low cut takes a tone of 50 Hz out of the repeats.
    for (const double cut : {20.0, 800.0}) {
        delay.reset();
        double peak = 0.0;
        for (int i = 0; i < 48000; ++i) {
            double left = 0.0;
            double right = 0.0;
            delay.process(
                std::sin(6.28318530717958647692 * 50.0 * i / rate),
                time,
                0.0,
                cut,
                left,
                right
            );
            if (i > 24000)
                peak = std::max(peak, std::abs(left));
        }
        if (cut < 100.0)
            CHECK(peak > 0.8);
        else
            CHECK(peak < 0.1);
    }

    // A time outside the buffer is safe.
    double left = 0.0;
    double right = 0.0;
    delay.process(1.0, 1.0e9, 2.0, 1.0e9, left, right);
    delay.process(1.0, -5.0, -1.0, -1.0, left, right);
    CHECK(std::isfinite(left) && std::isfinite(right));
    PingPongDelay empty;
    empty.process(1.0, 100.0, 0.5, 100.0, left, right);
    CHECK(left == 0.0 && right == 0.0);
    return test::result("delay");
}
