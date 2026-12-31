// Larkspur against its maker's sheet solved as one circuit outside the app.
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
    float volume = 5.0f, tone = 5.0f;
};

// Volts at the speaker for a volt at the socket, in dB, for a note of `level` of full scale: 0.22 mV at the
// socket unless given, quiet enough that halving it moves nothing.
double throughDb(double hz, const Knobs& k, float level = 0.00005f, const gear::AmpModel* model = nullptr,
                 double sampleRate = 48000.0)
{
    gear::AmpBlock amp(model != nullptr ? *model : ampNamed("amp.larkspur"));
    set(amp, "gain", k.volume);
    set(amp, "treble", k.tone);
    Runner r(amp, sampleRate);
    auto x = sine(hz, level, 1.5, sampleRate);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5, sampleRate),
                 in = toneBetween(sine(hz, level, 1.5, sampleRate), 0, hz, 0.75, 1.5, sampleRate);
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

TEST_CASE("Larkspur passes what its whole circuit does", "[amps][circuit][larkspur]")
{
    // The maker's sheet for the reissue solved as one circuit outside the app, from the first Normal socket to
    // 16 ohms on the transformer: dB at the speaker for a volt at the socket, Volume and Tone at 5 unless the
    // row says, knob numbers through the amp's own taper table. The app was within 0.21 dB of every figure when
    // this was written (the furthest: 100 Hz with Volume at 2 and Tone at 10).
    constexpr std::array hz{60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    struct Row
    {
        const char* name;
        Knobs knobs;
        std::array<double, 8> db;
    };
    const Row rows[] = {
        {"Volume 5, Tone 5", {}, {42.3, 46.2, 48.5, 48.6, 48.2, 48.1, 48.1, 48.1}},
        {"Tone 0", {.tone = 0.0f}, {42.7, 46.8, 49.4, 49.5, 46.1, 41.4, 35.7, 29.7}},
        {"Tone 2", {.tone = 2.0f}, {42.7, 46.7, 49.2, 48.9, 45.3, 42.3, 40.6, 40.0}},
        {"Tone 8", {.tone = 8.0f}, {39.9, 44.5, 48.3, 49.8, 50.4, 50.5, 50.5, 50.5}},
        {"Tone 10", {.tone = 10.0f}, {33.2, 38.5, 44.0, 47.4, 49.1, 49.5, 49.5, 49.5}},
        {"Volume 2", {.volume = 2.0f}, {27.1, 31.0, 33.3, 33.4, 33.0, 32.9, 32.9, 32.9}},
        {"Volume 7", {.volume = 7.0f}, {52.7, 56.7, 59.0, 59.1, 58.8, 58.7, 58.6, 58.4}},
        {"Volume 10", {.volume = 10.0f}, {60.7, 64.9, 67.8, 68.4, 68.2, 68.2, 68.1, 68.1}},
        {"Volume 10, Tone 0", {.volume = 10.0f, .tone = 0.0f}, {61.0, 65.4, 68.7, 69.2, 66.1, 61.4, 55.8, 49.9}},
        {"Volume 10, Tone 10", {.volume = 10.0f, .tone = 10.0f}, {52.7, 58.0, 63.6, 67.2, 69.1, 69.5, 69.6, 69.6}},
        {"Volume 2, Tone 10", {.volume = 2.0f, .tone = 10.0f}, {18.0, 23.3, 28.7, 32.2, 33.9, 34.2, 34.3, 34.3}},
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
    CHECK(throughDb(1000.0, {.volume = 0.0f}) < 33.0 - 40.0);
}

TEST_CASE("Larkspur's supplies stand where the one sheet that prints them has them", "[amps][circuit][larkspur]")
{
    // The hand-drawn sheet of the 1960s amp rings 325 V at the rectifier and 280 V on the small tubes' supply;
    // the maker's sheet for the reissue prints no voltage. From 325 V the reissue's parts solve to 271.7 V
    // there, 3% under the print. The figure it rings at the screens cannot be read from the scan.
    const auto& amp = ampNamed("amp.larkspur");
    CHECK(amp.power.supplyVolts == 325.0);
    CHECK(amp.power.inverterSupplyVolts == Catch::Approx(280.0).epsilon(0.05));
    CHECK(amp.preamp[0].valve.supplyVolts == amp.power.inverterSupplyVolts);
    // The two halves of the first tube on one 100k and one 820 ohms, as the circuit solved outside has them.
    const dsp::TriodeStage first(amp.preamp[0].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(131.79).margin(0.5));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.147).margin(0.01));
    // One half alone would stand some 19 V higher: the idle half is in it.
    auto alone = amp.preamp[0].valve;
    alone.twin = false;
    CHECK(dsp::TriodeStage(alone).idlePlateVolts > first.idlePlateVolts + 15.0);
    // The power tubes' shared cathodes at 9.32 V there, the pair's at 76.86 V (77.4 V here when written).
    const auto power = dsp::solved(amp.power);
    CHECK(power->cathodeVolts == Catch::Approx(9.32).margin(0.1));
    CHECK(power->inverterCathodeVolts == Catch::Approx(76.86).margin(1.0));
}

