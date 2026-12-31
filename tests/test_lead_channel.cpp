// The lead channel's clipper and feedback stage (dsp/LeadChannel.h) on their own.
#include "dsp/Diode.h"
#include "dsp/LeadChannel.h"
#include "support/AllocationGuard.h"
#include "support/AmpFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

using namespace openrig;
using namespace openrig::test;

namespace {

dsp::StageAtRest front(const dsp::TriodeStageParts& valve)
{
    const dsp::TriodeStage stage(valve);
    return dsp::StageAtRest::from(
        valve, stage.gain * (valve.loadOhms + stage.outputOhms) / valve.loadOhms, stage.outputOhms);
}

} // namespace

TEST_CASE("The diodes follow their makers' sheets", "[dsp][lead]")
{
    // The rectifier is its maker's own model of the part (IS 1.43733e-8, N 1.80829, RS 0.0414712), which
    // stands at 0.886 V at 1 A; the maker's sheet gives 1.1 V there as the most a part may have.
    CHECK(dsp::oneN4007.volts(1.0) == Catch::Approx(0.886).margin(0.002));
    CHECK(dsp::oneN4007.volts(1.0) < 1.1);
    CHECK(dsp::oneN4007.pairAmps(0.3) == Catch::Approx(-dsp::oneN4007.pairAmps(-0.3)));
    CHECK(dsp::oneN4007.pairAmps(0.414) == Catch::Approx(1.0e-4).epsilon(0.02));
    // The red lamp: points of the sheet's curve of current against volts (its Fig. 4), read from the drawing's
    // own path. The law is within 3 mV of each up to 21 mA.
    const std::pair<double, double> sheet[] = {{0.105e-3, 1.568}, {1.052e-3, 1.664},  {2.115e-3, 1.696},
                                               {5.303e-3, 1.768}, {10.665e-3, 1.856}, {21.187e-3, 2.000}};
    for (const auto& [amps, volts] : sheet)
    {
        INFO(amps);
        CHECK(dsp::redLamp.volts(amps) == Catch::Approx(volts).margin(0.004));
    }
}

TEST_CASE("A lead channel clips where its lamps and diodes do, and asks for no memory", "[dsp][lead]")
{
    const auto& amp = ampNamed("amp.redline");
    const auto circuit = dsp::solved(amp.lead);
    // Up, a lamp and two diodes are in the way; down, a lamp and one. At 0.1 mA the lamp has 1.567 V across
    // it and each diode 0.414 V.
    CHECK(circuit->clip.at(1.567 + 2.0 * 0.414).amps == Catch::Approx(1.0e-4).epsilon(0.03));
    CHECK(circuit->clip.at(-1.567 - 0.414).amps == Catch::Approx(-1.0e-4).epsilon(0.03));
    CHECK(std::abs(circuit->clip.at(1.0).amps) < 1.0e-9);
    dsp::LeadChannel channel;
    constexpr double rate = 192000.0;
    channel.prepare(circuit, rate);
    const auto stage = front(amp.preamp[1].valve);
    channel.set(stage, 1.0);
    const auto played = [&](double peak) {
        channel.reset();
        float top = 0.0f, bottom = 0.0f;
        bool whole = true;
        const AllocationGuard guard;
        for (int i = 0; i < 38400; ++i)
        {
            const float y =
                channel.process(static_cast<float>(peak * std::sin(2.0 * std::numbers::pi * 500.0 * i / rate)));
            whole = whole && std::isfinite(y);
            if (i > 19200)
            {
                top = std::max(top, y);
                bottom = std::min(bottom, y);
            }
        }
        CHECK(guard.allocations() == 0);
        CHECK(whole);
        return top - bottom;
    };
    // A small note comes through in proportion; a hundred times more comes out only a few times bigger, and
    // ten times more again changes it little: the lamps hold the point they hang on.
    const double quiet = played(0.1), twice = played(0.2), loud = played(100.0), louder = played(1000.0);
    CHECK(twice / quiet == Catch::Approx(2.0).epsilon(0.01));
    CHECK(quiet > 1.0e-4);
    CHECK(loud < 100.0 * quiet);
    CHECK(louder / loud < 1.6);
    CHECK(louder > loud * 0.9);
}

TEST_CASE("The Lead Master shuts the channel and opens it", "[dsp][lead]")
{
    const auto& amp = ampNamed("amp.redline");
    dsp::LeadChannel channel;
    channel.prepare(dsp::solved(amp.lead), 192000.0);
    const auto stage = front(amp.preamp[1].valve);
    const auto level = [&](double volume) {
        channel.set(stage, volume);
        channel.reset();
        double sum = 0.0;
        for (int i = 0; i < 38400; ++i)
        {
            const double y =
                channel.process(static_cast<float>(0.1 * std::sin(2.0 * std::numbers::pi * 500.0 * i / 192000.0)));
            if (i > 19200)
                sum += y * y;
        }
        return std::sqrt(sum / 19200.0);
    };
    const double shut = level(0.0), half = level(0.5), open = level(1.0);
    CHECK(shut < half * 1.0e-3);
    CHECK(half > 1.0e-5);
    // The sheet solved as one circuit has 7.0 dB between 5 and 10 at 1 kHz and 7.3 dB at 400 Hz.
    CHECK(20.0 * std::log10(open / half) == Catch::Approx(7.2).margin(0.5));
}
