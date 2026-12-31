// Dustbowl against its maker's sheet solved as one circuit outside the app.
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

constexpr float quiet = 0.0005f;

struct Knobs
{
    float volume = 5.0f, tone = 5.0f;
};

// Volts at the speaker for a volt at the socket, in dB, for a note of `level` of full scale: 2.2 mV at the
// socket unless given, quiet enough that halving it moves nothing and loud enough to stand clear of the rounding
// of a float with Volume at 2 and Tone at 0, where a tenth of it read 0.2 dB high at 8 kHz.
double throughDb(double hz, const Knobs& k, float level = quiet, const gear::AmpModel* model = nullptr,
                 double sampleRate = 48000.0)
{
    gear::AmpBlock amp(model != nullptr ? *model : ampNamed("amp.dustbowl"));
    set(amp, "gain", k.volume);
    set(amp, "treble", k.tone);
    Runner r(amp, sampleRate);
    auto x = sine(hz, level, 1.5, sampleRate);
    REQUIRE(r.run(x) == 0); // nothing is allocated while it plays
    const double out = toneBetween(x, 0, hz, 0.75, 1.5, sampleRate),
                 in = toneBetween(sine(hz, level, 1.5, sampleRate), 0, hz, 0.75, 1.5, sampleRate);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

// Volts at the speaker for a volt behind what feeds the first power tube, in dB, for a 1 kHz sine of this peak.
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

// The power stage on supplies that do not move, as the circuit solved outside has them in its held runs.
dsp::PowerParts onHeldSupplies(dsp::PowerParts parts)
{
    parts.supplyOhms = 0.01;
    parts.screenFeedOhms = 0.0;
    return parts;
}

} // namespace

