#include "dsp/ToneStack.h"
#include "dsp/Triode.h"
#include "gear/amps/AmpBlock.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>

using namespace openrig;

namespace {

// The first tube of an AB763 Deluxe Reverb's Vibrato channel, as Porchlight has it.
const dsp::TriodeStageParts firstTube{&dsp::twelveAX7, 273.0, 100e3, 1500.0, true, 102e3, 34e3};

// How much quieter a sine of `volts` comes out than a very small one would, in dB.
double squeezed(const dsp::TriodeStage& stage, double volts)
{
    const auto note = [&](double peak) {
        double sum = 0.0;
        constexpr int n = 4096;
        for (int i = 0; i < n; ++i)
        {
            const double turn = 2.0 * std::numbers::pi * i / n;
            sum += stage.swing.at(static_cast<float>(peak * std::sin(turn))) * std::sin(turn);
        }
        return std::abs(sum) * 2.0 / n / peak;
    };
    return 20.0 * std::log10(note(volts) / note(0.003));
}

} // namespace

TEST_CASE("A tube stage rests at the voltages its drawing prints", "[triode]")
{
    // The AB763 drawing prints +170 V on this plate and +1.3 V on its cathode, and says within 20%. Its
    // supply is the +325 V the drawing prints one resistor up, less what six such triodes draw through 10k.
    const dsp::TriodeStage stage(firstTube);
    CHECK(stage.idlePlateVolts == Catch::Approx(170.0).epsilon(0.2));
    CHECK(stage.idleCathodeVolts == Catch::Approx(1.3).epsilon(0.2));
    // Fender's service manual for the reissue prints 37 mV on this grid and 1.6 V on this plate: 43 times.
    CHECK(-stage.gain == Catch::Approx(43.0).epsilon(0.15));
    CHECK(stage.outputOhms == Catch::Approx(38e3).margin(8e3));
}

TEST_CASE("A tube stage is silent at rest, even-handed when quiet and runs out of swing when loud", "[triode]")
{
    const dsp::TriodeStage stage(firstTube);
    CHECK(stage.swing.at(0.0f) == 0.0f);
    CHECK(stage.swing.at(0.01f) == Catch::Approx(stage.gain * 0.01).epsilon(0.02));
    CHECK(stage.swing.at(-0.01f) == Catch::Approx(-stage.gain * 0.01).epsilon(0.02));
    // The plate can rise to its supply and no further, and fall until the valve is fully on.
    CHECK(stage.swing.at(-50.0f) == Catch::Approx(stage.swing.at(-20.0f)).margin(1.0));
    CHECK(stage.swing.at(-50.0f) < 273.0 - stage.idlePlateVolts);
    CHECK(stage.swing.at(-50.0f) > 40.0);
    CHECK(stage.swing.at(50.0f) > -stage.idlePlateVolts);
    CHECK(stage.swing.at(50.0f) < -100.0);
    test::AllocationGuard guard;
    float sum = 0.0f;
    for (int i = -100; i <= 100; ++i)
        sum += stage.swing.at(static_cast<float>(i) * 0.1f);
    CHECK(guard.allocations() == 0);
    CHECK(std::isfinite(sum));
}

TEST_CASE("A stage with the tube's other half following it hands on the cathode, from far fewer ohms", "[triode]")
{
    // The 5F6-A's second tube: 100k on the plate, 820 ohms under the cathode with no capacitor, and the
    // plate wired to the grid of the other half, which has 100k under its own cathode.
    const dsp::TriodeStageParts plain{&dsp::twelveAX7, 325.0, 100e3, 820.0, false, 0.0, 150e3};
    dsp::TriodeStageParts followed = plain;
    followed.followerOhms = 100e3;
    const dsp::TriodeStage alone(plain), both(followed);
    // The follower's grid takes nothing at rest, so the first half sits where it did, and the cathode under
    // the second sits a little above the plate that leads it.
    CHECK(both.idlePlateVolts == Catch::Approx(alone.idlePlateVolts).margin(0.5));
    CHECK(both.idleFollowerVolts > both.idlePlateVolts);
    CHECK(both.idleFollowerVolts < both.idlePlateVolts + 2.0);
    // It passes nearly all of the plate's swing, and looks like hundreds of ohms where the plate was tens of
    // thousands.
    CHECK(both.gain / alone.gain > 0.95);
    CHECK(both.gain / alone.gain < 1.0);
    CHECK(alone.outputOhms > 30e3);
    CHECK(both.outputOhms > 300.0);
    CHECK(both.outputOhms < 1000.0);
    CHECK(both.swing.at(0.0f) == 0.0f);
    // Downwards it follows the plate. Upwards the follower runs out of tube before the plate runs out of
    // supply, and its grid's current then holds the plate back.
    CHECK(both.swing.at(4.0f) == Catch::Approx(alone.swing.at(4.0f)).epsilon(0.08));
    CHECK(alone.swing.at(-30.0f) > 135.0f);
    CHECK(both.swing.at(-30.0f) > 60.0f);
    CHECK(both.swing.at(-30.0f) < alone.swing.at(-30.0f) - 15.0f);
}

