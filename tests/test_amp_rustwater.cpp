// Rustwater, worked out from its maker's sheet: what it passes against its whole circuit solved as one
// (SOURCES.md, Rustwater in volts), where its tubes rest, and what it does driven hard.
#include "dsp/Level.h"
#include "dsp/PowerSection.h"
#include "dsp/Triode.h"
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

using namespace openrig;
using namespace openrig::test;

namespace {

struct Knobs
{
    float gain, bass, treble, drive;
    int cut; // the six-way switch, 1 to 6
};

void turn(gear::AmpBlock& amp, const Knobs& k)
{
    set(amp, "gain", k.gain);
    set(amp, "bass", k.bass);
    set(amp, "treble", k.treble);
    set(amp, "presence", k.drive);
    set(amp, "lowcut", static_cast<float>(k.cut - 1));
}

// dB at the speaker for a volt at the socket. The sine puts `speakerVolts` peak on the speaker where the amp
// passes `expectDb`, kept between 20 uV and 2 mV at the socket: quiet enough to compare with a solve for a
// vanishing signal, and above the few microvolts where a sample this small runs out of steps in the first
// tube's table (under 20 uV the reading climbs 0.2 dB with Gain at 10).
double passes(const Knobs& k, double hz, double expectDb, double speakerVolts = 2.0)
{
    gear::AmpBlock amp(ampNamed("amp.rustwater"));
    turn(amp, k);
    Runner r(amp);
    const double volts = std::clamp(speakerVolts / std::pow(10.0, expectDb / 20.0), 2.0e-5, 2.0e-3);
    const auto level = static_cast<float>(volts / dsp::fullScaleVolts);
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

} // namespace

TEST_CASE("Rustwater passes what its whole circuit does", "[amps][circuit][rustwater]")
{
    // The sheet solved as one circuit into 16 ohms, the lead in Hi, the small tubes' supplies at the printed
    // 370 and 330 V: dB at the speaker for a volt at the socket, by where Gain, Hz, Khz and H.F. Drive stand and
    // which step F.A.C. is on. Every knob is here at both end stops and the switch at every step. The margin is
    // half the one the other drawn amps are held to; the largest difference when this was written was under 0.25 dB.
    struct Row
    {
        Knobs knobs;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {{5, 5, 5, 5, 1}, {56.3, 57.7, 59.3, 60.4, 63.7, 67.6, 69.7, 68.2}},
        {{10, 5, 5, 5, 1}, {76.1, 77.4, 78.6, 78.5, 77.6, 77.3, 76.1, 73.0}},
        {{2, 5, 5, 5, 1}, {40.8, 42.2, 43.8, 45.2, 49.1, 53.8, 57.8, 58.7}},
        {{5, 0, 5, 5, 1}, {45.6, 49.0, 53.6, 57.5, 62.8, 67.3, 69.6, 68.2}},
        {{5, 10, 5, 5, 1}, {70.8, 69.3, 65.7, 62.0, 63.3, 67.4, 69.6, 68.2}},
        {{5, 5, 0, 5, 1}, {56.4, 57.9, 59.7, 61.1, 62.9, 63.3, 60.8, 54.3}},
        {{5, 5, 10, 5, 1}, {55.9, 57.4, 59.8, 62.3, 68.8, 76.1, 81.5, 82.3}},
        {{5, 5, 5, 0, 1}, {56.3, 57.7, 59.1, 60.0, 62.1, 65.0, 67.0, 66.1}},
        {{5, 5, 5, 10, 1}, {56.4, 57.8, 59.6, 61.7, 68.4, 76.3, 77.8, 72.9}},
        {{5, 5, 5, 5, 2}, {50.7, 54.8, 58.3, 60.2, 63.6, 67.5, 69.7, 68.1}},
        {{5, 5, 5, 5, 3}, {46.0, 51.1, 56.5, 59.5, 63.5, 67.5, 69.6, 68.1}},
        {{5, 5, 5, 5, 4}, {40.1, 45.7, 52.5, 57.5, 63.0, 67.3, 69.5, 68.1}},
        {{5, 5, 5, 5, 5}, {33.7, 39.4, 46.8, 53.3, 61.3, 66.7, 69.3, 68.0}},
        {{5, 5, 5, 5, 6}, {25.4, 31.2, 38.7, 45.8, 56.2, 63.9, 68.1, 67.5}},
        {{7, 3, 8, 2, 4}, {47.2, 53.7, 62.4, 69.1, 74.4, 76.8, 77.2, 75.0}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < 8; ++i)
        {
            const Knobs& k = row.knobs;
            INFO("gain " << k.gain << " bass " << k.bass << " treble " << k.treble << " drive " << k.drive << " cut "
                         << k.cut << " at " << hz[i] << " Hz");
            CHECK(passes(k, hz[i], row.db[i]) == Catch::Approx(row.db[i]).margin(0.5));
        }
}

TEST_CASE("Rustwater's quiet note is quiet enough to set beside a small-signal solve", "[amps][circuit][rustwater]")
{
    // Halving the note must not move the reading by a tenth of the margin above: at noon, and with Gain and
    // H.F. Drive at 10 where the most comes out.
    const Knobs noon{5.0f, 5.0f, 5.0f, 5.0f, 1}, most{10.0f, 5.0f, 5.0f, 10.0f, 1};
    CHECK(passes(noon, 1000.0, 63.7, 2.0) - passes(noon, 1000.0, 63.7, 1.0) == Catch::Approx(0.0).margin(0.05));
    CHECK(passes(most, 2000.0, 86.0, 2.0) - passes(most, 2000.0, 86.0, 1.0) == Catch::Approx(0.0).margin(0.05));
}

TEST_CASE("Rustwater's tubes rest where its sheet solves to", "[amps][circuit][rustwater]")
{
    // The sheet of 10th Jan 1974 prints 330 V and 370 V on the small tubes' supplies, 480 V on the output
    // transformer's centre, 470 V on the screens' line and -39 V of bias (held in test_amp_drawing.cpp). From
    // those the sheet's parts solve, outside the app, to the figures below. The same sheet prints 170 and 1.4 V
    // on the first tube, which the solve is 3% and 11% from, and 87 V, 0.4 V and 275 V on the driver's plate and
    // cathode and the splitter's plate, which it is 20%, 11% and 9% from (SOURCES.md, Rustwater in volts).
    const auto& amp = ampNamed("amp.rustwater");
    const dsp::TriodeStage first(amp.preamp[0].valve), second(amp.preamp[1].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(174.7).epsilon(0.01));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.553).epsilon(0.01));
    CHECK(second.idlePlateVolts == Catch::Approx(174.8).epsilon(0.01));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.552).epsilon(0.01));
    // What the second plate looks like to the lead after it, and what it gives with that lead hung on it.
    CHECK(second.outputOhms == Catch::Approx(52.8e3).epsilon(0.01));
    CHECK(-second.gain == Catch::Approx(66.51).epsilon(0.01));
    CHECK(dsp::directRestPlate(amp.power) == Catch::Approx(69.2).epsilon(0.01));
    const auto power = dsp::solved(amp.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(71.30).epsilon(0.01));
    // Each EL34 passes 49.5 mA at its plate and 6.96 mA at its screen.
    CHECK(power->idleScreenAmps / 4.0 == Catch::Approx(6.96e-3).epsilon(0.03));
    CHECK((power->idleAmps - power->idleScreenAmps) / 4.0 == Catch::Approx(49.5e-3).epsilon(0.03));
}

