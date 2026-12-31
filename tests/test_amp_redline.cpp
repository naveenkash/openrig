// Redline, worked out from its maker's sheet: what it passes against its whole circuit solved as one
// (SOURCES.md, Redline in volts), where its tubes rest, and what it does driven hard.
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

using namespace openrig;
using namespace openrig::test;

namespace {

struct Knobs
{
    float gain, lead, bass, middle, treble, master, presence;
};

void turn(gear::AmpBlock& amp, const Knobs& k)
{
    set(amp, "gain", k.gain);
    set(amp, "leadmaster", k.lead);
    set(amp, "bass", k.bass);
    set(amp, "middle", k.middle);
    set(amp, "treble", k.treble);
    set(amp, "master", k.master);
    set(amp, "presence", k.presence);
}

// dB at the speaker for a volt at the socket, at a level in volts at the socket.
double passesAt(const Knobs& k, double hz, double volts)
{
    gear::AmpBlock amp(ampNamed("amp.redline"));
    turn(amp, k);
    Runner r(amp);
    const auto level = static_cast<float>(volts / dsp::fullScaleVolts);
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

// The same for a note that puts `speakerVolts` peak on the speaker where the amp passes `expectDb`, kept
// between 10 uV and 2 mV at the socket: quiet enough to compare with a solve for a vanishing signal, and above
// the few microvolts where a sample this small runs out of steps in the tubes' tables (at 4 uV the readings
// at Output Master 10 wander by 0.5 dB).
double passes(const Knobs& k, double hz, double expectDb, double speakerVolts = 0.5)
{
    return passesAt(k, hz, std::clamp(speakerVolts / std::pow(10.0, expectDb / 20.0), 1.0e-5, 2.0e-3));
}

const Knobs noon{5, 5, 5, 5, 5, 5, 5};

} // namespace

TEST_CASE("Redline passes what its sheet does, solved as one circuit", "[amps][circuit][redline]")
{
    // The sheet's lead channel solved as one circuit into 16 ohms, the tubes' own capacitances in: dB at the
    // speaker for a volt at the socket, by where Input Gain, Lead Master, Bass, Middle, Treble, Output Master
    // and Presence stand. Every knob is here at both end stops (the three volumes' lower stop is the test
    // after this). The amp was within 0.18 dB of every row but the last, where everything is at 10 and it was
    // within 0.31; the margin is the one the other drawn amps are held to.
    struct Row
    {
        Knobs knobs;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {{5, 5, 5, 5, 5, 5, 5}, {34.6, 40.6, 47.0, 49.7, 51.8, 55.5, 54.9, 50.9}},
        {{10, 5, 5, 5, 5, 5, 5}, {54.2, 59.8, 64.4, 63.5, 59.7, 60.3, 58.0, 53.4}},
        {{5, 10, 5, 5, 5, 5, 5}, {40.1, 46.6, 53.5, 56.5, 58.8, 63.3, 64.0, 61.2}},
        {{5, 5, 0, 5, 5, 5, 5}, {28.3, 35.3, 43.3, 47.2, 50.5, 54.2, 53.6, 49.7}},
        {{5, 5, 10, 5, 5, 5, 5}, {49.5, 52.2, 54.1, 53.6, 53.4, 57.0, 56.2, 52.1}},
        {{5, 5, 5, 0, 5, 5, 5}, {34.7, 40.8, 47.3, 50.0, 45.9, 51.9, 53.2, 50.4}},
        {{5, 5, 5, 10, 5, 5, 5}, {34.0, 39.9, 48.0, 55.4, 61.3, 61.1, 57.0, 50.1}},
        {{5, 5, 5, 5, 0, 5, 5}, {35.5, 41.5, 48.4, 52.6, 53.3, 50.9, 46.2, 38.3}},
        {{5, 5, 5, 5, 10, 5, 5}, {33.8, 39.7, 45.6, 46.5, 55.4, 60.6, 60.4, 56.9}},
        {{5, 5, 5, 5, 5, 10, 5}, {54.3, 60.2, 66.7, 69.5, 71.6, 75.4, 74.7, 70.8}},
        {{5, 5, 5, 5, 5, 5, 0}, {34.7, 40.5, 46.7, 49.3, 51.3, 55.0, 54.4, 50.4}},
        {{5, 5, 5, 5, 5, 5, 10}, {34.4, 40.2, 46.8, 50.6, 54.6, 59.1, 58.5, 54.5}},
        {{2, 5, 5, 5, 5, 5, 5}, {20.9, 26.9, 33.6, 36.7, 39.7, 44.9, 45.9, 43.0}},
        {{8, 5, 5, 5, 5, 5, 5}, {46.2, 51.6, 56.5, 57.1, 56.7, 58.9, 57.4, 53.0}},
        {{5, 2, 5, 5, 5, 5, 5}, {29.0, 34.8, 41.1, 43.9, 45.9, 49.6, 48.7, 44.6}},
        {{7, 3, 8, 2, 6, 4, 9}, {44.1, 46.8, 50.2, 51.2, 48.1, 53.8, 53.7, 50.0}},
        {{10, 10, 10, 10, 10, 10, 10}, {92.3, 95.1, 97.5, 99.7, 101.2, 100.6, 98.3, 92.8}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < row.db.size(); ++i)
        {
            const Knobs& k = row.knobs;
            INFO("gain " << k.gain << " lead " << k.lead << " bass " << k.bass << " middle " << k.middle << " treble "
                         << k.treble << " master " << k.master << " presence " << k.presence << " at " << hz[i]);
            CHECK(passes(k, hz[i], row.db[i]) == Catch::Approx(row.db[i]).margin(0.5));
        }
}

TEST_CASE("Redline between Output Master 5 and 10 is as much quieter as its power stage's leak makes it",
          "[amps][circuit][redline]")
{
    // The power stage takes its splitter's grid leak as it looks with the feedback open, 1.86M; with the
    // feedback closed the sheet solves to 2.9M, and the grid's own capacitance to 30 pF where the amp has 46.
    // The amp is right where the Output Master feeds that grid from 92.5k (at 5) and from 88k (at 10); at 8
    // it feeds it from 272k, and the amp was 0.22 to 0.34 dB under the sheet up to 4 kHz and 0.60 dB under at
    // 8 kHz when this was written. Held to that, so the gap is seen if it grows.
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const std::array<double, 8> sheet{49.0, 55.0, 61.4, 64.1, 66.2, 69.9, 69.1, 64.7};
    for (std::size_t i = 0; i < sheet.size(); ++i)
    {
        INFO(hz[i]);
        const double under = sheet[i] - passes({5, 5, 5, 5, 5, 8, 5}, hz[i], sheet[i]);
        CHECK(under > 0.0);
        CHECK(under < (i == 7 ? 0.75 : 0.5));
    }
}

TEST_CASE("Redline's quiet note is quiet enough to set beside a small-signal solve", "[amps][circuit][redline]")
{
    // Halving the note must not move the reading by a tenth of the margin above: at noon, and with the Output
    // Master at 10.
    const Knobs open{5, 5, 5, 5, 5, 10, 5};
    CHECK(passes(noon, 1000.0, 51.8, 0.5) - passes(noon, 1000.0, 51.8, 0.25) == Catch::Approx(0.0).margin(0.05));
    CHECK(passes(open, 2000.0, 75.4, 0.5) - passes(open, 2000.0, 75.4, 0.25) == Catch::Approx(0.0).margin(0.05));
}

TEST_CASE("Each of Redline's three volumes shuts at 0", "[amps][circuit][redline]")
{
    // A pot at its end stop puts its wiper on ground. At noon a 1 mV note at 1 kHz comes out 51.8 dB up; with
    // any of the three at 0 it must be more than 100 dB under that, and whole.
    for (const Knobs& k : {Knobs{0, 5, 5, 5, 5, 5, 5}, Knobs{5, 0, 5, 5, 5, 5, 5}, Knobs{5, 5, 5, 5, 5, 0, 5}})
    {
        const double db = passesAt(k, 1000.0, 1.0e-3);
        INFO("gain " << k.gain << " lead " << k.lead << " master " << k.master);
        CHECK_FALSE(std::isnan(db));
        CHECK(db < 51.8 - 100.0);
    }
    CHECK(passesAt(noon, 1000.0, 1.0e-3) == Catch::Approx(51.8).margin(0.5));
}

TEST_CASE("Redline's tubes rest where its sheet solves to", "[amps][circuit][redline]")
{
    // The sheet prints no voltages. With the supply that stands in for it (SOURCES.md, Redline in volts) its
    // parts solve, outside the app, to 490.3 V on the reservoir, 411.9, 367.4 and 347.1 V down the row of 10k
    // resistors, and to the plates and cathodes below. That solve lets each grid draw its current through its
    // leak, which puts the first and fourth grids 0.05 V under ground; the amp rests every grid on ground, and
    // its fourth plate is 2.7% under the solve's 109.3 V for it.
    const auto& amp = ampNamed("amp.redline");
    const dsp::TriodeStage first(amp.preamp[0].valve), second(amp.preamp[1].valve), third(amp.lead.valve),
        fourth(amp.preamp[3].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(262.5).epsilon(0.01));
    CHECK(first.idleCathodeVolts == Catch::Approx(2.285).epsilon(0.015));
    CHECK(second.idlePlateVolts == Catch::Approx(228.8).epsilon(0.01));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.775).epsilon(0.01));
    CHECK(third.idlePlateVolts == Catch::Approx(242.5).epsilon(0.01));
    CHECK(third.idleCathodeVolts == Catch::Approx(1.874).epsilon(0.01));
    CHECK(fourth.idlePlateVolts == Catch::Approx(109.3).epsilon(0.03));
    CHECK(fourth.idleCathodeVolts == Catch::Approx(0.552).epsilon(0.015));
    CHECK(amp.power.supplyVolts == 490.3);
    CHECK(amp.power.supplyVolts - amp.power.screenDropVolts == Catch::Approx(487.7));
    CHECK(amp.power.inverterSupplyVolts == 411.9);
    CHECK(amp.lead.valve.supplyVolts == 367.4);
    CHECK(amp.preamp[3].valve.supplyVolts == 367.4);
    CHECK(amp.preamp[0].valve.supplyVolts == 347.1);
    CHECK(amp.preamp[1].valve.supplyVolts == 347.1);
    const auto power = dsp::solved(amp.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(46.82).epsilon(0.02));
    // Each EL34 passes 30.06 mA at its plate and 4.22 mA at its screen with -45.9 V on its grid.
    CHECK(power->idleScreenAmps / 4.0 == Catch::Approx(4.22e-3).epsilon(0.03));
    CHECK((power->idleAmps - power->idleScreenAmps) / 4.0 == Catch::Approx(30.06e-3).epsilon(0.03));
}

