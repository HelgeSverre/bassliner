// The wavetables: level, DC, the frames that the README names, and the
// level for high notes.

#include <cmath>
#include <cstring>

#include "check.h"
#include "wavetable.h"

using namespace bassliner::dsp;

int main() {
    const Wavetables& tables = Wavetables::shared();

    CHECK(Wavetables::levelSize(0) == 2048);
    CHECK(Wavetables::levelHarmonics(0) == 256);
    CHECK(Wavetables::levelHarmonics(Wavetables::kLevels - 1) == 1);
    // 256 harmonics need a note below 93.75 Hz at 48 kHz.
    CHECK(Wavetables::levelFor(55.0 / 48000.0) == 0);
    CHECK(Wavetables::levelFor(110.0 / 48000.0) == 1);
    CHECK(Wavetables::levelFor(0.45) == Wavetables::kLevels - 1);

    for (int table = 0; table < kTableCount; ++table) {
        for (int frame = 0; frame < tableFrames(table); ++frame) {
            const float* const data = tables.frame(table, frame, 0);
            const int size = Wavetables::levelSize(0);
            double peak = 0.0;
            double sum = 0.0;
            bool finite = true;
            for (int i = 0; i < size; ++i) {
                finite = finite && std::isfinite(data[i]);
                peak = std::max(peak, std::abs(static_cast<double>(data[i])));
                sum += data[i];
            }
            CHECK(finite);
            CHECK_NEAR(peak, 1.0, 1.0e-4);
            CHECK(std::abs(sum / size) < 1.0e-3);
            CHECK(data[size] == data[0]);
            // A level with fewer harmonics is not much louder.
            for (int level = 1; level < Wavetables::kLevels; ++level) {
                const float* const lower = tables.frame(table, frame, level);
                for (int i = 0; i <= Wavetables::levelSize(level); ++i)
                    CHECK(std::abs(lower[i]) < 1.6f);
            }
        }
    }

    // Frame 0 of Harmonics, Fold and FM is a sine.
    for (const int table : {1, 6, 7}) {
        double error = 0.0;
        for (int i = 0; i < 200; ++i) {
            const double phase = i / 200.0;
            error = std::max(
                error,
                std::abs(
                    tables.read(table, 0.0, phase, 0.001) -
                    std::sin(kTwoPi * phase)
                )
            );
        }
        CHECK(error < 0.01);
    }

    // The last level of every table has one harmonic.
    for (int table = 0; table < kTableCount; ++table) {
        const float* const data = tables.frame(
            table,
            tableFrames(table) - 1,
            Wavetables::kLevels - 1
        );
        const int size = Wavetables::levelSize(Wavetables::kLevels - 1);
        double re = 0.0;
        double im = 0.0;
        double energy = 0.0;
        for (int i = 0; i < size; ++i) {
            re += data[i] * std::cos(kTwoPi * i / size);
            im += data[i] * std::sin(kTwoPi * i / size);
            energy += static_cast<double>(data[i]) * data[i];
        }
        const double first = 2.0 * (re * re + im * im) / size;
        CHECK_NEAR(first, energy, 1.0e-6 + 1.0e-4 * energy);
    }

    // The reader blends frames, and a position outside the range is safe.
    const double a = tables.read(0, 0.0, 0.3, 0.001);
    const double b = tables.read(0, 1.0 / 63.0, 0.3, 0.001);
    const double half = tables.read(0, 0.5 / 63.0, 0.3, 0.001);
    CHECK_NEAR(half, 0.5 * (a + b), 1.0e-6);
    CHECK(std::isfinite(tables.read(99, 2.0, 1.0, 0.0)));

    // The tables of the Virus: the names, and frames that differ.
    CHECK(kTableCount == 24);
    CHECK(std::strcmp(kTableNames[7], "FM") == 0);
    CHECK(std::strcmp(kTableNames[8], "Finger Bass") == 0);
    CHECK(std::strcmp(kTableNames[11], "Throaty") == 0);
    CHECK(std::strcmp(kTableNames[23], "Domina7rix") == 0);
    for (int table = kFormulaTableCount; table < kTableCount; ++table) {
        CHECK(tableFrames(table) >= 3 && tableFrames(table) <= 64);
        double difference = 0.0;
        for (int i = 0; i < 64; ++i) {
            const double phase = i / 64.0;
            difference = std::max(
                difference,
                std::abs(
                    tables.read(table, 0.0, phase, 0.001) -
                    tables.read(table, 1.0, phase, 0.001)
                )
            );
        }
        CHECK(difference > 0.05);
    }
    CHECK(std::isfinite(tables.read(-1, -1.0, 0.0, 0.6)));
    return test::result("wavetable");
}
