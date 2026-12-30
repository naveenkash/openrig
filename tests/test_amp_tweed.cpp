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
    const double hz[] = {60.3, 100.3, 200.3, 400.3, 1000.3, 2000.3, 4000.3, 8000.3};
    const Row rows[] = {
        {5.0f, 0.0f, 5.0f, {55.1, 54.4, 48.4, 47.8, 49.6, 51.3, 53.0, 55.4}},
        {5.0f, 0.0f, 0.0f, {55.7, 55.1, 48.4, 45.3, 41.0, 37.0, 32.9, 29.9}},
        {5.0f, 0.0f, 10.0f, {55.6, 57.1, 54.4, 56.7, 61.8, 64.6, 66.8, 69.9}},
        {10.0f, 0.0f, 5.0f, {65.2, 66.6, 63.0, 63.3, 65.1, 66.7, 68.5, 71.5}},
        {5.0f, 5.0f, 5.0f, {61.2, 60.2, 53.3, 51.9, 53.3, 54.8, 56.5, 59.0}},
        {5.0f, 10.0f, 5.0f, {66.0, 67.1, 63.3, 63.5, 65.3, 66.9, 68.7, 71.6}},
        {3.0f, 0.0f, 5.0f, {52.4, 52.0, 46.2, 45.8, 47.7, 49.3, 51.0, 53.5}},
        {7.0f, 0.0f, 7.0f, {57.9, 58.2, 54.4, 55.9, 59.0, 60.8, 62.2, 63.7}},
        {0.0f, 5.0f, 5.0f, {54.7, 53.5, 46.1, 43.6, 44.1, 45.5, 47.1, 49.6}},
        {0.0f, 7.0f, 5.0f, {58.1, 57.2, 49.8, 47.4, 48.0, 49.3, 51.0, 53.5}},
        {0.0f, 7.0f, 10.0f, {58.7, 59.9, 56.2, 56.3, 55.9, 53.4, 49.9, 47.0}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < std::size(hz); ++i)
        {
            INFO(row.first << " " << row.second << " " << row.tone << " at " << hz[i]);
            CHECK(haystackDb(hz[i], row.first, row.second, row.tone) == Catch::Approx(row.db[i]).margin(1.0));
        }
}