namespace {

// Redline's back half alone at 192 kHz with a supply that stands still: a 1 kHz sine of this peak behind
// what the Output Master's wiper looks like at 5. Volts rms at the 16 ohm load over the last 20 ms of 0.3 s.
double driven(double peak, double presence)
{
    constexpr int rate = 192000, length = rate * 3 / 10, window = rate / 50;
    auto parts = ampNamed("amp.redline").power;
    parts.supplyOhms = 0.01;
    dsp::PowerSection power;
    power.prepare(dsp::solved(parts), rate);
    power.setPresence(presence);
    power.reset();
    double sum = 0.0;
    for (int i = 0; i < length; ++i)
    {
        const double y =
            power.process(static_cast<float>(peak * std::sin(2.0 * std::numbers::pi * 1000.0 * (i + 1) / rate)));
        if (i >= length - window)
            sum += y * y;
    }
    return std::sqrt(sum / window);
}

} // namespace

TEST_CASE("Redline's power stage driven hard gives what its circuit does", "[amps][circuit][redline][power]")
{
    // The back half of the sheet solved in time outside the app (trapezoidal steps at 192 kHz), a 1 kHz sine
    // behind 92.5k onto the 0.022 uF, the supplies standing still: volts rms at the load, by where Presence
    // stands and the sine's peak. The amp was within 0.07 dB of every row up to 10 V and within 0.5 dB of the
    // rest (0.49 at Presence 10 and 50 V); the margin is the one the other drawn amps' power stages are held to.
    struct Row
    {
        double presence, peak, rms;
    };
    const Row rows[] = {
        {0, 0.01, 0.109}, {0, 0.5, 5.567}, {0, 1, 11.798},    {0, 2, 26.564},   {0, 3, 42.320},   {0, 4, 52.720},
        {0, 6, 57.368},   {0, 10, 62.038}, {0, 20, 64.650},   {0, 50, 64.976},  {5, 0.01, 0.115}, {5, 0.5, 5.912},
        {5, 1, 12.627},   {5, 2, 28.704},  {5, 3, 45.373},    {5, 4, 53.714},   {5, 6, 57.978},   {5, 10, 62.401},
        {5, 20, 64.762},  {5, 50, 64.960}, {10, 0.01, 0.160}, {10, 0.5, 8.535}, {10, 1, 19.511},  {10, 2, 45.266},
        {10, 3, 55.177},  {10, 4, 57.736}, {10, 6, 61.332},   {10, 10, 64.201}, {10, 20, 65.277}, {10, 50, 64.800},
    };
    for (const Row& row : rows)
    {
        INFO("Presence " << row.presence << ", " << row.peak << " V peak");
        CHECK(20.0 * std::log10(driven(row.peak, row.presence / 10.0) / row.rms) == Catch::Approx(0.0).margin(0.5));
    }
}

