// The filters: the slopes, the peak of the band-pass, and that the
// resonance stays limited.

#include <cmath>

#include "check.h"
#include "filter.h"

using namespace bassliner::dsp;

namespace {

constexpr double kRate = 48000.0;
constexpr double kPi2 = 6.28318530717958647692;

// The gain of the filter for a sine of a small level.
double gainAt(const int type, const double cutoff, const double resonance,
              const double frequency) {
    Filter filter;
    filter.setSampleRate(kRate);
    filter.set(cutoff, resonance);
    double peak = 0.0;
    for (int i = 0; i < 48000; ++i) {
        const double out =
            filter.process(0.01 * std::sin(kPi2 * frequency * i / kRate), type);
        if (i > 24000)
            peak = std::max(peak, std::abs(out));
    }
    return peak / 0.01;
}

double decibels(const double gain) { return 20.0 * std::log10(gain); }

} // namespace

int main() {
    // The pass band.
    CHECK_NEAR(decibels(gainAt(kFilterLowPass24, 1000.0, 0.0, 50.0)), 0.0, 0.5);
    CHECK_NEAR(decibels(gainAt(kFilterLowPass12, 1000.0, 0.0, 50.0)), 0.0, 0.5);
    CHECK_NEAR(decibels(gainAt(kFilterHighPass12, 1000.0, 0.0, 15000.0)), 0.0, 0.5);

    // Three octaves from the cutoff.
    CHECK(decibels(gainAt(kFilterLowPass24, 1000.0, 0.0, 8000.0)) < -60.0);
    const double low12 = decibels(gainAt(kFilterLowPass12, 1000.0, 0.0, 8000.0));
    CHECK(low12 < -32.0);
    CHECK(low12 > -45.0);
    CHECK(decibels(gainAt(kFilterHighPass12, 1000.0, 0.0, 125.0)) < -32.0);

    // The band-pass has its peak at the cutoff.
    const double centre = gainAt(kFilterBandPass12, 1000.0, 0.5, 1000.0);
    CHECK(centre > gainAt(kFilterBandPass12, 1000.0, 0.5, 500.0) * 1.5);
    CHECK(centre > gainAt(kFilterBandPass12, 1000.0, 0.5, 2000.0) * 1.5);

    // Resonance makes a peak at the cutoff.
    for (const int type : {kFilterLowPass24, kFilterLowPass12}) {
        CHECK(
            gainAt(type, 1000.0, 0.9, 1000.0) >
            2.0 * gainAt(type, 1000.0, 0.0, 1000.0)
        );
    }

    // At full resonance the filter does not oscillate on its own: after a
    // loud burst the output goes to silence.
    for (const int type : {kFilterLowPass24, kFilterLowPass12,
                           kFilterBandPass12, kFilterHighPass12}) {
        Filter filter;
        filter.setSampleRate(kRate);
        filter.set(800.0, 1.0);
        double peak = 0.0;
        for (int i = 0; i < 96000; ++i) {
            const double in = i < 4800 ? (i % 100 < 50 ? 1.0 : -1.0) : 0.0;
            const double out = filter.process(in, type);
            CHECK(std::isfinite(out));
            if (i > 72000)
                peak = std::max(peak, std::abs(out));
        }
        CHECK(peak < 1.0e-3);
    }

    // A cutoff that jumps on every sample is stable.
    for (const int type : {kFilterLowPass24, kFilterLowPass12}) {
        Filter filter;
        filter.setSampleRate(kRate);
        double peak = 0.0;
        for (int i = 0; i < 48000; ++i) {
            filter.set(i % 2 == 0 ? 40.0 : 18000.0, 1.0);
            peak = std::max(
                peak,
                std::abs(filter.process(i % 200 < 100 ? 1.0 : -1.0, type))
            );
        }
        CHECK(std::isfinite(peak));
        CHECK(peak < 30.0);
    }

    // The cutoff has limits.
    Filter filter;
    filter.setSampleRate(kRate);
    filter.set(1.0, 0.0);
    CHECK(filter.cutoff() == 20.0);
    filter.set(1.0e6, 0.0);
    CHECK(filter.cutoff() == 20000.0);
    return test::result("filter");
}
