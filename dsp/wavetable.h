#pragma once

// The wavetables of Osc 1. A frame is one cycle of a wave. The first eight
// tables have 64 frames and are made from formulas. The other tables are
// from the Access Virus TI (virus_tables.h) and have 3 to 64 frames. All
// tables are made at the first use.
//
// Each frame is stored at nine levels. Level 0 has 256 harmonics, and each
// next level has half as many. The reader takes the level whose highest
// harmonic is below half the sample rate for the note, so a table does not
// alias.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

#include "oscillator.h"
#include "virus_tables.h"

namespace bassliner::dsp {

inline constexpr int kFormulaTableCount = 8;
inline constexpr int kTableCount = kFormulaTableCount + kVirusTableCount;
// The number of frames of a table that is made from a formula.
inline constexpr int kTableFrames = 64;

inline constexpr std::array<const char*, kFormulaTableCount> kFormulaTableNames{{
    "Classic",
    "Harmonics",
    "Resonant",
    "Vowel A",
    "Vowel B",
    "Sync",
    "Fold",
    "FM",
}};

inline constexpr std::array<const char*, kTableCount> kTableNames = [] {
    std::array<const char*, kTableCount> names{};
    for (int i = 0; i < kFormulaTableCount; ++i)
        names[static_cast<std::size_t>(i)] =
            kFormulaTableNames[static_cast<std::size_t>(i)];
    for (int i = 0; i < kVirusTableCount; ++i)
        names[static_cast<std::size_t>(kFormulaTableCount + i)] =
            kVirusTables[static_cast<std::size_t>(i)].name;
    return names;
}();

// The number of frames of a table.
constexpr int tableFrames(const int table) noexcept {
    return table < kFormulaTableCount
               ? kTableFrames
               : kVirusTables[static_cast<std::size_t>(
                                  table - kFormulaTableCount)]
                     .waves;
}

class Wavetables {
public:
    static constexpr int kLevels = 9;
    static constexpr int kMaxHarmonics = 256;

    // The one set of tables of the program. The first call makes it, so the
    // first call must not come from the audio thread.
    static const Wavetables& shared() {
        static const Wavetables instance;
        return instance;
    }

    static constexpr int levelHarmonics(const int level) noexcept {
        return kMaxHarmonics >> level;
    }

    // The number of samples of one cycle at a level.
    static constexpr int levelSize(const int level) noexcept {
        const int size = 8 * (kMaxHarmonics >> level);
        return size < 64 ? 64 : size;
    }

    // The level for a phase increment (frequency / sample rate).
    static int levelFor(const double increment) noexcept {
        const double allowed = increment > 0.0 ? 0.5 / increment : 1.0e9;
        int level = 0;
        while (level < kLevels - 1 && levelHarmonics(level) > allowed)
            ++level;
        return level;
    }

    // One cycle: levelSize(level) samples, and one more sample that is equal
    // to the first one.
    const float* frame(const int table, const int frame,
                       const int level) const noexcept {
        return data_.data() +
               static_cast<std::size_t>(
                   first_[static_cast<std::size_t>(table)] + frame) *
                   stride_ +
               offsets_[static_cast<std::size_t>(level)];
    }

    // One sample. `position` goes from 0 (the first frame) to 1 (the last
    // frame). `phase` goes from 0 to 1.
    double read(const int number, const double position, const double phase,
                const double increment) const noexcept {
        const int table = std::clamp(number, 0, kTableCount - 1);
        const int frames = tableFrames(table);
        const int level = levelFor(increment);
        const double place = std::clamp(position, 0.0, 1.0) * (frames - 1);
        const int first = std::min(static_cast<int>(place), frames - 2);
        const double blend = place - first;
        const int size = levelSize(level);
        const double sample = std::clamp(phase, 0.0, 1.0) * size;
        const int index = std::min(static_cast<int>(sample), size - 1);
        const double part = sample - index;
        const float* const a = frame(table, first, level);
        const float* const b = a + stride_;
        const double low = a[index] + (a[index + 1] - a[index]) * part;
        const double high = b[index] + (b[index + 1] - b[index]) * part;
        return low + (high - low) * blend;
    }

    // The phase of the first harmonic of the frame at `position`, from 0
    // to 1: the harmonic is sin(2 pi (t + phase)).
    double firstHarmonicPhase(const int number,
                              const double position) const noexcept {
        const int table = std::clamp(number, 0, kTableCount - 1);
        const int frames = tableFrames(table);
        const int index = static_cast<int>(
            std::lround(std::clamp(position, 0.0, 1.0) * (frames - 1)));
        return lean_[static_cast<std::size_t>(
            first_[static_cast<std::size_t>(table)] + index)];
    }

private:
    using Complex = std::complex<double>;
    // The size of the cycle that a formula in the time domain is sampled at.
    static constexpr int kSourceSize = 4096;