TEST_CASE("Dustbowl passes what its whole circuit does", "[amps][circuit][dustbowl]")
{
    // The maker's sheet solved as one circuit outside the app, from the REGULAR socket to 8 ohms on the
    // transformer, the other channel's volume shut: dB at the speaker for a volt at the socket, knob numbers
    // through the amp's own taper table. The app was within 0.15 dB of every figure up to 1 kHz when this was
    // written and within 0.47 dB above (the furthest: 4 kHz with Volume at 2 and Tone at 0). What is left up
    // there is the first tube's grid, whose loss to its own capacitance moves with what hangs on its plate and
    // is one figure here, solved with Volume at 5 (SOURCES.md).
    constexpr std::array hz{60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    struct Row
    {
        const char* name;
        Knobs knobs;
        std::array<double, 8> db;
    };
    const Row rows[] = {
        {"Volume 5, Tone 5", {}, {28.31, 30.12, 29.95, 28.36, 28.96, 32.65, 35.52, 34.78}},
        {"Tone 0", {.tone = 0.0f}, {28.36, 30.23, 30.14, 28.07, 25.34, 24.43, 22.39, 18.07}},
        {"Tone 2", {.tone = 2.0f}, {28.35, 30.20, 30.05, 27.94, 25.39, 25.25, 25.35, 24.98}},
        {"Tone 8", {.tone = 8.0f}, {28.51, 30.63, 31.61, 32.33, 35.72, 39.45, 40.26, 36.91}},
        {"Tone 10", {.tone = 10.0f}, {28.60, 30.86, 32.22, 33.40, 36.96, 40.39, 40.68, 37.04}},
        {"Volume 2", {.volume = 2.0f}, {13.47, 15.30, 15.23, 13.89, 14.99, 19.10, 22.35, 21.86}},
        {"Volume 7", {.volume = 7.0f}, {37.85, 39.75, 39.43, 37.33, 36.57, 39.28, 41.60, 40.58}},
        {"Volume 10", {.volume = 10.0f}, {44.60, 47.35, 47.84, 45.86, 43.65, 44.22, 44.92, 43.17}},
        {"Volume 10, Tone 0",
         {.volume = 10.0f, .tone = 0.0f},
         {44.60, 47.39, 47.91, 45.42, 39.87, 35.85, 31.67, 26.41}},
        {"Volume 10, Tone 10",
         {.volume = 10.0f, .tone = 10.0f},
         {45.09, 48.43, 50.53, 51.28, 51.94, 52.11, 50.07, 45.37}},
        {"Volume 2, Tone 10",
         {.volume = 2.0f, .tone = 10.0f},
         {13.74, 15.98, 17.37, 18.72, 22.77, 26.73, 27.52, 24.14}},
        {"Volume 2, Tone 0", {.volume = 2.0f, .tone = 0.0f}, {13.52, 15.41, 15.45, 13.68, 11.48, 10.99, 9.31, 5.20}},
        {"Volume 8, Tone 7", {.volume = 8.0f, .tone = 7.0f}, {40.92, 43.20, 43.78, 43.44, 44.42, 46.53, 46.92, 43.59}},
        {"Volume 3, Tone 9", {.volume = 3.0f, .tone = 9.0f}, {21.75, 23.99, 25.34, 26.56, 30.33, 34.14, 34.86, 31.45}},
    };
    for (const auto& row : rows)
        for (std::size_t i = 0; i < hz.size(); ++i)
        {
            INFO(row.name << ", " << hz[i] << " Hz");
            CHECK(throughDb(hz[i], row.knobs) == Catch::Approx(row.db[i]).margin(hz[i] > 1500.0 ? 0.6 : 0.25));
        }
    // The rows are for a vanishing note: half the level reads the same, also where the amp gains the most.
    CHECK(throughDb(1000.0, {}, 0.5f * quiet) == Catch::Approx(throughDb(1000.0, {})).margin(0.025));
    const Knobs most{.volume = 10.0f, .tone = 10.0f}, least{.volume = 2.0f, .tone = 0.0f};
    CHECK(throughDb(400.0, most, 0.5f * quiet) == Catch::Approx(throughDb(400.0, most)).margin(0.025));
    CHECK(throughDb(2000.0, most, 0.5f * quiet) == Catch::Approx(throughDb(2000.0, most)).margin(0.06));
    CHECK(throughDb(8000.0, least, 0.5f * quiet) == Catch::Approx(throughDb(8000.0, least)).margin(0.06));
    // Shut, the volume passes nothing a player would hear beside its own setting at 2.
    CHECK(throughDb(1000.0, {.volume = 0.0f}, 0.01f) < 14.99 - 40.0);
}

TEST_CASE("Dustbowl's tubes rest where its circuit solves and near what the service sheet prints",
          "[amps][circuit][dustbowl]")
{
    // The hand-drawn sheet prints no voltage. The maker's service sheet for the two-tone-control version of the
    // same chassis does, and the whole circuit was solved outside the app from the 352 V that sheet prints on the
    // reservoir. Printed there, solved there, and asked of the app here:
    const auto& amp = ampNamed("amp.dustbowl");
    CHECK(amp.power.supplyVolts == 352.0);
    // the small tubes' supply: 290 V printed, 286.5 V solved; the first tube's own node, behind 100K more: 238.0 V
    CHECK(amp.power.inverterSupplyVolts == Catch::Approx(290.0).epsilon(0.02));
    CHECK(amp.preamp[1].valve.supplyVolts == amp.power.inverterSupplyVolts);
    const dsp::TriodeStage first(amp.preamp[0].valve), second(amp.preamp[1].valve);
    CHECK(amp.preamp[0].valve.supplyVolts ==
          Catch::Approx(amp.power.inverterSupplyVolts - 100e3 * first.idleCathodeVolts / 2200.0).margin(0.5));
    // V1 pin 6: 110 V printed, 107.1 V solved; pin 8: 1.2 V printed, 1.066 V solved
    CHECK(first.idlePlateVolts == Catch::Approx(107.1).margin(0.5));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.066).margin(0.01));
    // V2 pin 1: 130 V printed, 133.3 V solved; pin 3: 1.3 V printed, 1.248 V solved
    CHECK(second.idlePlateVolts == Catch::Approx(133.3).margin(0.5));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.248).margin(0.01));
    CHECK(second.idlePlateVolts == Catch::Approx(130.0).epsilon(0.05));
    // V2 pin 8: 2 V printed, 1.696 V solved (pin 6: 170 V printed, 169.1 V solved)
    const auto power = dsp::solved(amp.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(1.696).margin(0.01));
    // The power tubes' cathodes: 23 V printed, 23.20 V solved, 43.5 mA at each plate and 2.90 mA at each screen.
    CHECK(power->cathodeVolts == Catch::Approx(23.20).margin(0.05));
    CHECK(power->cathodeVolts == Catch::Approx(23.0).epsilon(0.02));
    CHECK(power->idleAmps == Catch::Approx(2.0 * (0.0435 + 0.0029)).epsilon(0.01));
    CHECK(power->idleScreenAmps == Catch::Approx(2.0 * 0.0029).epsilon(0.02));
    // The screens' node: 350 V printed, which that sheet's own 1K and currents do not leave; 342.5 V solved.
    CHECK(amp.power.screenDropVolts ==
          Catch::Approx(1000.0 * (power->idleScreenAmps + (352.0 - 9.5 - 286.5) / 15e3)).margin(0.2));
    // What feeds the first power tube is the second tube's plate, as that stage is solved here.
    CHECK(amp.power.inverterSourceOhms == Catch::Approx(second.outputOhms).epsilon(0.01));
}