TEST_CASE("The first tube clips, and no sooner than a real amp's capture does", "[triode]")
{
    // A capture of a real Deluxe Reverb reissue set clean, which states its input level, loses 0.7, 3.3 and
    // 8.2 dB of a 0.8, 1.6 and 3 V note, alike at 220 Hz and 1 kHz. That is the whole amp, so its first tube
    // loses no more than that; how much less isn't known (SOURCES.md, Porchlight).
    const dsp::TriodeStage stage(firstTube);
    CHECK(squeezed(stage, 0.2) == Catch::Approx(0.0).margin(0.1));
    CHECK(squeezed(stage, 0.8) > -0.7 - 0.2);
    CHECK(squeezed(stage, 1.6) > -3.3 - 0.2);
    CHECK(squeezed(stage, 3.0) > -8.2 - 0.2);
    CHECK(squeezed(stage, 3.0) < -3.0);
}

TEST_CASE("A volume pot follows its maker's curve", "[triode][amps]")
{
    CHECK(gear::potTaper(0.0f) == 0.0f);
    CHECK(gear::potTaper(0.14f) == 0.0f);
    CHECK(gear::potTaper(0.5f) == Catch::Approx(0.102));
    CHECK(gear::potTaper(0.8f) == Catch::Approx(0.569));
    CHECK(gear::potTaper(1.0f) == 1.0f);
    // The 30% taper of the reverb amps' volume and treble, and the 15% one.
    CHECK(gear::potTaper(0.5f, gear::Taper::audio30) == Catch::Approx(0.3));
    CHECK(gear::potTaper(0.3f, gear::Taper::audio30) == Catch::Approx(0.133));
    CHECK(gear::potTaper(0.7f, gear::Taper::audio30) == Catch::Approx(0.55));
    CHECK(gear::potTaper(0.5f, gear::Taper::audio15) == Catch::Approx(0.15));
    for (float turned = 0.0f; turned < 1.0f; turned += 0.01f)
        for (const auto taper : {gear::Taper::audio10, gear::Taper::audio15, gear::Taper::audio30})
            CHECK(gear::potTaper(turned + 0.01f, taper) >= gear::potTaper(turned, taper));
}

TEST_CASE("Amps worked out in volts: what each part does to a small signal", "[.chain]")
{
    for (const auto& model : gear::ampModels())
    {
        if (!model.drawn())
            continue;
        const auto curves = gear::curvesOf(model);
        dsp::ToneStack probe;
        probe.set(model.stack, 192000.0, gear::potTaper(0.5f, model.pots[2]), 0.5, gear::potTaper(0.5f, model.pots[1]));
        const double stack = probe.magnitudeAt(1000.0, 192000.0);
        double chain = stack;
        std::printf("%s: tone controls at noon pass %.3f at 1 kHz;", model.name, stack);
        for (int s = 0; s < model.stages; ++s)
        {
            std::printf(" stage %d x%.1f", s + 1, curves.gain[static_cast<std::size_t>(s)]);
            chain *= std::abs(curves.gain[static_cast<std::size_t>(s)]);
        }
        const auto power = dsp::solved(model.power);
        const double loop = -2.0 * power->inverterGain * power->powerGain * model.power.feedback;
        const double clipAt = -model.power.biasVolts * (1.0 + loop) / -power->inverterGain;
        std::printf(
            "\n  volume at 10: %.0f V at the inverter for 1 V in; the feedback cancels %.2f times over and the "
            "power tubes' grids reach their bias from %.2f V there, so from %.1f mV in at 10 and %.1f mV at 5\n",
            chain, loop, clipAt, 1000.0 * clipAt / chain, 1000.0 * clipAt / (chain * model.volumeShare(0.5f)));
        for (int s = 0; s < model.stages; ++s)
        {
            const auto& c = curves.stage[static_cast<std::size_t>(s)];
            std::printf("  stage %d swings %.0f V up and %.0f V down at most (%.0f and %.0f with 1 V in)\n", s + 1,
                        c.at(-100.0f), c.at(100.0f), c.at(-1.0f), c.at(1.0f));
        }
    }
}