    Wavetables() {
        std::size_t offset = 0;
        for (int level = 0; level < kLevels; ++level) {
            offsets_[static_cast<std::size_t>(level)] = offset;
            offset += static_cast<std::size_t>(levelSize(level)) + 1;
        }
        stride_ = offset;
        int frames = 0;
        for (int table = 0; table < kTableCount; ++table) {
            first_[static_cast<std::size_t>(table)] = frames;
            frames += tableFrames(table);
        }
        data_.assign(stride_ * static_cast<std::size_t>(frames), 0.0f);
        lean_.assign(static_cast<std::size_t>(frames), 0.0);

        // sine[n] and cosine[n] are the levels of harmonic n.
        std::vector<double> sine(kMaxHarmonics + 1);
        std::vector<double> cosine(kMaxHarmonics + 1);
        std::vector<Complex> work;
        for (int table = 0; table < kFormulaTableCount; ++table) {
            for (int index = 0; index < kTableFrames; ++index) {
                const double t =
                    static_cast<double>(index) / (kTableFrames - 1);
                std::fill(sine.begin(), sine.end(), 0.0);
                std::fill(cosine.begin(), cosine.end(), 0.0);
                if (!spectrum(table, index, t, sine)) {
                    work.assign(kSourceSize, Complex());
                    for (int i = 0; i < kSourceSize; ++i)
                        work[static_cast<std::size_t>(i)] = shape(
                            table,
                            t,
                            (i + 0.5) / kSourceSize
                        );
                    transform(work, false);
                    for (int n = 1; n <= kMaxHarmonics; ++n) {
                        const Complex& bin = work[static_cast<std::size_t>(n)];
                        cosine[static_cast<std::size_t>(n)] =
                            2.0 * bin.real() / kSourceSize;
                        sine[static_cast<std::size_t>(n)] =
                            -2.0 * bin.imag() / kSourceSize;
                    }
                }
                store(table, index, sine, cosine, work);
            }
        }
        // The tables of the Virus are stored as harmonics.
        for (int table = 0; table < kVirusTableCount; ++table) {
            const VirusTable& source =
                kVirusTables[static_cast<std::size_t>(table)];
            for (int index = 0; index < source.waves; ++index) {
                const std::int16_t* const wave =
                    kVirusWaves + static_cast<std::size_t>(
                                      source.first + index) *
                                      kVirusHarmonics * 2;
                std::fill(sine.begin(), sine.end(), 0.0);
                std::fill(cosine.begin(), cosine.end(), 0.0);
                const int harmonics =
                    std::min<int>(kVirusHarmonics, kMaxHarmonics);
                for (int n = 1; n <= harmonics; ++n) {
                    cosine[static_cast<std::size_t>(n)] = wave[2 * (n - 1)];
                    sine[static_cast<std::size_t>(n)] = -wave[2 * (n - 1) + 1];
                }
                store(kFormulaTableCount + table, index, sine, cosine, work);
            }
        }
    }

    // The frame as levels of harmonics, for the tables that are made in the
    // frequency domain. Returns false for the other tables.
    static bool spectrum(const int table, const int index, const double t,
                         std::vector<double>& sine) {
        // The pitch that the formants of the vowel tables are right for.
        constexpr double kVowelPitch = 65.41;
        const auto peak = [](const double frequency, const double centre) {
            const double width = 60.0 + 0.05 * centre;
            const double distance = (frequency - centre) / width;
            return 1.0 / (1.0 + distance * distance);
        };
        switch (table) {
        case 1: // Harmonics: a saw with harmonics 1 to N.
            for (int n = 1; n <= index + 1; ++n)
                sine[static_cast<std::size_t>(n)] = 1.0 / n;
            return true;
        case 2: { // Resonant: a saw through a low-pass filter with a peak.
            const double centre = 2.0 + 38.0 * t;
            for (int n = 1; n <= kMaxHarmonics; ++n) {
                const double ratio = n / centre;
                const double a = 1.0 - ratio * ratio;
                const double b = ratio / 5.0;
                sine[static_cast<std::size_t>(n)] =
                    1.0 / (n * std::sqrt(a * a + b * b));
            }
            return true;
        }
        case 3: { // Vowel A: two formants through U, O, A, E, I.
            static constexpr double kFirst[5] = {325.0, 450.0, 730.0, 530.0,
                                                 270.0};
            static constexpr double kSecond[5] = {700.0, 800.0, 1090.0, 1840.0,
                                                  2290.0};
            const double place = t * 4.0;
            const int vowel = std::min(static_cast<int>(place), 3);
            const double blend = place - vowel;
            const double first =
                kFirst[vowel] + (kFirst[vowel + 1] - kFirst[vowel]) * blend;
            const double second =
                kSecond[vowel] + (kSecond[vowel + 1] - kSecond[vowel]) * blend;
            for (int n = 1; n <= kMaxHarmonics; ++n) {
                const double frequency = n * kVowelPitch;
                sine[static_cast<std::size_t>(n)] =
                    (0.05 + peak(frequency, first) +
                     0.8 * peak(frequency, second)) /
                    n;
            }
            return true;
        }
        case 4: { // Vowel B: three formants that go up one octave.
            const double scale = 1.0 + t;
            for (int n = 1; n <= kMaxHarmonics; ++n) {
                const double frequency = n * kVowelPitch;
                sine[static_cast<std::size_t>(n)] =
                    (0.05 + peak(frequency, 700.0 * scale) +
                     0.8 * peak(frequency, 1100.0 * scale) +
                     0.5 * peak(frequency, 2500.0 * scale)) /
                    n;
            }
            return true;
        }
        default:
            return false;
        }
    }