TEST_CASE("Redline played harder and harder gives what its whole circuit does", "[amps][circuit][redline]")
{
    // The whole sheet solved in time outside the app, a 1 kHz note at the socket: dB of that pitch at the
    // speaker over the note, by the note's level against full scale. At noon it is 51.9 dB quietly and has
    // lost 2.4 dB by -56 dBFS, where the lamps and diodes of the lead channel begin to hold the note; from
    // there every 10 dB more at the socket comes out 0.1 to 0.3 dB louder. The amp was within 0.18 dB of every
    // row at noon and with Input Gain or Output Master at 10 up to -6 dBFS, within 0.37 dB at full scale, and
    // within 0.51 dB with everything at 10. The solve outside is kept only as far as it converged: to -20 dBFS
    // with the Output Master at 10 and to -56 dBFS with everything at 10. The margin is the one the other
    // drawn amps are held to.
    struct Row
    {
        double dbfs, db;
    };
    const Row atNoon[] = {
        {-100.0, 51.87}, {-80.0, 51.87}, {-70.0, 51.87}, {-64.0, 51.86}, {-60.0, 51.59}, {-56.0, 49.51}, {-50.0, 44.69},
        {-44.0, 39.28},  {-40.0, 35.56}, {-30.0, 25.95}, {-20.0, 16.05}, {-12.0, 8.15},  {-6.0, 2.16},   {0.0, -4.25},
    };
    const Row gainTen[] = {
        {-100.0, 59.80}, {-80.0, 59.80}, {-70.0, 59.77}, {-64.0, 57.49}, {-60.0, 54.38}, {-56.0, 50.91}, {-50.0, 45.42},
        {-44.0, 39.78},  {-40.0, 35.92}, {-30.0, 25.92}, {-20.0, 15.92}, {-12.0, 8.04},  {-6.0, 2.20},   {0.0, -3.94},
    };
    const Row masterTen[] = {
        {-100.0, 71.68}, {-80.0, 71.69}, {-70.0, 71.74}, {-64.0, 71.90}, {-60.0, 71.86}, {-56.0, 69.90},
        {-50.0, 65.09},  {-44.0, 59.68}, {-40.0, 55.96}, {-30.0, 46.33}, {-20.0, 36.40},
    };
    const Row allTen[] = {
        {-100.0, 101.34}, {-80.0, 102.86}, {-70.0, 94.11}, {-64.0, 87.93}, {-60.0, 83.93}, {-56.0, 80.05},
    };
    const auto played = [](const Knobs& k, const Row& row) {
        INFO("gain " << k.gain << " lead " << k.lead << " master " << k.master << ", " << row.dbfs << " dBFS");
        CHECK(passesAt(k, 1000.0, dsp::fullScaleVolts * std::pow(10.0, row.dbfs / 20.0)) ==
              Catch::Approx(row.db).margin(1.0));
    };
    for (const Row& row : atNoon)
        played(noon, row);
    for (const Row& row : gainTen)
        played({10, 5, 5, 5, 5, 5, 5}, row);
    for (const Row& row : masterTen)
        played({5, 5, 5, 5, 5, 10, 5}, row);
    for (const Row& row : allTen)
        played({10, 10, 10, 10, 10, 10, 10}, row);
}

