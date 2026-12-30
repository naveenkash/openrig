// Chimewood against its maker's two sheets solved as one circuit outside the app.
#include "dsp/Level.h"
#include "dsp/PowerSection.h"
#include "dsp/Triode.h"
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>

using namespace openrig;
using namespace openrig::test;

namespace {

struct Knobs
{
    float volume = 5.0f, normal = 0.0f, treble = 5.0f, bass = 5.0f, cut = 0.0f;
};

// Volts at the speaker for a volt at the socket, in dB, for a note of `level` of full scale: 0.22 mV at the
// socket unless given, quiet enough that halving it moves nothing.
double throughDb(double hz, const Knobs& k, float level = 0.00005f, const gear::AmpModel* model = nullptr)
{
    gear::AmpBlock amp(model != nullptr ? *model : ampNamed("amp.chimewood"));
    set(amp, "gain", k.volume);
    set(amp, "volume2", k.normal);
    set(amp, "volume3", 0.0f);
    set(amp, "treble", k.treble);
    set(amp, "bass", k.bass);
    set(amp, "cut", k.cut);
    Runner r(amp);
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

// Volts at the speaker for a volt behind what feeds the inverter's grid, in dB, for a 1 kHz sine of this peak.
double powerDb(const dsp::PowerParts& parts, double peak, double seconds)
{
    constexpr double rate = 192000.0, hz = 1000.0;
    dsp::PowerSection power;
    power.prepare(dsp::solved(parts), rate);
    const int length = static_cast<int>(seconds * rate), from = length - static_cast<int>(0.02 * rate);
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

TEST_CASE("Chimewood passes what its whole circuit does", "[amps][circuit][chimewood]")
{
    // The maker's two sheets solved as one circuit outside the app, from a socket to 16 ohms on the transformer:
    // dB at the speaker for a volt at the socket, the Brilliant volume and both tone knobs at 5 unless the row
    // says, the Normal volume at 0 and Cut at 0, knob numbers through the amp's own taper table. The app was
    // within 0.6 dB of every figure when this was written (the furthest: 8 kHz with Treble at 10).
    constexpr std::array hz{60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    struct Row
    {
        const char* name;
        Knobs knobs;
        std::array<double, 8> db;
    };
    const Row rows[] = {
        {"every knob at 5", {}, {52.8, 56.8, 60.2, 61.2, 60.5, 61.9, 64.0, 64.5}},
        {"Treble 0", {.treble = 0.0f}, {54.4, 58.4, 62.0, 63.3, 62.6, 62.0, 61.7, 61.0}},
        {"Treble 10", {.treble = 10.0f}, {44.9, 48.6, 51.3, 51.1, 59.5, 66.9, 72.6, 76.3}},
        {"Bass 0", {.bass = 0.0f}, {40.2, 45.0, 50.4, 55.1, 59.6, 62.2, 64.2, 64.6}},
        {"Bass 10", {.bass = 10.0f}, {58.1, 60.5, 61.5, 60.1, 52.6, 50.5, 57.2, 58.8}},
        {"Cut 10", {.cut = 10.0f}, {53.1, 57.3, 60.8, 60.6, 55.3, 51.3, 47.7, 42.4}},
        {"Volume 2", {.volume = 2.0f}, {37.2, 41.2, 44.6, 45.6, 45.0, 46.4, 48.7, 49.6}},
        {"Volume 7", {.volume = 7.0f}, {64.0, 67.9, 71.3, 72.3, 71.4, 72.6, 74.1, 72.9}},
        {"Volume 10", {.volume = 10.0f}, {72.6, 76.5, 79.7, 80.2, 78.7, 79.7, 81.7, 81.9}},
    };
    for (const auto& row : rows)
        for (std::size_t i = 0; i < hz.size(); ++i)
        {
            INFO(row.name << ", " << hz[i] << " Hz");
            CHECK(throughDb(hz[i], row.knobs) == Catch::Approx(row.db[i]).margin(0.7));
        }
    // The rows are for a vanishing note: half the level reads the same.
    CHECK(throughDb(1000.0, {}, 0.000025f) == Catch::Approx(throughDb(1000.0, {})).margin(0.07));
    // Shut, the volume passes nothing a player would hear beside its own setting at 2.
    CHECK(throughDb(1000.0, {.volume = 0.0f}) < 45.0 - 40.0);
    // Cut half way is between its end stops (its law between them is on no sheet).
    const double half = throughDb(4000.0, {.cut = 5.0f});
    CHECK(half < 64.0 - 1.0);
    CHECK(half > 47.7 + 1.0);
}

TEST_CASE("Chimewood's Normal channel beside the Brilliant one is what the circuit makes of both",
          "[amps][circuit][chimewood]")
{
    // The same solve with the lead in both channels at once, as the app has it: the Normal channel reaches the
    // phase inverter one tube sooner, so upside down, and takes from the Brilliant one where they are alike.
    // Within 0.9 dB when written (4 kHz with Normal at 10, where the two nearly cancel).
    constexpr std::array hz{60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    constexpr std::array both5{57.0, 58.0, 59.3, 59.4, 58.3, 60.3, 62.9, 63.6},
        both10{73.0, 72.4, 70.4, 68.5, 68.1, 67.5, 65.4, 64.1};
    for (std::size_t i = 0; i < hz.size(); ++i)
    {
        INFO(hz[i]);
        CHECK(throughDb(hz[i], {.normal = 5.0f}) == Catch::Approx(both5[i]).margin(1.0));
        CHECK(throughDb(hz[i], {.normal = 10.0f}) == Catch::Approx(both10[i]).margin(1.0));
    }
}

TEST_CASE("Chimewood's tubes rest where its sheets print them", "[amps][circuit][chimewood]")
{
    const auto& amp = ampNamed("amp.chimewood");
    // The amplifier's sheet: +170 on the first tube's plate, +1.6 on its cathode.
    const dsp::TriodeStage first(amp.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(170.0).epsilon(0.05));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.6).epsilon(0.05));
    // The Top Boost unit's sheet: +180 on the plate and on the follower's cathode, within 5%. Its +1.65 on the
    // 1.5k is 1.1 mA; the tube as its data sheet has it passes 0.93 mA there, 1.40 V, and the rest of what the
    // 100k drops is the follower's grid current. Held to what was solved, 15% under the print: SOURCES.md.
    const dsp::TriodeStage boost(amp.preamp[1].valve);
    CHECK(boost.idlePlateVolts == Catch::Approx(180.0).epsilon(0.05));
    CHECK(boost.idleFollowerVolts == Catch::Approx(180.0).epsilon(0.05));
    CHECK(boost.idleCathodeVolts == Catch::Approx(1.40).margin(0.05));
    // The power tubes: "quiescent 10V" on the 50 ohms they share.
    const auto power = dsp::solved(amp.power);
    CHECK(power->cathodeVolts == Catch::Approx(10.0).epsilon(0.05));
    // The pair's tail: the sheet prints 55 V at the top of the 47k; the cathodes are 1.2k above that, 61.6 V
    // here, which puts 60.1 V on the 47k, 9% over the print.
    CHECK(power->inverterCathodeVolts * 47.0 / 48.2 == Catch::Approx(55.0).epsilon(0.10));
}

TEST_CASE("Chimewood's power stage played hard is its circuit solved in time", "[amps][circuit][power][chimewood]")
{
    // The phase inverter, the four power tubes on their shared cathode resistor, the transformer and 16 ohms,
    // solved in time outside the app for a 1 kHz sine behind the 148k that feeds the inverter: dB at the speaker
    // over the sine at each peak voltage, with a supply that does not move and with its own (the reservoir fed
    // through 245 ohms, the screens' capacitor through the choke). The app was within 0.1 dB of each when
    // written; 0.2 is the margin the other amps' rows of this kind have.
    struct Row
    {
        double peak, stiff, sagging;
    };
    const Row rows[] = {{0.0316, 41.95, 41.95}, {0.178, 40.95, 40.95}, {0.316, 39.25, 39.20}, {0.562, 36.09, 35.91},
                        {1.0, 31.46, 31.27},    {3.16, 21.75, 21.48},  {7.5, 14.37, 13.95}};
    const auto parts = ampNamed("amp.chimewood").power;
    auto stiff = parts;
    stiff.supplyOhms = 0.01;
    stiff.screenFeedOhms = 0.0;
    for (const auto& row : rows)
    {
        INFO(row.peak);
        CHECK(powerDb(stiff, row.peak, 0.6) == Catch::Approx(row.stiff).margin(0.2));
        CHECK(powerDb(parts, row.peak, 1.5) == Catch::Approx(row.sagging).margin(0.2));
    }
}

TEST_CASE("Chimewood played hard is its whole circuit solved in time", "[amps][circuit][chimewood]")
{
    // The whole circuit solved in time for a 1 kHz note at the socket, the Brilliant volume and tone knobs at 5,
    // on a supply that does not move: dB at the speaker over the note, at each level below the 4.36 V peak the
    // app takes as full scale. A quiet note's 60.5 dB has lost 1, 3 and 10 dB at -46.6, -40.9 and -31.9. The
    // app was within 0.1 dB of each row when written. At full scale the solve left 565 of its 115,200 steps
    // short of its tolerance, so that row is the least sure.
    auto stiff = ampNamed("amp.chimewood");
    stiff.power.supplyOhms = 0.01;
    stiff.power.screenFeedOhms = 0.0;
    const std::pair<double, double> rows[] = {
        {-60.0, 60.49}, {-50.0, 60.06}, {-45.0, 59.16}, {-40.0, 57.08}, {-35.0, 53.45},
        {-30.0, 48.70}, {-20.0, 39.06}, {-15.0, 34.12}, {0.0, 19.15}};
    for (const auto& [level, db] : rows)
    {
        INFO(level);
        const auto share = static_cast<float>(std::pow(10.0, level / 20.0));
        CHECK(throughDb(1000.0, {}, share, &stiff) == Catch::Approx(db).margin(0.2));
    }
    // With the volume at 10 the first two tubes are overdriven as well: the app was within 0.25 dB when written.
    const std::pair<double, double> flatOut[] = {
        {-70.0, 78.33}, {-60.0, 76.14}, {-50.0, 68.63}, {-40.0, 58.94}, {-35.0, 53.83}};
    for (const auto& [level, db] : flatOut)
    {
        INFO("Volume 10, " << level);
        const auto share = static_cast<float>(std::pow(10.0, level / 20.0));
        CHECK(throughDb(1000.0, {.volume = 10.0f}, share, &stiff) == Catch::Approx(db).margin(0.3));
    }
}
