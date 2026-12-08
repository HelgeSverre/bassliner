// The oscillator: range, DC, the start of a cycle, and aliasing.

#include <cmath>

#include "check.h"
#include "oscillator.h"

using namespace bassliner::dsp;

namespace {

// The level of one frequency in a signal that `next` makes.
template <typename Next>
double levelAt(const double frequency, const double sampleRate, Next next) {
    const int count = 48000;
    double re = 0.0;
    double im = 0.0;
    for (int i = 0; i < count; ++i) {
        const double value = next();
        const double angle = kTwoPi * frequency * i / sampleRate;
        re += value * std::cos(angle);
        im += value * std::sin(angle);
    }
    return 2.0 * std::sqrt(re * re + im * im) / count;
}

} // namespace

int main() {
    const double rate = 48000.0;
    CHECK_NEAR(noteFrequency(69.0), 440.0, 1.0e-9);
    CHECK_NEAR(noteFrequency(57.0), 220.0, 1.0e-9);

    for (const int wave : {kWaveSaw, kWaveSquare, kWaveTriangle}) {
        for (const double width : {0.5, 0.2, 0.9}) {
            Oscillator osc;
            double sum = 0.0;
            double peak = 0.0;
            const int count = 48000;
            for (int i = 0; i < count; ++i) {
                const double value = osc.next(wave, 110.0 / rate, width);
                sum += value;
                peak = std::max(peak, std::abs(value));
            }
            CHECK(std::abs(sum / count) < 0.01);
            CHECK(peak > 0.9);
            CHECK(peak < 2.1);
        }
    }

    // A cycle starts at the lowest point of saw and triangle.
    Oscillator osc;
    osc.next(kWaveSaw, 0.01, 0.5);
    osc.next(kWaveSaw, 0.01, 0.5);
    osc.reset();
    CHECK(osc.next(kWaveTriangle, 0.001, 0.5) == -1.0);
    osc.reset();
    osc.next(kWaveSaw, 0.001, 0.5);
    CHECK(osc.next(kWaveSaw, 0.001, 0.5) < -0.99);

    // Harmonic 30 of 1234.5 Hz is above half the sample rate. Without the
    // correction it comes back at 10965 Hz with a level of 0.021.
    const double pitch = 1234.5;
    const double alias = rate - 30.0 * pitch;
    Oscillator saw;
    const double sawLevel = levelAt(alias, rate, [&] {
        return saw.next(kWaveSaw, pitch / rate, 0.5);
    });
    CHECK(sawLevel < 0.004);
    Oscillator square;
    const double squareLevel = levelAt(rate - 31.0 * pitch, rate, [&] {
        return square.next(kWaveSquare, pitch / rate, 0.5);
    });
    CHECK(squareLevel < 0.008);

    // The level of the first harmonic of a saw is 2 / pi.
    Oscillator low;
    CHECK_NEAR(
        levelAt(100.0, rate, [&] { return low.next(kWaveSaw, 100.0 / rate, 0.5); }),
        2.0 / 3.14159265,
        0.01
    );
    return test::result("oscillator");
}
