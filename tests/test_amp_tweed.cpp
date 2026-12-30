// The small tweed combos, worked out from their drawings: what each passes against its whole circuit solved
// as one (SOURCES.md says with what), and where its tubes rest.
#include "dsp/Level.h"
#include "dsp/PowerSection.h"
#include "dsp/SingleEnded.h"
#include "dsp/Triode.h"
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <utility>

using namespace openrig;
using namespace openrig::test;

namespace {

// An amp's volts at the speaker for a volt at the socket, in dB, once `turn` has set its knobs.
template <typename Turn> double throughDb(const char* type, double hz, Turn&& turn)
{
    gear::AmpBlock amp(ampNamed(type));
    turn(amp);
    Runner r(amp);
    constexpr float level = 0.0005f;
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

// Haystack's, the lead in both channels.
double haystackDb(double hz, float first, float second, float tone)
{
    return throughDb("amp.haystack", hz, [&](gear::AmpBlock& amp) {
        set(amp, "gain", first);
        set(amp, "volume2", second);
        set(amp, "treble", tone);
    });
}

} // namespace

TEST_CASE("Haystack passes what its whole circuit does", "[amps][circuit]")
{
    // The 5E3 drawing solved as one circuit into its twelve: dB at the speaker for a volt in the sockets, by
    // where the first volume, the second and the Tone stand. Either volume loads the other and the Tone
    // both, so every row is a different network.
    struct Row
    {
        float first, second, tone;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {5.0f, 0.0f, 5.0f, {54.9, 54.3, 48.2, 47.7, 49.5, 51.1, 52.8, 55.3}},
        {5.0f, 0.0f, 0.0f, {55.5, 55.0, 48.3, 45.2, 40.9, 36.8, 32.7, 29.7}},
        {5.0f, 0.0f, 10.0f, {55.5, 57.0, 54.2, 56.6, 61.6, 64.4, 66.7, 69.7}},
        {10.0f, 0.0f, 5.0f, {65.0, 66.5, 62.9, 63.1, 65.0, 66.6, 68.4, 71.3}},
        {5.0f, 5.0f, 5.0f, {61.1, 60.0, 53.1, 51.7, 53.1, 54.7, 56.3, 58.8}},
        {5.0f, 10.0f, 5.0f, {65.8, 67.0, 63.2, 63.3, 65.2, 66.7, 68.6, 71.5}},
        {3.0f, 0.0f, 5.0f, {52.2, 51.9, 46.1, 45.7, 47.5, 49.2, 50.9, 53.3}},
        {7.0f, 0.0f, 7.0f, {57.7, 58.0, 54.3, 55.8, 58.9, 60.7, 62.1, 63.6}},
        {0.0f, 5.0f, 5.0f, {54.6, 53.4, 45.9, 43.5, 44.0, 45.3, 46.9, 49.4}},
        {0.0f, 7.0f, 5.0f, {58.0, 57.0, 49.7, 47.3, 47.8, 49.2, 50.8, 53.3}},
        {0.0f, 7.0f, 10.0f, {58.5, 59.7, 56.1, 56.2, 55.8, 53.3, 49.7, 46.9}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < std::size(hz); ++i)
        {
            INFO(row.first << " " << row.second << " " << row.tone << " at " << hz[i]);
            CHECK(haystackDb(hz[i], row.first, row.second, row.tone) == Catch::Approx(row.db[i]).margin(1.0));
        }
}

TEST_CASE("Haystack's tubes rest where its whole circuit puts them", "[amps][circuit]")
{
    // The same circuit at rest, on the supply a 5Y3GT gives from the replacement transformer's published
    // windings: 124 V and 2.1 V on the first tube, 48.8 V under the splitter, 22.2 V on the 6V6GTs' shared
    // cathode with 88.8 mA through its 250 ohms. Fender's drawing prints no voltages to hold these to.
    const auto& haystack = ampNamed("amp.haystack");
    const dsp::TriodeStage first(haystack.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(124.3).epsilon(0.03));
    CHECK(first.idleCathodeVolts == Catch::Approx(2.1).epsilon(0.05));
    const auto power = dsp::solved(haystack.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(48.8).epsilon(0.03));
    CHECK(power->cathodeVolts == Catch::Approx(22.2).epsilon(0.03));
    CHECK(power->idleAmps == Catch::Approx(0.0888).epsilon(0.03));
    CHECK(power->cathodeVolts + power->parts.supplyVolts == Catch::Approx(haystack.power.supplyVolts));
}

TEST_CASE("Haystack flat out stays whole, and gives way as a tweed does", "[amps][circuit]")
{
    // Everything at 10 and a hot pickup: every tube past its swing, the rectifier sagging, the 6V6GTs'
    // cathodes riding up. Nothing published says how far, so this holds only that it stays in one piece.
    gear::AmpBlock amp(ampNamed("amp.haystack"));
    for (const char* knob : {"gain", "volume2", "treble"})
        set(amp, knob, 10.0f);
    Runner r(amp);
    auto x = sine(196.0, 0.25f, 1.0);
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

TEST_CASE("Little Ember passes what its whole circuit does", "[amps][circuit]")
{
    // The 5F1 drawing solved as one circuit into its eight: dB at the speaker for a volt in the socket, by
    // where the volume stands. The speaker's own impedance shows because only 4 dB of feedback holds it down.
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const std::pair<float, std::array<double, 8>> rows[] = {
        {3.0f, {17.3, 20.6, 19.6, 18.8, 19.5, 20.4, 21.3, 22.3}},
        {5.0f, {24.6, 27.9, 26.9, 26.1, 26.8, 27.7, 28.5, 29.5}},
        {7.0f, {35.8, 39.1, 38.1, 37.2, 37.9, 38.8, 39.4, 40.1}},
        {10.0f, {44.4, 47.7, 46.7, 45.9, 46.6, 47.5, 48.4, 49.4}},
    };
    for (const auto& [volume, db] : rows)
        for (std::size_t i = 0; i < std::size(hz); ++i)
        {
            INFO(volume << " at " << hz[i]);
            const double got =
                throughDb("amp.littleember", hz[i], [&](gear::AmpBlock& amp) { set(amp, "gain", volume); });
            CHECK(got == Catch::Approx(db[i]).margin(1.0));
        }
}

TEST_CASE("Little Ember's tubes rest where its drawing prints", "[amps][circuit]")
{
    // Fender's 5F1 layout, give or take 20%: +150 V and +1.5 V on each triode, +18 V on the 6V6GT's cathode,
    // from +340 V at the rectifier, +295 V on the screen and +250 V on the triodes' resistors. On 340 V the
    // whole circuit has 299 and 259 V on those two and 168, 1.36, 166, 1.30 and 18.2 V on the tubes.
    const auto& ember = ampNamed("amp.littleember");
    CHECK(ember.onePower.supplyVolts == 340.0);
    CHECK(ember.onePower.supplyVolts - ember.onePower.screenDropVolts == Catch::Approx(295.0).epsilon(0.2));
    CHECK(ember.onePower.driverSupplyVolts == Catch::Approx(250.0).epsilon(0.2));
    const dsp::TriodeStage first(ember.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(150.0).epsilon(0.2));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.5).epsilon(0.2));
    CHECK(first.idlePlateVolts == Catch::Approx(168.1).epsilon(0.03));
    const dsp::SingleEndedSolved power(ember.onePower);
    CHECK(power.driverPlateVolts == Catch::Approx(150.0).epsilon(0.2));
    CHECK(power.driverCathodeVolts == Catch::Approx(1.5).epsilon(0.2));
    CHECK(power.cathodeVolts == Catch::Approx(18.0).epsilon(0.2));
    CHECK(power.cathodeVolts == Catch::Approx(18.2).epsilon(0.03));
}

TEST_CASE("Hearthlight passes what its whole circuit does", "[amps][circuit]")
{
    // The 5F2-A drawing solved as one circuit into its eight: dB at the speaker for a volt in the socket, by
    // where the Volume and the Tone stand. The Tone's 500 pF leads past the volume, so it brightens most
    // with the volume low.
    struct Row
    {
        float volume, tone;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {5.0f, 5.0f, {42.9, 46.6, 46.4, 46.4, 47.9, 49.0, 49.8, 50.6}},
        {5.0f, 0.0f, {42.5, 45.9, 45.2, 44.4, 43.1, 40.1, 35.5, 30.5}},
        {5.0f, 10.0f, {43.5, 47.1, 46.5, 46.4, 49.2, 51.6, 53.1, 54.4}},
        {2.0f, 5.0f, {35.0, 38.9, 39.3, 40.3, 42.9, 44.2, 45.1, 46.0}},
        {2.0f, 10.0f, {35.5, 39.2, 39.1, 40.2, 45.5, 49.4, 51.8, 53.4}},
        {8.0f, 0.0f, {46.5, 49.8, 48.8, 47.6, 46.0, 42.9, 38.4, 33.5}},
        {10.0f, 5.0f, {48.9, 52.6, 51.9, 51.1, 51.9, 52.8, 53.7, 54.7}},
        {10.0f, 0.0f, {48.5, 51.8, 50.6, 49.3, 47.7, 44.7, 40.3, 35.6}},
        {1.0f, 10.0f, {29.5, 33.3, 33.3, 34.8, 41.0, 46.2, 49.7, 51.9}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < std::size(hz); ++i)
        {
            INFO(row.volume << " " << row.tone << " at " << hz[i]);
            const double got = throughDb("amp.hearthlight", hz[i], [&](gear::AmpBlock& amp) {
                set(amp, "gain", row.volume);
                set(amp, "treble", row.tone);
            });
            CHECK(got == Catch::Approx(row.db[i]).margin(1.0));
        }
}
