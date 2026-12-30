// Tarpit, worked out from Sunn's drawing of the Model T: what it passes against its whole circuit solved as one
// (SOURCES.md, Tarpit in volts), and where its tubes rest against the chart on that drawing.
#include "dsp/Level.h"
#include "dsp/PowerSection.h"
#include "dsp/Triode.h"
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

using namespace openrig;
using namespace openrig::test;

namespace {

// Tarpit's power stage with Presence at 10 and a 1 kHz sine of this peak on the inverter's grid: volts rms at
// the 4 ohm load, and where the supply settles.
struct Driven
{
    double rms, supply;
};
Driven driven(double peak)
{
    dsp::PowerSection power;
    power.prepare(dsp::solved(ampNamed("amp.tarpit").power), 192000.0);
    power.setPresence(1.0);
    constexpr int second = 192000;
    double sum = 0.0, supply = 0.0;
    for (int i = 0; i < 2 * second; ++i)
    {
        const double y =
            power.process(static_cast<float>(peak * std::sin(2.0 * std::numbers::pi * 1000.0 * i / second)));
        if (i >= second)
        {
            sum += y * y;
            supply += power.supplyVolts();
        }
    }
    return {std::sqrt(sum / second), supply / second};
}

} // namespace

TEST_CASE("Tarpit passes what its whole circuit does", "[amps][circuit][tarpit]")
{
    // The drawing solved as one circuit into 4 ohms, the lead in both channels: dB at the speaker for a volt
    // at the sockets, by where the two volumes, Bass, Mid Range, Treble, the Master and Presence stand.
    struct Row
    {
        float brite, normal, bass, mid, treble, master, presence;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, {55.3, 54.6, 52.1, 48.9, 50.1, 54.6, 57.0, 56.5}},
        {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 10.0f, {55.2, 54.4, 51.5, 48.1, 51.1, 59.5, 67.4, 72.8}},
        {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 5.0f, {55.2, 54.4, 51.6, 48.4, 51.9, 59.2, 63.6, 63.7}},
        {10.0f, 0.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, {62.3, 61.2, 58.3, 56.9, 63.2, 72.1, 80.7, 87.3}},
        {5.0f, 0.0f, 0.0f, 5.0f, 5.0f, 10.0f, 0.0f, {41.0, 42.8, 44.4, 46.4, 51.1, 55.1, 57.2, 56.5}},
        {5.0f, 0.0f, 10.0f, 5.0f, 5.0f, 10.0f, 0.0f, {55.8, 54.9, 52.1, 48.7, 50.0, 54.6, 57.0, 56.5}},
        {5.0f, 0.0f, 5.0f, 0.0f, 5.0f, 10.0f, 0.0f, {55.3, 54.8, 52.4, 47.1, 42.0, 51.4, 54.9, 54.7}},
        {5.0f, 0.0f, 5.0f, 10.0f, 5.0f, 10.0f, 0.0f, {55.3, 54.6, 52.5, 51.0, 53.1, 56.4, 58.2, 57.5}},
        {5.0f, 0.0f, 5.0f, 5.0f, 0.0f, 10.0f, 0.0f, {56.3, 55.7, 53.5, 50.9, 49.5, 49.8, 49.8, 48.3}},
        {5.0f, 0.0f, 5.0f, 5.0f, 10.0f, 10.0f, 0.0f, {54.4, 53.6, 50.8, 47.1, 52.2, 58.2, 61.3, 61.1}},
        {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 0.0f, {49.2, 48.5, 46.0, 42.7, 44.0, 48.5, 50.9, 50.3}},
        {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 2.0f, 0.0f, {41.3, 40.6, 38.1, 34.9, 36.1, 40.6, 43.0, 42.5}},
        {2.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, {48.1, 47.4, 44.9, 41.7, 43.0, 47.7, 50.4, 50.5}},
        {8.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, {59.9, 59.2, 56.7, 53.5, 54.8, 59.5, 62.1, 62.1}},
        {0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, {55.3, 54.5, 51.7, 47.6, 45.0, 44.7, 41.8, 36.9}},
        {5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 10.0f, 0.0f, {63.5, 62.7, 60.0, 56.2, 55.7, 58.9, 60.6, 59.7}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < 8; ++i)
        {
            gear::AmpBlock amp(ampNamed("amp.tarpit"));
            set(amp, "gain", row.brite);
            set(amp, "volume2", row.normal);
            set(amp, "bass", row.bass);
            set(amp, "middle", row.mid);
            set(amp, "treble", row.treble);
            set(amp, "master", row.master);
            set(amp, "presence", row.presence);
            Runner r(amp);
            constexpr float level = 0.00002f;
            auto x = sine(hz[i], level, 1.5);
            r.run(x);
            const double out = toneBetween(x, 0, hz[i], 0.75, 1.5),
                         in = toneBetween(sine(hz[i], level, 1.5), 0, hz[i], 0.75, 1.5);
            const double db = dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
            INFO("brite " << row.brite << " normal " << row.normal << " bass " << row.bass << " mid " << row.mid
                          << " treble " << row.treble << " master " << row.master << " presence " << row.presence
                          << " at " << hz[i] << " Hz");
            CHECK(db == Catch::Approx(row.db[i]).margin(1.0));
        }
}