namespace {

// Rustwater's back half alone at 192 kHz: a 1 kHz sine of this peak behind what the second half's plate looks
// like, in that plate's place. Volts rms at the 16 ohm load over the last 20 ms of 0.3 s.
double driven(double peak, double drive)
{
    constexpr int rate = 192000, length = rate * 3 / 10, window = rate / 50;
    const auto& amp = ampNamed("amp.rustwater");
    const double plate = dsp::TriodeStage(amp.preamp[1].valve).outputOhms,
                 hung = amp.power.driverLeadOhms + amp.power.driverLeakOhms;
    dsp::PowerSection power;
    power.prepare(dsp::solved(amp.power), rate);
    power.setLead(amp.power.inputFarads, plate);
    power.setDrive(drive);
    power.reset();
    double sum = 0.0;
    for (int i = 0; i < length; ++i)
    {
        // The section takes that plate's swing as it stands with the lead and leak hung on it.
        const double y = power.processDirect(static_cast<float>(
            peak * hung / (hung + plate) * std::sin(2.0 * std::numbers::pi * 1000.0 * (i + 1) / rate)));
        if (i >= length - window)
            sum += y * y;
    }
    return std::sqrt(sum / window);
}

} // namespace

TEST_CASE("Rustwater's power stage driven hard gives what its circuit does", "[amps][circuit][rustwater][power]")
{
    // The back half of the sheet solved in time outside the app (trapezoidal steps at 192 kHz), a 1 kHz sine
    // behind the second half's 52.8k onto the 0.068 uF, the supplies standing still at the printed volts: volts
    // rms at the load, by where H.F. Drive stands and the sine's peak. The amp was within 0.02 dB of every row
    // up to 4 V and within 0.38 dB of the rest; the margin is the one the other drawn amps' power stages are
    // held to.
    struct Row
    {
        double drive, peak, rms;
    };
    const Row rows[] = {
        {0.0, 0.50, 4.206},     {0.0, 2.00, 16.908},   {0.0, 4.00, 33.940},   {0.0, 6.00, 50.815},
        {0.0, 10.00, 59.159},   {0.0, 20.00, 61.734},  {0.0, 100.00, 62.984}, {5.0, 0.50, 5.062},
        {5.0, 2.00, 20.385},    {5.0, 4.00, 40.906},   {5.0, 6.00, 55.856},   {5.0, 10.00, 60.473},
        {5.0, 20.00, 62.091},   {5.0, 100.00, 63.052}, {10.0, 0.50, 8.658},   {10.0, 2.00, 34.986},
        {10.0, 4.00, 58.532},   {10.0, 6.00, 61.145},  {10.0, 10.00, 62.200}, {10.0, 20.00, 62.621},
        {10.0, 100.00, 63.165},
    };
    for (const Row& row : rows)
    {
        INFO("H.F. Drive " << row.drive << ", " << row.peak << " V peak");
        CHECK(20.0 * std::log10(driven(row.peak, row.drive / 10.0) / row.rms) == Catch::Approx(0.0).margin(0.5));
    }
}