TEST_CASE("Haystack's tubes rest where Fender prints them for its circuit", "[amps][circuit]")
{
    // The 5E3's own sheets print no voltages. Fender's service diagram for its '57 Deluxe, the same circuit
    // built again, prints them at rated line, give or take 20%: +370 V at the rectifier, +320 V on the
    // screens, +250 V on the small tubes' resistors, +21.2 V on the 6V6GTs' shared cathode, +46 V under the
    // splitter. (Its first tube is a 12AX7, which draws less than the drawing's 12AY7.) On 370 V the 5E3
    // drawing solved as one circuit has 326.6 and 237.1 V on those nodes, 115 V and 2.0 V on the first tube,
    // 45.7 V under the splitter and 20.5 V on the cathodes, 81.9 mA through their 250 ohms.
    const auto& haystack = ampNamed("amp.haystack");
    CHECK(haystack.power.supplyVolts == 370.0);
    CHECK(haystack.power.supplyVolts - haystack.power.screenDropVolts == Catch::Approx(320.0).epsilon(0.03));
    CHECK(haystack.power.inverterSupplyVolts == Catch::Approx(250.0).epsilon(0.06));
    const dsp::TriodeStage first(haystack.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(115.1).epsilon(0.03));
    CHECK(first.idleCathodeVolts == Catch::Approx(2.0).epsilon(0.05));
    const auto power = dsp::solved(haystack.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(46.0).epsilon(0.03));
    CHECK(power->cathodeVolts == Catch::Approx(21.2).epsilon(0.05));
    CHECK(power->cathodeVolts == Catch::Approx(20.5).epsilon(0.03));
    CHECK(power->idleAmps == Catch::Approx(0.0819).epsilon(0.03));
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
    const double hz[] = {60.3, 100.3, 200.3, 400.3, 1000.3, 2000.3, 4000.3, 8000.3};
    const std::pair<float, std::array<double, 8>> rows[] = {
        {3.0f, {17.6, 20.9, 19.9, 19.1, 19.8, 20.7, 21.6, 22.6}},
        {5.0f, {24.9, 28.2, 27.2, 26.4, 27.1, 28.0, 28.8, 29.8}},
        {7.0f, {36.1, 39.4, 38.4, 37.5, 38.2, 39.1, 39.7, 40.4}},
        {10.0f, {44.7, 48.0, 47.0, 46.2, 46.9, 47.8, 48.7, 49.7}},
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

TEST_CASE("Hearthlight's tubes rest where Fender prints them for its circuit", "[amps][circuit]")
{
    // The 5F2-A's own sheets print no voltages. Fender's Harvard 6G10 schematic is the same circuit part for
    // part and prints them, give or take 20%: +360 V at the rectifier, +320 V on the screen, +280 V on the
    // triodes' resistors, +190 V and +1.4 V on each triode, +350 V on the 6V6GT's plate and +20 V on its
    // cathode. On 360 V the whole circuit has 316.7 and 274.2 V on those two nodes and 178.8, 1.43, 176.5,
    // 1.37 and 19.4 V on the tubes.
    const auto& hearth = ampNamed("amp.hearthlight");
    CHECK(hearth.onePower.supplyVolts == 360.0);
    CHECK(hearth.onePower.supplyVolts - hearth.onePower.screenDropVolts == Catch::Approx(320.0).epsilon(0.02));
    CHECK(hearth.onePower.driverSupplyVolts == Catch::Approx(280.0).epsilon(0.03));
    const dsp::TriodeStage first(hearth.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(190.0).epsilon(0.08));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.4).epsilon(0.05));
    CHECK(first.idlePlateVolts == Catch::Approx(178.8).epsilon(0.03));
    const dsp::SingleEndedSolved power(hearth.onePower);
    CHECK(power.driverPlateVolts == Catch::Approx(190.0).epsilon(0.08));
    CHECK(power.driverCathodeVolts == Catch::Approx(1.4).epsilon(0.05));
    CHECK(power.cathodeVolts == Catch::Approx(20.0).epsilon(0.05));
    CHECK(power.cathodeVolts == Catch::Approx(19.4).epsilon(0.03));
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
    const double hz[] = {60.3, 100.3, 200.3, 400.3, 1000.3, 2000.3, 4000.3, 8000.3};
    const Row rows[] = {
        {5.0f, 5.0f, {43.3, 47.0, 46.7, 46.8, 48.3, 49.4, 50.2, 50.9}},
        {5.0f, 0.0f, {42.9, 46.3, 45.6, 44.8, 43.6, 40.5, 36.0, 31.0}},
        {5.0f, 10.0f, {43.9, 47.5, 46.9, 46.8, 49.6, 52.0, 53.5, 54.7}},
        {2.0f, 5.0f, {35.4, 39.3, 39.7, 40.7, 43.3, 44.6, 45.5, 46.4}},
        {2.0f, 10.0f, {35.9, 39.6, 39.5, 40.6, 45.9, 49.8, 52.2, 53.8}},
        {8.0f, 0.0f, {47.0, 50.2, 49.2, 48.0, 46.5, 43.4, 38.9, 34.0}},
        {10.0f, 5.0f, {49.3, 53.0, 52.3, 51.5, 52.3, 53.2, 54.1, 55.1}},
        {10.0f, 0.0f, {48.9, 52.2, 51.0, 49.7, 48.2, 45.1, 40.7, 36.1}},
        {1.0f, 10.0f, {29.9, 33.7, 33.7, 35.2, 41.4, 46.5, 50.1, 52.3}},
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
