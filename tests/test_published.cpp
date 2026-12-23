// Gear held to published measurements of the real thing. SOURCES.md has where
// each number comes from.
#include "dsp/CabSynth.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/stomps/Stomps.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using namespace openrig::gear;
using namespace openrig::test;

TEST_CASE("The compressor holds loud notes level, and catches a pick as fast as the real one", "[stomps][published]")
{
    auto steadyDb = [](float in, float sustain) {
        CompressorBlock c;
        c.params().set("sustain", sustain);
        Runner r(c);
        auto x = sine(440.0, in, 1.0);
        r.run(x);
        return rmsDb(x, 0, 0.6, 1.0);
    };
    CHECK(steadyDb(0.5f, 10.0f) - steadyDb(0.05f, 10.0f) < 1.5f); // 20 dB in
    // Below the threshold it is a plain gain, 25 dB higher with Sustain up.
    CHECK(steadyDb(0.001f, 10.0f) - steadyDb(0.001f, 0.0f) == Catch::Approx(25.0f).margin(1.0f));

    // 20 dB up at once: a spike, within a tenth of its level by 5 to 10 ms.
    CompressorBlock c;
    c.params().set("sustain", 10.0f);
    Runner r(c);
    auto quiet = sine(1000.0, 0.02f, 1.0), loud = sine(1000.0, 0.2f, 0.5);
    r.run(quiet);
    r.run(loud);
    const float held = loud.getMagnitude(0, 19200, 4800);
    CHECK(loud.getMagnitude(0, 0, 96) > 1.8f * held);
    CHECK(loud.getMagnitude(0, 0, 4800) < 2.6f * held);
    CHECK(loud.getMagnitude(0, 480, 96) < 1.12f * held);
}

TEST_CASE("The wah is sharp and high-peaked at the heel, broad at the toe", "[stomps][published]")
{
    // How much louder the peak is than a tone at 1.5 times its frequency.
    auto sharpness = [](float pedal) {
        const double hz = WahBlock::frequencyFor(pedal * 0.01f);
        auto level = [&](double freq) {
            WahBlock wah;
            wah.params().set("pedal", pedal);
            Runner r(wah);
            auto x = sine(freq, 0.1f, 0.6);
            r.run(x);
            return rmsDb(x, 0, 0.3, 0.6);
        };
        return level(hz) - level(hz * 1.5);
    };
    const float heel = sharpness(0.0f), toe = sharpness(100.0f);
    CHECK(heel > 14.0f); // Q near 9
    CHECK(toe < 9.0f);   // Q near 2
    CHECK(toe > 2.0f);
}

TEST_CASE("The bass 8x10 reaches as low as its data sheet says", "[cab][published]")
{
    for (const auto& c : builtInCabs())
    {
        if (std::string_view(c.type) != "cab.bass810")
            continue;
        dsp::CabDesign flat = c.design; // the box alone, without the cone's own colour
        flat.midDipDb = flat.presenceDb = flat.rippleDb = flat.valleyDb = 0.0;
        const auto at = [&](double hz) {
            dsp::MicSetup mic;
            // The microphone's own lows, taken out by a box that reaches everything.
            dsp::CabDesign bottomless = flat;
            bottomless.resonanceHz = 1.0;
            return dsp::cabMagnitudeDb(flat, mic, hz) - dsp::cabMagnitudeDb(bottomless, mic, hz);
        };
        CHECK(at(58.0) - at(400.0) == Catch::Approx(-3.0).margin(0.7));
        CHECK(at(40.0) - at(400.0) == Catch::Approx(-10.0).margin(0.7));
    }
}