TEST_CASE("Tarpit's tubes rest where Sunn's chart has them", "[amps][circuit][tarpit]")
{
    // The chart on drawing D-1029, no signal: 519 V on the output transformer's centre, 419 V on the
    // inverter's resistors, 351 V on the first tubes'; 227 V and 1.71 V on the first tube, 203 V and 1.3 V on
    // the second, 205 V on the follower's cathode, 38 V on the inverter's; -53 V on the 6550s' grids, 507 V
    // on their plates and 504 V on their screens.
    const auto& tarpit = ampNamed("amp.tarpit");
    CHECK(tarpit.power.supplyVolts == 519.0);
    CHECK(tarpit.power.inverterSupplyVolts == 419.0);
    CHECK(tarpit.power.biasVolts == -53.0);
    const dsp::TriodeStage first(tarpit.preamp[0].valve), second(tarpit.preamp[1].valve);
    CHECK(tarpit.preamp[0].valve.supplyVolts == 351.0);
    CHECK(first.idlePlateVolts == Catch::Approx(227.0).epsilon(0.02));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.71).epsilon(0.03));
    CHECK(second.idlePlateVolts == Catch::Approx(203.0).epsilon(0.03));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.3).epsilon(0.05));
    CHECK(second.idleFollowerVolts == Catch::Approx(205.0).epsilon(0.04));
    const auto power = dsp::solved(tarpit.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(38.0).epsilon(0.03));
    // A side's two tubes through half the primary; each plate through its own 47 ohms, each screen through
    // its 1.5k from the tap.
    const auto& p = tarpit.power;
    const double screen = power->idleScreenAmps / 4.0;
    const double side = (power->idleAmps - (1.0 - p.screenTap) * power->idleScreenAmps) / 2.0;
    const double plate = side / 2.0 - p.screenTap * screen;
    const double lostInHalf = p.primaryWindingOhms / 2.0 * side;
    CHECK(p.supplyVolts - lostInHalf - p.plateLeadOhms * plate == Catch::Approx(507.0).epsilon(0.015));
    CHECK(p.supplyVolts - p.screenTap * lostInHalf - p.screenOhms * screen == Catch::Approx(504.0).epsilon(0.015));
}

TEST_CASE("Tarpit's supply falls as Sunn's does at full output", "[amps][circuit][tarpit]")
{
    // The same drawing at 24.5 V rms across 4 ohms (150 W), 1 kHz, every control at 10: the 519 V is down to
    // 481 V. How much the supply gives way per amp isn't printed; it is set so the model lands there.
    double low = 5.0, high = 40.0;
    for (int i = 0; i < 12; ++i)
    {
        const double peak = 0.5 * (low + high);
        (driven(peak).rms < 24.5 ? low : high) = peak;
    }
    const Driven full = driven(0.5 * (low + high));
    REQUIRE(full.rms == Catch::Approx(24.5).margin(0.1));
    CHECK(full.supply == Catch::Approx(481.0).epsilon(0.01));
    // And it has more to give past that: the output still rises.
    CHECK(driven(40.0).rms > 26.0);
}

TEST_CASE("Tarpit flat out stays whole", "[amps][circuit][tarpit]")
{
    // Everything at 10 and a hot pickup. Sunn prints no distortion figure, so this holds only that every
    // sample is finite and the level is one a player would hear and a speaker survive.
    gear::AmpBlock amp(ampNamed("amp.tarpit"));
    for (const char* knob : {"gain", "volume2", "bass", "middle", "treble", "master", "presence"})
        set(amp, knob, 10.0f);
    Runner r(amp);
    auto x = sine(82.4, 0.25f, 1.0);
    r.run(x);
    float peak = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
    {
        REQUIRE(std::isfinite(x.getSample(0, i)));
        peak = std::max(peak, std::abs(x.getSample(0, i)));
    }
    CHECK(peak > 0.05f);
    CHECK(peak < 2.0f);
}
