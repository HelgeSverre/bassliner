// The drive stage: the laws of the README.

#include <cmath>

#include "check.h"
#include "drive.h"

using namespace bassliner::dsp;

namespace {

constexpr double kRate = 48000.0;

struct Measured {
    double rms;
    double peak;
    double mean;
};

Measured run(const int type, const double amount, const double mix,
             const double level) {
    Drive drive;
    drive.setSampleRate(kRate);
    drive.reset();
    Measured result{0.0, 0.0, 0.0};
    const int count = 48000;
    for (int i = 0; i < 2 * count; ++i) {
        const double in =
            level * std::sin(6.28318530717958647692 * 110.0 * i / kRate);
        const double out = drive.process(in, type, amount, mix);
        if (i < count)
            continue;
        result.rms += out * out;
        result.peak = std::max(result.peak, std::abs(out));
        result.mean += out;
    }
    result.rms = std::sqrt(result.rms / count);
    result.mean /= count;
    return result;
}

} // namespace

int main() {
    CHECK(kDriveNames.size() == 8);
    const double sine = 0.5 / std::sqrt(2.0);

    // Off and a mix of 0 change nothing.
    Drive drive;
    drive.setSampleRate(kRate);
    CHECK(drive.process(0.3, kDriveOff, 1.0, 1.0) == 0.3);
    for (int type = 1; type < kDriveTypeCount; ++type)
        CHECK_NEAR(run(type, 0.7, 0.0, 0.5).rms, sine, 1.0e-9);

    // At an amount of 0, the curves and Digital change a small signal very
    // little.
    for (const int type : {kDriveLight, kDriveSoft, kDriveHard, kDriveDigital})
        CHECK_NEAR(run(type, 0.0, 1.0, 0.05).rms, 0.05 / std::sqrt(2.0), 0.002);

    // The curves keep the loudness in a range, and leave no DC.
    for (const int type : {kDriveLight, kDriveSoft, kDriveHard}) {
        for (const double amount : {0.0, 0.5, 1.0}) {
            const Measured m = run(type, amount, 1.0, 0.5);
            CHECK(m.rms > 0.5 * sine);
            CHECK(m.rms < 2.0 * sine);
            CHECK(std::abs(m.mean) < 0.01);
        }
    }
    // The two halves of the wave get different limits.
    CHECK(driveCurve(kDriveSoft, 4.0) > -driveCurve(kDriveSoft, -4.0) + 0.3);
    CHECK(driveCurve(kDriveLight, 4.0) < -driveCurve(kDriveLight, -4.0) - 0.3);
    CHECK_NEAR(driveCurve(kDriveHard, 0.5), 0.5, 0.01);
    CHECK_NEAR(driveCurve(kDriveHard, 3.0), 1.0, 0.01);

    // Digital never leaves full scale.
    CHECK(run(kDriveDigital, 1.0, 1.0, 1.0).peak <= 1.0);

    // Rectify: the gain of the positive half.
    CHECK_NEAR(rectifyGain(0.0), 2.0, 1.0e-12);
    CHECK_NEAR(rectifyGain(0.25), 1.0, 1.0e-12);
    CHECK_NEAR(rectifyGain(0.5), 0.0, 1.0e-12);
    CHECK_NEAR(rectifyGain(1.0), -2.0, 1.0e-12);
    // At 0.25 the wave is as it was.
    CHECK_NEAR(run(kDriveRectify, 0.25, 1.0, 0.5).rms, sine, 0.01);
    CHECK(std::abs(run(kDriveRectify, 0.5, 1.0, 0.5).mean) < 0.01);

    // Bits: 256 levels to 4 levels.
    CHECK_NEAR(bitStep(0.0), 1.0 / 256.0, 1.0e-12);
    CHECK_NEAR(bitStep(1.0), 0.25, 1.0e-12);
    CHECK(drive.process(0.3, kDriveBits, 1.0, 1.0) == 0.25);
    CHECK(drive.process(-0.4, kDriveBits, 1.0, 1.0) == -0.5);

    // Rate: 48 kHz to 400 Hz. At 400 Hz a value lasts 120 samples.
    CHECK_NEAR(reducedRate(0.0), 48000.0, 1.0e-6);
    CHECK_NEAR(reducedRate(1.0), 400.0, 1.0e-6);
    drive.reset();
    int changes = 0;
    double last = 0.0;
    for (int i = 0; i < 48000; ++i) {
        const double out = drive.process(i * 1.0e-5, kDriveRate, 1.0, 1.0);
        if (out != last)
            ++changes;
        last = out;
    }
    CHECK(changes >= 399);
    CHECK(changes <= 401);
    // At an amount of 0 and a host rate of 48 kHz it changes nothing.
    drive.reset();
    CHECK(drive.process(0.123, kDriveRate, 0.0, 1.0) == 0.123);
    CHECK(drive.process(0.456, kDriveRate, 0.0, 1.0) == 0.456);
    return test::result("drive");
}