    // The frame as a function of the phase, for the tables that are made in
    // the time domain.
    static double shape(const int table, const double t,
                        const double phase) noexcept {
        const double saw = 2.0 * phase - 1.0;
        switch (table) {
        case 0: { // Classic: triangle, saw, square, pulse of 5 %.
            const double triangle = 1.0 - 4.0 * std::abs(phase - 0.5);
            const double place = t * 3.0;
            if (place < 1.0)
                return triangle + (saw - triangle) * place;
            const double square = phase < 0.5 ? 1.0 : -1.0;
            if (place < 2.0)
                return saw + (square - saw) * (place - 1.0);
            const double width = 0.5 - 0.45 * (place - 2.0);
            return (phase < width ? 1.0 : -1.0) - (2.0 * width - 1.0);
        }
        case 5: { // Sync: a saw at 1 to 8 times the pitch, in a window.
            const double ratio = 1.0 + 7.0 * t;
            const double turns = phase * ratio;
            const double slave = 2.0 * (turns - std::floor(turns)) - 1.0;
            const double fade = std::cos(0.25 * kTwoPi * phase);
            const double window =
                1.0 - std::min(1.0, ratio - 1.0) * (1.0 - fade * fade);
            return slave * window;
        }
        case 6: { // Fold: a sine through a wave folder with a gain of 1 to 8.
            const double level = (1.0 + 7.0 * t) * std::sin(kTwoPi * phase);
            const double turn = level - 1.0 - 4.0 * std::floor((level - 1.0) / 4.0);
            return std::abs(turn - 2.0) - 1.0;
        }
        default: // FM: the phase moved by a sine at twice the pitch.
            return std::sin(kTwoPi * phase +
                            8.0 * t * std::sin(2.0 * kTwoPi * phase));
        }
    }

    // Write all levels of one frame. The frame gets a peak of 1 at level 0.
    void store(const int table, const int index,
               const std::vector<double>& sine,
               const std::vector<double>& cosine,
               std::vector<Complex>& work) {
        // 1 / (the peak of the frame at level 0).
        double norm = 0.0;
        for (int level = 0; level < kLevels; ++level) {
            const int size = levelSize(level);
            const int harmonics = levelHarmonics(level);
            work.assign(static_cast<std::size_t>(size), Complex());
            for (int n = 1; n <= harmonics; ++n) {
                const Complex bin(
                    0.5 * size * cosine[static_cast<std::size_t>(n)],
                    -0.5 * size * sine[static_cast<std::size_t>(n)]
                );
                work[static_cast<std::size_t>(n)] = bin;
                work[static_cast<std::size_t>(size - n)] = std::conj(bin);
            }
            transform(work, true);
            // The inverse transform has no division by the size.
            if (level == 0) {
                double peak = 0.0;
                for (const Complex& value : work)
                    peak = std::max(peak, std::abs(value.real()));
                norm = peak > 1.0e-9 ? size / peak : 0.0;
                lean_[static_cast<std::size_t>(
                    first_[static_cast<std::size_t>(table)] + index)] =
                    std::atan2(cosine[1], sine[1]) / kTwoPi;
            }
            const double gain = norm / size;
            float* const out = const_cast<float*>(frame(table, index, level));
            for (int i = 0; i < size; ++i)
                out[i] = static_cast<float>(
                    work[static_cast<std::size_t>(i)].real() * gain);
            out[size] = out[0];
        }
    }

    // A fast Fourier transform in place. The size is a power of 2. The
    // inverse has no division by the size.
    static void transform(std::vector<Complex>& values, const bool inverse) {
        const std::size_t size = values.size();
        for (std::size_t i = 1, j = 0; i < size; ++i) {
            std::size_t bit = size >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap(values[i], values[j]);
        }
        for (std::size_t length = 2; length <= size; length <<= 1) {
            const double angle =
                (inverse ? kTwoPi : -kTwoPi) / static_cast<double>(length);
            const Complex step(std::cos(angle), std::sin(angle));
            for (std::size_t start = 0; start < size; start += length) {
                Complex turn(1.0, 0.0);
                for (std::size_t k = 0; k < length / 2; ++k) {
                    const Complex even = values[start + k];
                    const Complex odd = values[start + k + length / 2] * turn;
                    values[start + k] = even + odd;
                    values[start + k + length / 2] = even - odd;
                    turn *= step;
                }
            }
        }
    }

    std::vector<float> data_;
    std::array<std::size_t, kLevels> offsets_{};
    // The first frame of each table in data_.
    std::array<int, kTableCount> first_{};
    // The phase of the first harmonic of each frame.
    std::vector<double> lean_;
    std::size_t stride_ = 0;
};

} // namespace bassliner::dsp