TEST_CASE("Redline flat out stays whole at every rate and asks for no memory", "[amps][circuit][redline]")
{
    // Everything at 10 and a hot pickup, at the three rates a host is likely to run. The sheet prints no
    // distortion figure, so this holds only that every sample is finite, the level is one a player would hear
    // and a speaker survive, and the audio thread allocates nothing.
    const double rate = GENERATE(44100.0, 48000.0, 96000.0);
    gear::AmpBlock amp(ampNamed("amp.redline"));
    turn(amp, {10, 10, 10, 10, 10, 10, 10});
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

TEST_CASE("Each of Redline's controls does what the sheet's part does", "[amps][circuit][redline]")
{
    // From the rows above: Bass from 0 to 10 lifts 60 Hz by 21.2 dB; Middle lifts 1 kHz by 15.4 dB; Treble
    // lifts 8 kHz by 18.6 dB; Presence lifts 4 kHz by 4.1 dB and leaves 60 Hz alone; Input Gain from 2 to 10
    // lifts 1 kHz by 20.0 dB, the Lead Master by 12.9 dB, and the Output Master from 5 to 10 by 19.8 dB.
    const auto at = [](Knobs k, double hz) { return passes(k, hz, 50.0); };
    CHECK(at({5, 5, 10, 5, 5, 5, 5}, 60.0) - at({5, 5, 0, 5, 5, 5, 5}, 60.0) == Catch::Approx(21.2).margin(1.0));
    CHECK(at({5, 5, 5, 10, 5, 5, 5}, 1000.0) - at({5, 5, 5, 0, 5, 5, 5}, 1000.0) == Catch::Approx(15.4).margin(1.0));
    CHECK(at({5, 5, 5, 5, 10, 5, 5}, 8000.0) - at({5, 5, 5, 5, 0, 5, 5}, 8000.0) == Catch::Approx(18.6).margin(1.0));
    CHECK(at({5, 5, 5, 5, 5, 5, 10}, 4000.0) - at({5, 5, 5, 5, 5, 5, 0}, 4000.0) == Catch::Approx(4.1).margin(0.5));
    CHECK(at({5, 5, 5, 5, 5, 5, 10}, 60.0) - at({5, 5, 5, 5, 5, 5, 0}, 60.0) == Catch::Approx(-0.3).margin(0.5));
    CHECK(at({10, 5, 5, 5, 5, 5, 5}, 1000.0) - at({2, 5, 5, 5, 5, 5, 5}, 1000.0) == Catch::Approx(20.0).margin(1.0));
    CHECK(at({5, 10, 5, 5, 5, 5, 5}, 1000.0) - at({5, 2, 5, 5, 5, 5, 5}, 1000.0) == Catch::Approx(12.9).margin(1.0));
    CHECK(at({5, 5, 5, 5, 5, 10, 5}, 1000.0) - at({5, 5, 5, 5, 5, 5, 5}, 1000.0) == Catch::Approx(19.8).margin(1.0));
    // Each at its lower stop still plays: these are the quietest of them, far over a player's noise.
    CHECK(at({5, 5, 0, 5, 5, 5, 5}, 60.0) > 20.0);
    CHECK(at({5, 5, 5, 5, 0, 5, 5}, 8000.0) > 30.0);
}