TEST_CASE("Dustbowl's power tubes rest where their maker's sheet has a pair on a shared resistor",
          "[amps][circuit][dustbowl]")
{
    // The tube maker's sheet, a pair in class AB1 on one cathode resistor: from 300 V on plates and screens
    // and 230 ohms, 80 mA at the plates and 6 mA at the screens (19.8 V across it); from 310 V and 270 ohms,
    // 77 mA and 5 mA (22.1 V). Solved here as that circuit: 19.65 V and 5.37 mA; 21.28 V and 4.95 mA.
    struct Point
    {
        double volts, ohms, plateAmps, screenAmps;
    };
    for (const Point at : {Point{300.0, 230.0, 0.080, 0.006}, Point{310.0, 270.0, 0.077, 0.005}})
    {
        INFO(at.volts);
        auto pair = ampNamed("amp.dustbowl").power;
        pair.supplyVolts = at.volts;
        pair.cathodeOhms = at.ohms;
        pair.screenDropVolts = 0.0;
        pair.primaryWindingOhms = 0.0;
        const auto rest = dsp::solved(pair);
        CHECK(rest->idleAmps - rest->idleScreenAmps == Catch::Approx(at.plateAmps).epsilon(0.05));
        CHECK(rest->idleScreenAmps == Catch::Approx(at.screenAmps).epsilon(0.12));
    }
}

TEST_CASE("Dustbowl's power stage played hard is its circuit solved in time", "[amps][circuit][power][dustbowl]")
{
    // The second tube's two halves' loads, the two power tubes on their shared 250 ohms and 35 uF, the
    // transformer and 8 ohms, solved in time outside the app for a 1 kHz sine behind a plain 59k, which the first
    // half's plate looks like at that pitch, onto the first .01: dB at the speaker over the sine at each peak voltage,
    // with supplies that do not move and with their own (the reservoir through 895 ohms, the screens' capacitor through
    // 1K). The second half is in it, overdriven from the 12K tap as the first power tube's grid is. The app was within
    // 0.03 dB of every row when written.
    struct Row
    {
        double peak, stiff, sagging;
    };
    const Row rows[] = {{0.1, -0.22, -0.22},  {1.0, -0.23, -0.23},   {3.16, -0.29, -0.29},
                        {10.0, -0.92, -0.93}, {17.8, -2.31, -2.39},  {23.0, -3.46, -3.59},
                        {31.6, -5.34, -5.58}, {56.2, -9.95, -10.20}, {100.0, -14.84, -15.14}};
    auto parts = ampNamed("amp.dustbowl").power;
    parts.sourceRiseOhms = parts.sourceRiseFarads = 0.0; // a plain resistor fed that circuit
    for (const auto& row : rows)
    {
        INFO(row.peak);
        CHECK(powerDb(onHeldSupplies(parts), row.peak, 0.6) == Catch::Approx(row.stiff).margin(0.2));
        CHECK(powerDb(parts, row.peak, 2.0) == Catch::Approx(row.sagging).margin(0.2));
    }
}

