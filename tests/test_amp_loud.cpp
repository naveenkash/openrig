// A drawn power stage played loud, against its circuit solved in time outside the app.
#include "dsp/PowerSection.h"
#include "support/AmpFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>
#include <numbers>
#include <utility>

using namespace openrig;
using namespace openrig::test;

namespace {

// Volts at the speaker for a volt on the far end of what feeds the inverter's grid, in dB, for a 2 kHz sine
// of this peak with Presence at 10.
double gainDb(const dsp::PowerParts& parts, double peak)
{
    constexpr double rate = 192000.0, hz = 2000.0;
    dsp::PowerSection power;
    power.prepare(dsp::solved(parts), rate);
    power.setPresence(1.0);
    const int length = static_cast<int>(0.6 * rate), from = length / 2;
    const double turn = 2.0 * std::numbers::pi * hz / rate;
    std::complex<double> sum = 0.0;
    for (int i = 0; i < length; ++i)
    {
        const double out = power.process(static_cast<float>(peak * std::sin(turn * i)));
        if (i >= from)
            sum += out * std::polar(1.0, -turn * i);
    }
    return 20.0 * std::log10(2.0 * std::abs(sum) / (length - from) / peak);
}

} // namespace

TEST_CASE("Foxglove's power stage gains more as it is played harder, as its circuit does", "[amps][circuit][power]")
{
    // The back half of the 1970 drawing solved in time with a 491 V supply that does not sag and the screens
    // on 488 V: with Presence at 10 nothing is fed back at 2 kHz, and the EL34s, biased cool, pass more for
    // each volt the further they are swung. dB over a 10 mV note (26.61 dB) at each peak voltage in; the app
    // with the same stiff supply was within 0.1 dB of each when this was written.
    auto parts = ampNamed("amp.foxglove").power;
    parts.speaker = {};
    const double quiet = gainDb(parts, 0.01);
    CHECK(quiet == Catch::Approx(26.61).margin(0.2));
    auto stiff = parts;
    stiff.supplyOhms = 0.01;
    stiff.screenFeedOhms = 0.0;
    const std::pair<double, double> more[] = {{0.5, 0.51}, {1.0, 1.49}, {1.5, 2.30}, {2.0, 2.71}};
    for (const auto& [peak, db] : more)
    {
        INFO(peak);
        CHECK(gainDb(stiff, peak) - quiet == Catch::Approx(db).margin(0.2));
        // Its own supply sags as it is driven, which takes some of that back, but not all of it.
        CHECK(gainDb(parts, peak) - quiet < gainDb(stiff, peak) - quiet);
        CHECK(gainDb(parts, peak) - quiet > 0.0);
    }
}
