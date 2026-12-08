// The pattern: the text form, the number form, and the edits.

#include <cstring>

#include "Pattern.hpp"
#include "check.h"

using namespace bassliner::plugin;

int main() {
    Pattern pattern;
    CHECK(pattern.steps[0].on);
    CHECK(pattern.steps[0].gate == 50);
    pattern.steps[0] = {false, -12, -2, 5};
    pattern.steps[1] = {true, 12, 2, 100};
    pattern.steps[15] = {true, 7, 0, 85, true, true};
    pattern.steps[2].slide = true;

    char text[kPatternTextLength + 1]{};
    CHECK(formatPattern(pattern, text, sizeof(text)));
    CHECK(std::strlen(text) == kPatternTextLength);
    CHECK(std::strncmp(text, "00000050" "12441000" "11220501", 24) == 0);
    CHECK(std::strcmp(text + 15 * 8, "11920853") == 0);
    Pattern read;
    CHECK(parsePattern(text, read));
    CHECK(read == pattern);

    char small[20]{};
    CHECK(!formatPattern(pattern, small, sizeof(small)));

    // A text that is not a pattern changes nothing.
    Pattern kept = pattern;
    CHECK(!parsePattern(nullptr, kept));
    CHECK(!parsePattern("", kept));
    CHECK(!parsePattern("11220500", kept));

    // A text of version 0.1.0: seven digits for each step.
    char old[kStepCount * kPatternOldStepLength + 1]{};
    for (int i = 0; i < kStepCount; ++i)
        std::memcpy(old + i * 7, i == 1 ? "0192085" : "1122050", 7);
    Pattern before;
    CHECK(parsePattern(old, before));
    CHECK(before.steps[1] == (Step{false, 7, 0, 85}));
    CHECK(before.steps[0] == Step{});
    char bad[kPatternTextLength + 2]{};
    std::memcpy(bad, text, kPatternTextLength);
    bad[0] = '2';
    CHECK(!parsePattern(bad, kept));
    bad[0] = '1';
    bad[1] = '2';
    bad[2] = '5'; // an offset of +13
    CHECK(!parsePattern(bad, kept));
    bad[1] = '1';
    bad[3] = '5'; // an octave of +3
    CHECK(!parsePattern(bad, kept));
    bad[3] = '2';
    bad[4] = '0';
    bad[5] = '0';
    bad[6] = '4'; // a gate of 4 %
    CHECK(!parsePattern(bad, kept));
    bad[6] = '5';
    CHECK(parsePattern(bad, kept));
    bad[7] = '4'; // more than slide and accent
    CHECK(!parsePattern(bad, kept));
    bad[7] = '3';
    CHECK(parsePattern(bad, kept));
    CHECK(kept.steps[0].slide && kept.steps[0].accent);
    bad[kPatternTextLength] = '1';
    CHECK(!parsePattern(bad, kept));
    bad[kPatternTextLength] = 0;
    bad[9] = 'x';
    CHECK(!parsePattern(bad, kept));

    for (const Step& step : pattern.steps)
        CHECK(unpackStep(packStep(step)) == step);
    CHECK(unpackStep(packStep({true, 40, -9, 300})) == (Step{true, 12, -2, 100}));
    CHECK(unpackStep(0xffffffffu).gate == 100);

    // The steps after the length of the pattern stay.
    Pattern turned = pattern;
    rotatePattern(turned, 4, true);
    CHECK(turned.steps[1] == pattern.steps[0]);
    CHECK(turned.steps[0] == pattern.steps[3]);
    CHECK(turned.steps[15] == pattern.steps[15]);
    rotatePattern(turned, 4, false);
    CHECK(turned == pattern);
    rotatePattern(turned, 16, false);
    CHECK(turned.steps[15] == pattern.steps[0]);
    CHECK(turned.steps[14] == pattern.steps[15]);

    for (const Step& step : emptyPattern().steps)
        CHECK(!step.on);
    return test::result("pattern");
}
