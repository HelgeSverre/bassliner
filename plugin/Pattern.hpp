#pragma once

// The pattern of the sequencer: 16 steps, and their text form in the plugin
// state.

#include <array>
#include <cstddef>
#include <cstdint>

namespace bassliner::plugin {

inline constexpr int kStepCount = 16;
inline constexpr int kOffsetRange = 12; // semitones, each way
inline constexpr int kOctaveRange = 2;  // octaves, each way
inline constexpr int kGateMinimum = 5;  // percent
inline constexpr int kGateDefault = 50;

struct Step {
    bool on = true;          // false: a rest
    int offset = 0;          // semitones from the held key
    int octave = 0;
    int gate = kGateDefault; // percent of the step

    constexpr bool operator==(const Step& other) const noexcept {
        return on == other.on && offset == other.offset &&
               octave == other.octave && gate == other.gate;
    }
};

constexpr int limitInt(const int value, const int low, const int high) noexcept {
    return value < low ? low : value > high ? high : value;
}

constexpr Step limitStep(const Step& step) noexcept {
    return {
        step.on,
        limitInt(step.offset, -kOffsetRange, kOffsetRange),
        limitInt(step.octave, -kOctaveRange, kOctaveRange),
        limitInt(step.gate, kGateMinimum, 100),
    };
}

struct Pattern {
    std::array<Step, kStepCount> steps{};

    constexpr bool operator==(const Pattern& other) const noexcept {
        for (int i = 0; i < kStepCount; ++i) {
            if (!(steps[static_cast<std::size_t>(i)] ==
                  other.steps[static_cast<std::size_t>(i)]))
                return false;
        }
        return true;
    }
};

// One step as a number, for an atomic variable.
constexpr std::uint32_t packStep(const Step& step) noexcept {
    const Step s = limitStep(step);
    return (s.on ? 1u : 0u) |
           static_cast<std::uint32_t>(s.offset + kOffsetRange) << 1 |
           static_cast<std::uint32_t>(s.octave + kOctaveRange) << 6 |
           static_cast<std::uint32_t>(s.gate) << 9;
}

constexpr Step unpackStep(const std::uint32_t packed) noexcept {
    return limitStep({
        (packed & 1u) != 0,
        static_cast<int>(packed >> 1 & 31u) - kOffsetRange,
        static_cast<int>(packed >> 6 & 7u) - kOctaveRange,
        static_cast<int>(packed >> 9 & 127u),
    });
}

// The number of characters of a pattern as text, without the end.
inline constexpr std::size_t kPatternTextLength = kStepCount * 7;

// Write the pattern as text. For each step: `0` for a rest or `1` for a
// note, the offset plus 12 as two digits, the octave plus 2 as one digit,
// and the gate in percent as three digits. `size` must be at least
// kPatternTextLength + 1.
inline bool formatPattern(const Pattern& pattern, char* const text,
                          const std::size_t size) noexcept {
    if (text == nullptr || size < kPatternTextLength + 1)
        return false;
    char* out = text;
    const auto digit = [](const int value) {
        return static_cast<char>('0' + value % 10);
    };
    for (const Step& raw : pattern.steps) {
        const Step step = limitStep(raw);
        const int offset = step.offset + kOffsetRange;
        *out++ = step.on ? '1' : '0';
        *out++ = digit(offset / 10);
        *out++ = digit(offset);
        *out++ = digit(step.octave + kOctaveRange);
        *out++ = digit(step.gate / 100);
        *out++ = digit(step.gate / 10);
        *out++ = digit(step.gate);
    }
    *out = 0;
    return true;
}

// Read the text form. Returns false, and leaves `pattern` as it is, for a
// text that is not a pattern.
inline bool parsePattern(const char* const text, Pattern& pattern) noexcept {
    if (text == nullptr)
        return false;
    Pattern result;
    const char* in = text;
    for (Step& step : result.steps) {
        int digits[7]{};
        for (int& value : digits) {
            if (*in < '0' || *in > '9')
                return false;
            value = *in++ - '0';
        }
        const int offset = digits[1] * 10 + digits[2] - kOffsetRange;
        const int octave = digits[3] - kOctaveRange;
        const int gate = digits[4] * 100 + digits[5] * 10 + digits[6];
        if (digits[0] > 1 || offset < -kOffsetRange || offset > kOffsetRange ||
            octave < -kOctaveRange || octave > kOctaveRange ||
            gate < kGateMinimum || gate > 100)
            return false;
        step = {digits[0] == 1, offset, octave, gate};
    }
    if (*in != 0)
        return false;
    pattern = result;
    return true;
}

// Move the first `count` steps by one place. The step that leaves at one
// end comes in at the other.
inline void rotatePattern(Pattern& pattern, const int count,
                          const bool right) noexcept {
    const int n = limitInt(count, 1, kStepCount);
    const auto at = [&](const int i) -> Step& {
        return pattern.steps[static_cast<std::size_t>(i)];
    };
    if (right) {
        const Step last = at(n - 1);
        for (int i = n - 1; i > 0; --i)
            at(i) = at(i - 1);
        at(0) = last;
    } else {
        const Step first = at(0);
        for (int i = 0; i + 1 < n; ++i)
            at(i) = at(i + 1);
        at(n - 1) = first;
    }
}

// A pattern with a rest on every step.
inline Pattern emptyPattern() noexcept {
    Pattern pattern;
    for (Step& step : pattern.steps)
        step.on = false;
    return pattern;
}

} // namespace bassliner::plugin
