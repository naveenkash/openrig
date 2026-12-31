// A power section whose splitter has the stage in front straight on its grid.
#include "dsp/PowerSection.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {

float PowerSection::processDirect(float volts) noexcept
{
    // The speaker's voltage comes back onto the stage's cathode at once, so what comes out depends on what is
    // taken to come out. Two looks find it: one where the last two samples point, one where that look and how
    // the last sample's two differed point.
    speakerHeld = speaker.held();
    const float expected = 2.0f * heard - heardBefore;
    const Step one = past(direct.look(volts, expected),
                          {2.0f * sides.amps - before.amps, 2.0f * sides.otherAmps - before.otherAmps,
                           2.0f * sides.across - before.across},
                          1);
    const float guess = expected + (one.speaker - expected) / (1.0f - loop);
    const float moved = (guess - one.speaker) / perAmp;
    const Step two =
        past(direct.look(volts, guess),
             {one.sides.amps + 0.5f * moved, one.sides.otherAmps - 0.5f * moved, one.sides.across + seenOhms * moved},
             PowerSolved::passes);
    if (std::abs(guess - expected) > 1.0e-4f)
        loop = std::clamp((two.speaker - one.speaker) / (guess - expected), -1.0e3f, 0.0f);
    heardBefore = heard;
    heard = guess + (two.speaker - guess) / (1.0f - loop);
    direct.keep();
    before = sides;
    sides = two.sides;
    settle(two);
    return heard;
}

} // namespace openrig::dsp
