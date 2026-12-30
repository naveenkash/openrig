// Highmoor, worked out from the maker's July 1979 drawings: what it passes against its whole circuit solved as
// one (SOURCES.md, Highmoor in volts), where its tubes rest, and what it does driven hard.
#include "dsp/Level.h"
#include "dsp/PlateMixer.h"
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
    float brill, normal, bass, middle, treble, master, presence;
};

void turn(gear::AmpBlock& amp, const Knobs& k)
{
    set(amp, "gain", k.brill);
    set(amp, "volume2", k.normal);
    set(amp, "bass", k.bass);
    set(amp, "middle", k.middle);
    set(amp, "treble", k.treble);
    set(amp, "master", k.master);
    set(amp, "presence", k.presence);
}

// dB at the speaker for a volt at the sockets. The sine puts `speakerVolts` peak on the speaker where the amp
// passes `expectDb`, kept between 5 uV and 2 mV at the sockets: quiet enough to compare with a solve for a
// vanishing signal, and above the few tenths of a microvolt where the tubes' tables run out of steps.
double passes(const Knobs& k, double hz, double expectDb, double speakerVolts = 0.2)
{
    gear::AmpBlock amp(ampNamed("amp.highmoor"));
    turn(amp, k);
    Runner r(amp);
    const double volts = std::clamp(speakerVolts / std::pow(10.0, expectDb / 20.0), 5.0e-6, 2.0e-3);
    const auto level = static_cast<float>(volts / dsp::fullScaleVolts);
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

} // namespace