TEST_CASE("Rustwater played up to full scale keeps the level its circuit does", "[amps][circuit][rustwater]")
{
    // The whole sheet solved in time, a 1 kHz note at the Hi socket, every knob at 5 and F.A.C. at 1, then
    // Gain at 10: the note's own pitch at the speaker over the note at the socket, in dB, once it has settled,
    // by the note's level against full scale. At 5 it is 63.7 dB quietly, has lost 1 dB by -38 dBFS, 3 dB by
    // -35 and 10 dB by -28, and at full scale 85.4 V peak of that pitch is left. The amp was within 0.25 dB of
    // every row at 5, and at 10 within 0.25 dB down to -20 dBFS and up to 0.6 dB over from -16 dBFS, where both
    // halves of the first tube are far into their grids' current. The margin is the one the other drawn amps
    // are held to.
    struct Row
    {
        double dbfs, db;
    };
    const Row atFive[] = {
        {-80.0, 63.71}, {-60.0, 63.72}, {-50.0, 63.76}, {-44.0, 63.79}, {-40.0, 63.76}, {-36.0, 61.43}, {-32.0, 57.75},
        {-28.0, 53.82}, {-24.0, 49.84}, {-20.0, 45.86}, {-16.0, 41.87}, {-12.0, 37.88}, {-6.0, 31.87},  {0.0, 25.83},
    };
    const Row atTen[] = {
        {-80.0, 77.61}, {-60.0, 77.67}, {-50.0, 75.41}, {-44.0, 69.80}, {-40.0, 65.84}, {-36.0, 61.85}, {-32.0, 57.86},
        {-28.0, 53.87}, {-24.0, 49.86}, {-20.0, 45.76}, {-16.0, 41.60}, {-12.0, 37.46}, {-6.0, 31.44},  {0.0, 25.55},
    };
    const auto played = [](float gain, const Row& row) {
        gear::AmpBlock amp(ampNamed("amp.rustwater"));
        turn(amp, {gain, 5.0f, 5.0f, 5.0f, 1});
        Runner r(amp);
        const auto level = static_cast<float>(std::pow(10.0, row.dbfs / 20.0));
        auto x = sine(1000.0, level, 2.0);
        r.run(x);
        const double out = toneBetween(x, 0, 1000.0, 1.5, 2.0),
                     in = toneBetween(sine(1000.0, level, 2.0), 0, 1000.0, 1.5, 2.0);
        return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
    };
    for (const Row& row : atFive)
    {
        INFO("Gain 5, " << row.dbfs << " dBFS");
        CHECK(played(5.0f, row) == Catch::Approx(row.db).margin(1.0));
    }
    for (const Row& row : atTen)
    {
        INFO("Gain 10, " << row.dbfs << " dBFS");
        CHECK(played(10.0f, row) == Catch::Approx(row.db).margin(1.0));
    }
}

