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
        {5.0f, 0.0f, 5.0f, {54.8, 54.1, 48.1, 47.5, 49.3, 51.0, 52.7, 55.1}},
        {5.0f, 0.0f, 0.0f, {55.4, 54.8, 48.1, 45.0, 40.7, 36.7, 32.6, 29.6}},
        {5.0f, 0.0f, 10.0f, {55.3, 56.8, 54.1, 56.4, 61.5, 64.3, 66.5, 69.6}},
        {10.0f, 0.0f, 5.0f, {64.9, 66.3, 62.7, 63.0, 64.8, 66.4, 68.2, 71.2}},
        {5.0f, 5.0f, 5.0f, {60.9, 59.9, 53.0, 51.6, 53.0, 54.5, 56.2, 58.7}},
        {5.0f, 10.0f, 5.0f, {65.7, 66.8, 63.0, 63.2, 65.0, 66.6, 68.4, 71.3}},
        {3.0f, 0.0f, 5.0f, {52.1, 51.7, 45.9, 45.5, 47.4, 49.0, 50.7, 53.2}},
        {7.0f, 0.0f, 7.0f, {57.6, 57.9, 54.1, 55.6, 58.7, 60.5, 61.9, 63.4}},
        {0.0f, 5.0f, 5.0f, {54.4, 53.2, 45.8, 43.3, 43.8, 45.2, 46.8, 49.3}},
        {0.0f, 7.0f, 5.0f, {57.8, 56.9, 49.5, 47.1, 47.7, 49.0, 50.7, 53.2}},
        {0.0f, 7.0f, 10.0f, {58.4, 59.6, 55.9, 56.0, 55.6, 53.1, 49.6, 46.7}},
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
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {5.0f, 5.0f, {43.0, 46.7, 46.4, 46.5, 48.0, 49.1, 49.9, 50.6}},
        {5.0f, 0.0f, {42.6, 46.0, 45.3, 44.5, 43.3, 40.2, 35.7, 30.7}},
        {5.0f, 10.0f, {43.6, 47.2, 46.6, 46.5, 49.3, 51.7, 53.2, 54.4}},
        {2.0f, 5.0f, {35.1, 39.0, 39.4, 40.4, 43.0, 44.3, 45.2, 46.1}},
        {2.0f, 10.0f, {35.6, 39.3, 39.2, 40.3, 45.6, 49.5, 51.9, 53.5}},
        {8.0f, 0.0f, {46.7, 49.9, 48.9, 47.7, 46.2, 43.1, 38.6, 33.7}},
        {10.0f, 5.0f, {49.0, 52.7, 52.0, 51.2, 52.0, 52.9, 53.8, 54.8}},
        {10.0f, 0.0f, {48.6, 51.9, 50.7, 49.4, 47.9, 44.8, 40.4, 35.8}},
        {1.0f, 10.0f, {29.6, 33.4, 33.4, 34.9, 41.1, 46.2, 49.8, 52.0}},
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