TEST_CASE("Highmoor passes what its whole circuit does", "[amps][circuit][highmoor]")
{
    // The drawings solved as one circuit into 16 ohms, the lead in both sockets: dB at the speaker for a volt
    // at the sockets, by where Brill Vol, Normal Vol, Bass, Middle, Treble, Master Vol and Presence stand.
    // Every knob is here at both end stops. The margin is the one the other drawn amps are held to; the
    // largest difference when this was written was 0.6 dB.
    struct Row
    {
        Knobs knobs;
        std::array<double, 8> db;
    };
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const Row rows[] = {
        {{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {27.0, 30.7, 33.1, 36.0, 42.2, 45.9, 49.8, 54.5}},
        {{0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {41.1, 40.7, 38.3, 38.0, 42.3, 45.0, 46.8, 48.9}},
        {{5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {41.9, 42.1, 41.2, 42.6, 48.1, 51.3, 54.2, 57.9}},
        {{10.0f, 0.0f, 5.0f, 5.0f, 5.0f, 10.0f, 5.0f}, {66.8, 70.4, 72.8, 75.7, 81.9, 85.6, 89.4, 94.1}},
        {{0.0f, 10.0f, 5.0f, 5.0f, 5.0f, 10.0f, 5.0f}, {80.8, 80.4, 77.9, 77.6, 82.0, 84.6, 86.5, 88.6}},
        {{5.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {10.1, 18.9, 29.4, 37.2, 43.0, 46.2, 49.9, 54.5}},
        {{5.0f, 0.0f, 10.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {34.1, 34.9, 32.5, 34.0, 42.1, 45.9, 49.8, 54.5}},
        {{5.0f, 0.0f, 5.0f, 0.0f, 5.0f, 5.0f, 5.0f}, {27.9, 31.7, 33.9, 31.0, 36.8, 43.9, 49.1, 54.3}},
        {{5.0f, 0.0f, 5.0f, 10.0f, 5.0f, 5.0f, 5.0f}, {26.3, 30.1, 34.0, 39.4, 44.1, 46.1, 49.5, 54.3}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 0.0f, 5.0f, 5.0f}, {29.4, 33.2, 36.1, 39.5, 43.9, 45.3, 46.5, 48.4}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 10.0f, 5.0f, 5.0f}, {25.1, 28.7, 30.7, 33.5, 42.0, 47.4, 52.9, 59.2}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 0.0f}, {26.9, 30.6, 33.0, 36.0, 42.6, 46.9, 50.3, 51.9}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 10.0f}, {26.8, 30.5, 33.1, 36.8, 45.9, 53.2, 60.0, 64.9}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 2.0f, 5.0f}, {11.0, 14.9, 17.5, 20.5, 26.7, 30.4, 34.2, 38.9}},
        {{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 8.0f, 5.0f}, {42.0, 45.6, 48.0, 51.0, 57.2, 60.9, 64.7, 69.4}},
        {{2.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {11.0, 14.9, 17.5, 20.5, 26.7, 30.4, 34.2, 38.9}},
        {{8.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f}, {42.0, 45.6, 48.0, 51.0, 57.2, 60.9, 64.7, 69.4}},
        {{10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f}, {85.6, 82.3, 76.7, 83.0, 91.9, 99.2, 106.9, 112.7}},
        {{7.0f, 3.0f, 3.0f, 7.0f, 6.0f, 7.0f, 3.0f}, {46.3, 50.3, 56.2, 61.7, 66.6, 69.7, 72.8, 76.7}},
        {{5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 5.0f, 0.0f}, {3.7, 12.5, 23.2, 31.1, 36.7, 39.4, 41.7, 42.8}},
        {{0.0f, 10.0f, 0.0f, 10.0f, 0.0f, 10.0f, 10.0f}, {69.7, 74.3, 80.0, 84.8, 89.6, 92.5, 93.7, 92.6}},
        {{10.0f, 5.0f, 10.0f, 0.0f, 10.0f, 5.0f, 0.0f}, {55.3, 55.5, 53.8, 42.9, 60.4, 68.5, 73.9, 77.0}},
    };
    for (const Row& row : rows)
        for (std::size_t i = 0; i < 8; ++i)
        {
            const Knobs& k = row.knobs;
            INFO("brill " << k.brill << " normal " << k.normal << " bass " << k.bass << " middle " << k.middle
                          << " treble " << k.treble << " master " << k.master << " presence " << k.presence << " at "
                          << hz[i] << " Hz");
            CHECK(passes(k, hz[i], row.db[i]) == Catch::Approx(row.db[i]).margin(1.0));
        }
}

TEST_CASE("Highmoor's quiet note is quiet enough to set beside a small-signal solve", "[amps][circuit][highmoor]")
{
    // Halving the note must not move the reading by a tenth of the margin above: at noon, and with every
    // knob at 10 where the most comes out.
    const Knobs noon{5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f},
        flatOut{10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f};
    CHECK(passes(noon, 1000.0, 42.2, 0.2) - passes(noon, 1000.0, 42.2, 0.1) == Catch::Approx(0.0).margin(0.1));
    CHECK(passes(flatOut, 1000.0, 91.9, 0.2) - passes(flatOut, 1000.0, 91.9, 0.1) == Catch::Approx(0.0).margin(0.1));
}

TEST_CASE("Highmoor's tubes rest where its drawings solve to", "[amps][circuit][highmoor]")
{
    // Printed on the 1979 sheets: 460 V on the output transformer's centre and -38 V of bias. Everything
    // below is those two through the printed droppers, solved outside the app (SOURCES.md has the run): 362 V
    // on the first and third tubes' resistors, 393.5 V on the second's, 448 V on the inverter's.
    const auto& amp = ampNamed("amp.highmoor");
    CHECK(amp.power.supplyVolts == 460.0);
    CHECK(amp.power.biasVolts == -38.0);
    const dsp::TriodeStage first(amp.preamp[0].valve), third(amp.preamp[1].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(215.9).epsilon(0.01));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.990).epsilon(0.01));
    CHECK(third.idlePlateVolts == Catch::Approx(238.7).epsilon(0.01));
    CHECK(third.idleCathodeVolts == Catch::Approx(1.848).epsilon(0.01));
    const auto second = dsp::solved(amp.pair);
    CHECK(second->idlePlateVolts == Catch::Approx(163.0).epsilon(0.01));
    CHECK(second->cathodeVolts == Catch::Approx(1.152).epsilon(0.01));
    CHECK(second->otherCathodeVolts == Catch::Approx(1.153).epsilon(0.01));
    const auto power = dsp::solved(amp.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(70.22).epsilon(0.01));
    CHECK(power->footVolts == Catch::Approx(5.321).epsilon(0.02));
    // Each EL34 passes 44.0 mA at its plate and 6.22 mA at its screen.
    CHECK(power->idleScreenAmps / 4.0 == Catch::Approx(6.22e-3).epsilon(0.03));
    CHECK((power->idleAmps - power->idleScreenAmps) / 4.0 == Catch::Approx(44.0e-3).epsilon(0.03));
}

namespace {

// Highmoor's power stage alone at 192 kHz, a 1 kHz sine of this peak on the far end of what feeds the
// inverter's grid: volts rms at the 16 ohm load over the last 20 ms of 0.6 s, and where the supply stands.
struct Driven
{
    double rms, supply;
};
Driven driven(double peak, double presence)
{
    constexpr int rate = 192000, length = rate * 6 / 10, window = rate / 50;
    dsp::PowerSection power;
    power.prepare(dsp::solved(ampNamed("amp.highmoor").power), rate);
    power.setPresence(presence);
    double sum = 0.0, supply = 0.0;
    for (int i = 0; i < length; ++i)
    {
        const double y =
            power.processHeld(static_cast<float>(peak * std::sin(2.0 * std::numbers::pi * 1000.0 * i / rate)));
        if (i >= length - window)
        {
            sum += y * y;
            supply += power.supplyVolts();
        }
    }
    return {std::sqrt(sum / window), supply / window};
}

} // namespace