TEST_CASE("Rustwater flat out stays whole at every rate and asks for no memory", "[amps][circuit][rustwater]")
{
    // Everything at 10 and a hot pickup, at the three rates a host is likely to run, with the switch at each
    // end. The sheet prints no distortion figure, so this holds only that every sample is finite, the level
    // is one a player would hear and a speaker survive, and the audio thread allocates nothing.
    const double rate = GENERATE(44100.0, 48000.0, 96000.0);
    const int cut = GENERATE(1, 6);
    gear::AmpBlock amp(ampNamed("amp.rustwater"));
    turn(amp, {10.0f, 10.0f, 10.0f, 10.0f, cut});
    Runner r(amp, rate);
    auto x = sine(82.4, 0.25f, 1.5, rate);
    CHECK(r.run(x) == 0);
    float peak = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
    {
        REQUIRE(std::isfinite(x.getSample(0, i)));
        if (i > x.getNumSamples() / 2)
            peak = std::max(peak, std::abs(x.getSample(0, i)));
    }
    CHECK(peak > 0.05f);
    CHECK(peak < 2.0f);
}

TEST_CASE("Each of Rustwater's controls does what the sheet's part does", "[amps][circuit][rustwater]")
{
    // From the rows above: Hz from 0 to 10 lifts 60 Hz by 25 dB and leaves 8 kHz alone; Khz lifts 8 kHz by
    // 28 dB; H.F. Drive lifts 2 kHz by 11 dB and leaves 60 Hz alone; each step of F.A.C. takes more of 100 Hz.
    const auto at = [](Knobs k, double hz) { return passes(k, hz, 60.0); };
    CHECK(at({5, 10, 5, 5, 1}, 60.0) - at({5, 0, 5, 5, 1}, 60.0) == Catch::Approx(25.2).margin(1.0));
    CHECK(at({5, 5, 10, 5, 1}, 8000.0) - at({5, 5, 0, 5, 1}, 8000.0) == Catch::Approx(28.0).margin(1.0));
    CHECK(at({5, 5, 5, 10, 1}, 2000.0) - at({5, 5, 5, 0, 1}, 2000.0) == Catch::Approx(11.3).margin(1.0));
    double before = at({5, 5, 5, 5, 1}, 100.0);
    for (int cut = 2; cut <= 6; ++cut)
    {
        const double now = at({5, 5, 5, 5, cut}, 100.0);
        INFO("step " << cut);
        CHECK(now < before - 2.5);
        CHECK(now > 20.0);
        before = now;
    }
}