TEST_CASE("Dustbowl played hard is its whole circuit solved in time", "[amps][circuit][dustbowl]")
{
    // The whole circuit solved in time for a 1 kHz note at the REGULAR socket, Tone at 5, on supplies that do
    // not move and on its own: dB at the speaker over the note, at each level below the 4.36 V peak the app
    // takes as full scale. With Volume at 5 a quiet note's 28.96 dB has lost 1, 3 and 10 dB near -20, -15 and
    // -6; with Volume at 10 its 43.64 dB has lost them near -35, -29 and -21. The app was within 0.21 dB of
    // every row when written (the furthest: Volume 10 at -5 on its own supplies).
    struct Row
    {
        double level, stiff, sagging;
    };
    const Row half[] = {{-70.0, 28.96, 28.96}, {-50.0, 28.96, 28.96}, {-40.0, 28.95, 28.95}, {-30.0, 28.84, 28.84},
                        {-25.0, 28.60, 28.59}, {-20.0, 27.85, 27.82}, {-15.0, 25.84, 25.71}, {-10.0, 22.12, 21.83},
                        {-5.0, 17.40, 17.06},  {0.0, 12.58, 12.10}};
    const Row full[] = {{-70.0, 43.64, 43.64}, {-50.0, 43.61, 43.61}, {-40.0, 43.32, 43.31}, {-35.0, 42.63, 42.60},
                        {-30.0, 40.73, 40.61}, {-25.0, 37.10, 36.82}, {-20.0, 32.36, 32.08}, {-15.0, 27.56, 27.18},
                        {-10.0, 22.63, 22.10}, {-5.0, 17.53, 16.91},  {0.0, 12.54, 11.91}};
    auto held = ampNamed("amp.dustbowl");
    held.power = onHeldSupplies(held.power);
    const auto check = [&](const Row& row, float volume) {
        INFO("Volume " << volume << ", " << row.level);
        const auto share = static_cast<float>(std::pow(10.0, row.level / 20.0));
        CHECK(throughDb(1000.0, {.volume = volume}, share, &held) == Catch::Approx(row.stiff).margin(0.3));
        CHECK(throughDb(1000.0, {.volume = volume}, share) == Catch::Approx(row.sagging).margin(0.3));
    };
    for (const auto& row : half)
        check(row, 5.0f);
    for (const auto& row : full)
        check(row, 10.0f);
}