TEST_CASE("Highmoor's power stage driven hard gives what its circuit does", "[amps][circuit][highmoor][power]")
{
    // The back half of the drawings solved in time outside the app (trapezoidal steps at 192 kHz), a 1 kHz
    // sine through the third tube's 68.1k onto the pair, on the same supply the amp has (112 ohm behind
    // 110 uF, 460 V at rest): volts rms at the load and where the supply settles, by the sine's peak. The amp is
    // within 0.17 dB of every row and 0.6% of the supply; the margins are the ones the other drawn amps'
    // power stages are held to.
    struct Row
    {
        double presence, peak, rms, supply;
    };
    const Row rows[] = {
        {0.0, 1.0, 2.081, 459.9},    {0.0, 8.0, 16.650, 452.9},   {0.0, 16.0, 33.195, 435.7},
        {0.0, 20.0, 41.017, 425.4},  {0.0, 24.0, 44.640, 420.0},  {0.0, 32.0, 47.691, 414.2},
        {0.0, 40.0, 49.194, 410.9},  {0.0, 60.0, 50.913, 406.7},  {10.0, 1.0, 3.361, 459.7},
        {10.0, 8.0, 26.866, 443.1},  {10.0, 12.0, 39.724, 427.3}, {10.0, 16.0, 46.184, 417.3},
        {10.0, 24.0, 49.831, 409.4}, {10.0, 40.0, 51.753, 404.6},
    };
    for (const Row& row : rows)
    {
        INFO("Presence " << row.presence << ", " << row.peak << " V peak");
        const Driven got = driven(row.peak, row.presence / 10.0);
        CHECK(20.0 * std::log10(got.rms / row.rms) == Catch::Approx(0.0).margin(0.5));
        CHECK(got.supply == Catch::Approx(row.supply).epsilon(0.01));
    }
}

TEST_CASE("Highmoor played up to full scale keeps the level its circuit does", "[amps][circuit][highmoor]")
{
    // The whole of the drawings solved in time, a 1 kHz note at both sockets, every knob at 5 and Normal Vol
    // at 0: the note's own pitch at the speaker over the note at the sockets, in dB, once it has settled, by
    // the note's level against full scale. Quietly it is 42.25 dB; it has lost 1 dB by -21 dBFS, 3 dB by
    // -18 and 10 dB by -11, and at full scale 48.5 V peak of that pitch is left.
    //
    // These rows are solved with the small tubes' supplies held where they rest, as the amp has them. With
    // those supplies falling as the drawing lets them (35 V at the pair, 30 V at the first tubes) the circuit
    // is the same to -24 dBFS and 0.5 dB lower from -18 dBFS up: 38.84 at -18, 33.01 at -12, 20.43 at full
    // scale. The amp is within 0.02 dB of these rows up to -12 dBFS and 0.52 dB over at full scale.
    const std::pair<double, double> rows[] = {
        {-40.0, 42.25}, {-30.0, 42.20}, {-24.0, 41.99}, {-22.0, 41.60}, {-20.0, 40.71}, {-18.0, 39.34},
        {-16.0, 37.55}, {-12.0, 33.51}, {-6.0, 27.37},  {-3.0, 24.19},  {0.0, 20.93}};
    for (const auto& [dbfs, db] : rows)
    {
        gear::AmpBlock amp(ampNamed("amp.highmoor"));
        turn(amp, {5.0f, 0.0f, 5.0f, 5.0f, 5.0f, 5.0f, 5.0f});
        Runner r(amp);
        const auto level = static_cast<float>(std::pow(10.0, dbfs / 20.0));
        auto x = sine(1000.0, level, 2.0);
        r.run(x);
        const double out = toneBetween(x, 0, 1000.0, 1.5, 2.0),
                     in = toneBetween(sine(1000.0, level, 2.0), 0, 1000.0, 1.5, 2.0);
        INFO(dbfs << " dBFS");
        CHECK(dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts) == Catch::Approx(db).margin(1.0));
    }
}

TEST_CASE("Highmoor flat out stays whole at every rate and asks for no memory", "[amps][circuit][highmoor]")
{
    // Everything at 10 and a hot pickup, at the three rates a host is likely to run. The drawings print no
    // distortion figure, so this holds only that every sample is finite, the level is one a player would
    // hear and a speaker survive, and the audio thread allocates nothing.
    const double rate = GENERATE(44100.0, 48000.0, 96000.0);
    gear::AmpBlock amp(ampNamed("amp.highmoor"));
    turn(amp, {10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f});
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