TEST_CASE("Larkspur's power stage played hard is its circuit solved in time", "[amps][circuit][power][larkspur]")
{
    // The phase inverter, the two power tubes on their shared 91 ohms, the transformer and 16 ohms, solved in
    // time outside the app for a 1 kHz sine behind the 46k that feeds the inverter: dB at the speaker over the
    // sine at each peak voltage, with supplies that do not move and with their own (the reservoir through 377
    // ohms, the screens' capacitor through 1.5k, the small tubes' through 8.2k more). The app was within 0.12 dB
    // of each row up to 3.16 V when written. At 10 V, which the Volume at 10 reaches with a hot pickup, it was
    // 0.43 dB under on held supplies and 0.40 under on its own: not chased, SOURCES.md says so.
    struct Row
    {
        double peak, stiff, sagging;
    };
    const Row rows[] = {{0.0316, 40.49, 40.49}, {0.178, 38.95, 38.94}, {0.316, 36.48, 36.42}, {0.562, 32.34, 32.28},
                        {1.0, 27.34, 27.35},    {3.16, 17.48, 17.48},  {10.0, 7.61, 7.43}};
    const auto parts = ampNamed("amp.larkspur").power;
    auto stiff = parts;
    stiff.supplyOhms = 0.01;
    stiff.screenFeedOhms = 0.0;
    for (const auto& row : rows)
    {
        INFO(row.peak);
        const double margin = row.peak > 5.0 ? 0.6 : 0.2;
        CHECK(powerDb(stiff, row.peak, 0.6) == Catch::Approx(row.stiff).margin(margin));
        CHECK(powerDb(parts, row.peak, 1.5) == Catch::Approx(row.sagging).margin(margin));
    }
}

TEST_CASE("Larkspur played hard is its whole circuit solved in time", "[amps][circuit][larkspur]")
{
    // The whole circuit solved in time for a 1 kHz note at the socket, Volume and Tone at 5, on supplies that
    // do not move: dB at the speaker over the note, at each level below the 4.36 V peak the app takes as full
    // scale. A quiet note's 48.2 dB has lost 1, 3 and 10 dB near -37, -32 and -24. The app was within 0.09 dB
    // of each row when written.
    auto stiff = ampNamed("amp.larkspur");
    stiff.power.supplyOhms = 0.01;
    stiff.power.screenFeedOhms = 0.0;
    const std::pair<double, double> rows[] = {
        {-60.0, 48.24}, {-50.0, 48.18}, {-40.0, 47.65}, {-35.0, 46.48}, {-30.0, 43.85},
        {-25.0, 39.57}, {-20.0, 34.57}, {-10.0, 24.69}, {0.0, 14.94}};
    for (const auto& [level, db] : rows)
    {
        INFO(level);
        const auto share = static_cast<float>(std::pow(10.0, level / 20.0));
        CHECK(throughDb(1000.0, {}, share, &stiff) == Catch::Approx(db).margin(0.2));
    }
    // With the volume at 10 the first tube and the inverter are overdriven as well: within 0.12 dB when written
    // down to -30, and 0.37 dB under at -20, where the inverter's grid has 10 V on it (the row above).
    const std::pair<double, double> flatOut[] = {
        {-70.0, 68.15}, {-60.0, 67.62}, {-50.0, 63.84}, {-40.0, 54.54}, {-30.0, 44.71}, {-20.0, 34.82}};
    for (const auto& [level, db] : flatOut)
    {
        INFO("Volume 10, " << level);
        const auto share = static_cast<float>(std::pow(10.0, level / 20.0));
        CHECK(throughDb(1000.0, {.volume = 10.0f}, share, &stiff) ==
              Catch::Approx(db).margin(level > -25.0 ? 0.6 : 0.3));
    }
}

TEST_CASE("Larkspur flat out is the same amp at every sample rate", "[amps][larkspur]")
{
    // A full-scale note with Volume at 10 and Tone at each end stop: sound, and the same sound, at 44.1, 48
    // and 96 kHz. The circuit solved in time gives 15.06 dB for the middle of these on held supplies.
    for (const float tone : {0.0f, 5.0f, 10.0f})
    {
        const double at48 = throughDb(1000.0, {.volume = 10.0f, .tone = tone}, 1.0f);
        INFO("Tone " << tone << ": " << at48);
        CHECK(std::isfinite(at48));
        CHECK(at48 == Catch::Approx(15.06).margin(1.5));
        for (const double rate : {44100.0, 96000.0})
            CHECK(throughDb(1000.0, {.volume = 10.0f, .tone = tone}, 1.0f, nullptr, rate) ==
                  Catch::Approx(at48).margin(0.3));
    }
}