TEST_CASE("Dustbowl's low E played hard is its whole circuit solved in time", "[amps][circuit][dustbowl]")
{
    // The same at 82.05 Hz (585 samples a cycle here, 2340 in the circuit solved at 192 kHz, read over five
    // whole cycles), where the capacitor into the first power tube and the one under the second tube's cathode
    // both matter. Small, the circuit gives 29.66 and 46.56 dB with Volume at 5 and 10. The app was within
    // 0.14 dB of every row with Volume at 5 when written, and within 0.34 dB with Volume at 10 (the furthest:
    // -15 on held supplies, 0.22 dB under on its own).
    struct Row
    {
        double level, stiff, sagging;
    };
    const Row half[] = {{-50.0, 29.66, 29.66}, {-30.0, 29.52, 29.52}, {-20.0, 28.33, 28.29}, {-15.0, 26.06, 25.90},
                        {-10.0, 22.05, 21.75}, {-5.0, 17.13, 16.86},  {0.0, 11.95, 11.76}};
    const Row full[] = {{-50.0, 46.49, 46.49}, {-30.0, 41.69, 41.46}, {-20.0, 32.20, 31.92}, {-15.0, 27.19, 26.86},
                        {-10.0, 22.14, 21.76}, {-5.0, 17.10, 16.70},  {0.0, 12.07, 11.68}};
    constexpr double lowE = 48000.0 / 585.0;
    auto held = ampNamed("amp.dustbowl");
    held.power = onHeldSupplies(held.power);
    const auto check = [&](const Row& row, float volume) {
        INFO("Volume " << volume << ", " << row.level);
        const auto share = static_cast<float>(std::pow(10.0, row.level / 20.0));
        CHECK(throughDb(lowE, {.volume = volume}, share, &held) == Catch::Approx(row.stiff).margin(0.4));
        CHECK(throughDb(lowE, {.volume = volume}, share) == Catch::Approx(row.sagging).margin(0.4));
    };
    for (const auto& row : half)
        check(row, 5.0f);
    for (const auto& row : full)
        check(row, 10.0f);
}

TEST_CASE("Dustbowl's parts each do what the sheet has them do", "[amps][circuit][dustbowl]")
{
    // Volume: 14.7 dB more at 1 kHz from 5 to 10 in the circuit solved outside, 14.0 dB less from 5 to 2.
    const double noon = throughDb(1000.0, {});
    CHECK(throughDb(1000.0, {.volume = 10.0f}) - noon == Catch::Approx(14.69).margin(0.3));
    CHECK(throughDb(1000.0, {.volume = 2.0f}) - noon == Catch::Approx(-13.97).margin(0.3));
    // Tone: from 0 to 10, 18.3 dB more at 4 kHz and 0.5 dB more at 100 Hz.
    CHECK(throughDb(4000.0, {.tone = 10.0f}) - throughDb(4000.0, {.tone = 0.0f}) == Catch::Approx(18.29).margin(0.5));
    CHECK(throughDb(100.0, {.tone = 10.0f}) - throughDb(100.0, {.tone = 0.0f}) == Catch::Approx(0.63).margin(0.3));
    // The .0005 from the Volume's top to its wiper, which has no switch: taken out of the circuit solved
    // outside, 4 kHz falls 8.9 dB with Volume at 5, 10.3 dB at 2 and 3.6 dB at 8.
    auto without = ampNamed("amp.dustbowl");
    without.brightFarads = 0.0f;
    const auto worth = [&](float volume) {
        return throughDb(4000.0, {.volume = volume}) - throughDb(4000.0, {.volume = volume}, quiet, &without);
    };
    CHECK(worth(5.0f) == Catch::Approx(8.90).margin(0.5));
    CHECK(worth(2.0f) == Catch::Approx(10.27).margin(0.5));
    CHECK(worth(8.0f) == Catch::Approx(3.64).margin(0.5));
}

TEST_CASE("Dustbowl flat out is the same amp at every sample rate", "[amps][dustbowl]")
{
    // A full-scale note with Volume at 10 and Tone at each end stop: sound, and the same sound, at 44.1, 48
    // and 96 kHz, with nothing allocated. The circuit solved in time gives 11.91 dB for the middle of these.
    for (const float tone : {0.0f, 5.0f, 10.0f})
    {
        const double at48 = throughDb(1000.0, {.volume = 10.0f, .tone = tone}, 1.0f);
        INFO("Tone " << tone << ": " << at48);
        CHECK(std::isfinite(at48));
        CHECK(at48 == Catch::Approx(11.91).margin(0.5));
        for (const double rate : {44100.0, 96000.0})
            CHECK(throughDb(1000.0, {.volume = 10.0f, .tone = tone}, 1.0f, nullptr, rate) ==
                  Catch::Approx(at48).margin(0.1));
    }
}
