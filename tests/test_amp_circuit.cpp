// An amp worked out from its drawing, against the whole circuit solved outside the app.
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
#include <utility>
#include <vector>

using namespace openrig;
using namespace openrig::test;

namespace {

// Volts at the speaker for a volt at the input socket, in dB, for a quiet note with every knob at 5.
double throughDb(const gear::AmpModel& model, double hz, float volume = 5.0f)
{
    gear::AmpBlock amp(model);
    set(amp, "gain", volume);
    if (amp.params().indexOf("reverb") >= 0)
        set(amp, "reverb", 0.0f);
    Runner r(amp);
    constexpr float level = 0.0005f; // 2 mV at the socket
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}

// The springs alone against the dry note, for a quiet steady note with Reverb at 10: the amp with its
// reverb up less the amp with it off.
double springsAgainstDry(const gear::AmpModel& model, double hz)
{
    const auto played = [&](float reverb) {
        gear::AmpBlock amp(model);
        set(amp, "reverb", reverb);
        Runner r(amp);
        auto x = sine(hz, 0.0005f, 4.0);
        r.run(x);
        return x;
    };
    auto wet = played(10.0f);
    const auto dry = played(0.0f);
    wet.addFrom(0, 0, dry, 0, 0, dry.getNumSamples(), -1.0f);
    return toneBetween(wet, 0, hz, 3.0, 4.0) / toneBetween(dry, 0, hz, 3.0, 4.0);
}

// A 500 Hz note's second and third harmonics against the note, with the knobs at 5 and a resistor for the
// speaker, played `under` dB below the level where the amp has stopped following by 1 dB.
std::pair<double, double> harmonicsBelowClipping(gear::AmpModel model, double under)
{
    model.power.speaker = {};
    const auto played = [&](double dbv) {
        gear::AmpBlock amp(model);
        set(amp, "reverb", 0.0f);
        Runner r(amp);
        const double volts = std::pow(10.0, dbv / 20.0) * std::numbers::sqrt2;
        auto x = sine(500.0, static_cast<float>(volts / dsp::fullScaleVolts), 0.6);
        r.run(x);
        const double note = toneBetween(x, 0, 500.0, 0.3, 0.6);
        return std::array{note / volts, toneBetween(x, 0, 1000.0, 0.3, 0.6) / note,
                          toneBetween(x, 0, 1500.0, 0.3, 0.6) / note};
    };
    const double small = played(-60.0)[0];
    double clipping = -50.0;
    while (clipping < 0.0 && played(clipping)[0] > small * dsp::dbToGain(-1.0f))
        clipping += 1.0;
    REQUIRE(clipping < 0.0);
    const auto at = played(clipping - under);
    return {at[1], at[2]};
}

} // namespace

TEST_CASE("Porchlight passes what its whole circuit does", "[amps][circuit]")
{
    // The AB763 drawing solved as one circuit, every part and all three tubes' stages at once, with the knobs
    // at 5, the reverb off, the tubes' data-sheet capacitances and the speaker's coil and resonance on the
    // transformer: volts at the speaker for a volt at the socket. The amp works stage by stage, so this is what says
    // the stages were joined up right.
    const auto& porchlight = ampNamed("amp.porchlight");
    const std::pair<double, double> solved[] = {{50.0, 55.3},   {100.0, 64.3},  {200.0, 55.7},  {400.0, 52.5},
                                                {1000.0, 56.6}, {2000.0, 62.3}, {4000.0, 67.2}, {8000.0, 72.0}};
    for (const auto& [hz, db] : solved)
    {
        INFO(hz);
        CHECK(throughDb(porchlight, hz) == Catch::Approx(db).margin(0.9));
    }
    // And over the volume knob, with the pot at CTS's 30% taper: 5%, 13.3%, 55% and all of it.
    const std::pair<float, double> turned[] = {{2.0f, 41.3}, {3.0f, 49.7}, {7.0f, 61.7}, {10.0f, 67.0}};
    for (const auto& [volume, db] : turned)
    {
        INFO(volume);
        CHECK(throughDb(porchlight, 1000.0, volume) == Catch::Approx(db).margin(1.0));
    }
}

TEST_CASE("Each of Porchlight's tubes gains what the service manual measured", "[amps][circuit]")
{
    // Fender's manual for the reissue prints the signal on each grid and plate at 1 kHz: 37 mV to 1.6 V,
    // 47 mV to 2.7 V and 115 mV to 3.8 V. It says its voltages may be 20% out.
    const auto& porchlight = ampNamed("amp.porchlight");
    const double measured[] = {1.6 / 0.037, 2.7 / 0.047, 3.8 / 0.115};
    for (std::size_t k = 0; k < 3; ++k)
    {
        INFO(k);
        CHECK(-dsp::TriodeStage(porchlight.preamp[k].valve).gain == Catch::Approx(measured[k]).epsilon(0.15));
    }
    // And between them: 2.7 V on the second plate is 115 mV on the third grid, and 3.8 V on the third plate
    // is 5.3 V peak to peak at the phase inverter.
    // (The 10 pF across the 3.3M passes the highs whole; at 1 kHz the step after it is still down.)
    CHECK(porchlight.preamp[1].passes * dsp::dbToGain(-porchlight.preamp[2].shelfDb) ==
          Catch::Approx(0.115 / 2.7).epsilon(0.15));
    CHECK(porchlight.preamp[2].passes == Catch::Approx(5.3 / 2.828 / 3.8).epsilon(0.15));
}

TEST_CASE("Porchlight's springs are as loud as the manual's drive and a measured tank make them", "[amps][circuit]")
{
    // The manual's reverb test at 1 kHz: 1.9 V on the driver's grid, which is 85 mV of dry note on the third
    // grid, and 80 mV or more on the recovery plate from 1.4 mV or more out of the tank, which the 3.3 nF, the
    // Reverb pot at 10 and the 470k bring to 21 mV there: a quarter of the dry note at the least.
    CHECK(springsAgainstDry(ampNamed("amp.porchlight"), 1000.0) > 0.25);
    // The same test puts 900 mV on the tank's 8 ohm input, about 112 mA. That tank, measured: 12 to 16 mV out
    // for 90 mA, in step with the current (Elliott Sound Products, project 203). So 12 to 20 mV where the
    // manual asks 1.4: 2.1 to 3.6 times the dry note. Springs ring at some notes and not at others, so this
    // is taken over the third of an octave round 1 kHz.
    double squares = 0.0;
    const int notes = 13;
    for (int k = 0; k < notes; ++k)
    {
        const double heard = springsAgainstDry(ampNamed("amp.porchlight"), 800.0 * std::pow(1250.0 / 800.0, k / 12.0));
        squares += heard * heard;
    }
    const double springs = std::sqrt(squares / notes);
    CHECK(springs > 2.1);
    CHECK(springs < 3.6);
}

TEST_CASE("Each of Silverbell's tubes gains what the service manual measured", "[amps][circuit]")
{
    // Fender's manual for the Twin Reverb reissue, 1 kHz with the Vibrato channel's knobs at 5: 37 mV to
    // 1.6 V, 47 mV to 3.1 V and 120 mV to 4.2 V, then 5.8 V peak to peak at the phase inverter.
    const auto& silverbell = ampNamed("amp.silverbell");
    const double measured[] = {1.6 / 0.037, 3.1 / 0.047, 4.2 / 0.120};
    for (std::size_t k = 0; k < 3; ++k)
    {
        INFO(k);
        CHECK(-dsp::TriodeStage(silverbell.preamp[k].valve).gain == Catch::Approx(measured[k]).epsilon(0.2));
    }
    CHECK(silverbell.preamp[1].passes * dsp::dbToGain(-silverbell.preamp[2].shelfDb) ==
          Catch::Approx(0.120 / 3.1).epsilon(0.2));
    CHECK(silverbell.preamp[2].passes == Catch::Approx(5.8 / 2.828 / 4.2).epsilon(0.15));
    // The AB763 drawing prints +2.0 V on the first tube's cathode.
    CHECK(dsp::TriodeStage(silverbell.preamp[0].valve).idleCathodeVolts == Catch::Approx(2.0).epsilon(0.2));
}

TEST_CASE("Silverbell's power section against the service manual", "[amps][circuit][power]")
{
    // The reissue's voltages: +428 V at the inverter, +440 V on the plates, -50 V of bias. The manual prints
    // +99 V on the pair's cathodes and, for 5.8 V peak to peak on its grid, 2.8 V peak to peak on the
    // feedback grid and 9.0 V at the speaker; and 85 W at least into 4 ohms at 5% distortion. A bench
    // test's 4 ohms is a resistor.
    auto parts = ampNamed("amp.silverbell").power;
    parts.speaker = {};
    parts.inverterSupplyVolts = 428.0;
    parts.supplyVolts = 440.0;
    parts.biasVolts = -50.0;
    const auto circuit = dsp::solved(parts);
    CHECK(circuit->inverterCathodeVolts == Catch::Approx(99.0).epsilon(0.1));
    dsp::PowerSection power;
    power.prepare(circuit, 192000.0);
    const auto heard = [&](double rms) {
        power.reset();
        double sum = 0.0, inPhase = 0.0, across = 0.0;
        constexpr int n = 76800, last = 1920;
        for (int i = 0; i < n; ++i)
        {
            const double turn = 2.0 * std::numbers::pi * 1000.0 * i / 192000.0;
            const double y = power.process(static_cast<float>(rms * std::numbers::sqrt2 * std::sin(turn)));
            if (i < n - last)
                continue;
            sum += y * y;
            inPhase += y * std::sin(turn);
            across += y * std::cos(turn);
        }
        const double whole = sum / last, first = 2.0 * (inPhase * inPhase + across * across) / (1.0 * last * last);
        return std::pair{std::sqrt(whole), std::sqrt(std::max(0.0, whole - first) / first)};
    };
    const double speaker = heard(5.8 / 2.828).first;
    CHECK(speaker == Catch::Approx(9.0).epsilon(0.2));
    CHECK(speaker * parts.feedback == Catch::Approx(2.8 / 2.828).epsilon(0.2));
    // The loudest it gets with distortion still under 5%.
    double watts = 0.0;
    for (double volts = 2.0; volts < 12.0; volts += 0.2)
    {
        const auto [out, distortion] = heard(volts);
        if (distortion < 0.05)
            watts = std::max(watts, out * out / 4.0);
    }
    CHECK(watts > 80.0);
    CHECK(watts < 120.0);
}

TEST_CASE("Below clipping the power stages distort as little as measured ones do", "[amps][circuit][power]")
{
    // Zollner, Physics of the Electric Guitar, measured at 500 Hz. A Deluxe Reverb from socket to speaker
    // (fig. 10.10.20): the third harmonic stays under 0.32% to within 2 dB of clipping and then rises at once;
    // the second is 0.3% to 1.1% over the last 16 dB, and differs from one pair of tubes to the next.
    const auto small = harmonicsBelowClipping(ampNamed("amp.porchlight"), 6.0);
    CHECK(small.second < 0.0032);
    CHECK(small.first > 0.001);
    CHECK(small.first < 0.012);
    // A Super Reverb's power stage, which is half of Silverbell's with the same feedback (fig. 10.5.23): 10 dB
    // below clipping the third harmonic is 0.35% to 1.6% over the middle of the bias range he tried, and 5.9%
    // only with the tubes nearly cut off.
    const auto large = harmonicsBelowClipping(ampNamed("amp.silverbell"), 10.0);
    CHECK(large.second > 0.0035);
    CHECK(large.second < 0.016);
}

TEST_CASE("Porchlight's tremolo drops quickly and comes back late, as a lamp's does", "[amps][circuit]")
{
    // Zollner's oscillogram of a lamp tremolo on a 600 Hz note, eleven dips a second (fig. 10.8.13): the note
    // falls to about a third, takes some 4 ms from nine tenths to a half on the way down, and over 20 ms from a
    // half back to nine tenths. One reading here per cycle of the note.
    const auto levels = [](float intensity) {
        gear::AmpBlock amp(ampNamed("amp.porchlight"));
        set(amp, "gain", 2.0f);
        set(amp, "reverb", 0.0f);
        set(amp, "speed", 10.0f);
        set(amp, "intensity", intensity);
        Runner r(amp);
        auto x = sine(600.0, 0.002f, 2.0);
        r.run(x);
        std::vector<double> out;
        for (double from = 1.0; from + 1.0 / 600.0 <= 2.0; from += 1.0 / 600.0)
            out.push_back(toneBetween(x, 0, 600.0, from, from + 1.0 / 600.0));
        return out;
    };
    const auto steady = levels(0.0f);
    const auto [low, high] = std::ranges::minmax(steady);
    CHECK(low > 0.0);
    CHECK(low / high > 0.98);

    const auto swaying = levels(10.0f);
    const auto [deepest, full] = std::ranges::minmax(swaying);
    CHECK(full == Catch::Approx(high).epsilon(0.05)); // between dips it is all the way back
    CHECK(deepest / full == Catch::Approx(0.34).margin(0.06));
    // The longest run of readings between a half and nine tenths, going down and coming up.
    int falling = 0, rising = 0, run = 0;
    for (std::size_t i = 1; i < swaying.size(); ++i)
    {
        const bool between = swaying[i] > 0.5 * full && swaying[i] < 0.9 * full;
        const bool down = swaying[i] < swaying[i - 1];
        run = between && (run == 0 || (run > 0) == !down) ? run + (down ? -1 : 1) : 0;
        falling = std::max(falling, -run);
        rising = std::max(rising, run);
    }
    const double perReading = 1000.0 / 600.0;
    CHECK(falling * perReading < 8.0);
    CHECK(rising * perReading > 15.0);
}

TEST_CASE("Lamplight passes what its whole circuit does", "[amps][circuit]")
{
    // The AA1164 drawing solved as one circuit the same way, with its ten-inch speaker on the transformer.
    const auto& lamplight = ampNamed("amp.lamplight");
    const std::pair<double, double> solved[] = {{50.0, 54.4},   {96.0, 59.2},   {200.0, 50.2},  {400.0, 46.3},
                                                {1000.0, 49.5}, {2000.0, 54.7}, {4000.0, 57.6}, {8000.0, 58.6}};
    for (const auto& [hz, db] : solved)
    {
        INFO(hz);
        CHECK(throughDb(lamplight, hz) == Catch::Approx(db).margin(0.9));
    }
    const std::pair<float, double> turned[] = {{2.0f, 34.1}, {3.0f, 42.5}, {7.0f, 54.7}, {10.0f, 60.0}};
    for (const auto& [volume, db] : turned)
    {
        INFO(volume);
        CHECK(throughDb(lamplight, 1000.0, volume) == Catch::Approx(db).margin(1.0));
    }
}

TEST_CASE("Each of Lamplight's tubes gains what the service diagram measured", "[amps][circuit]")
{
    // Fender's diagram for the reissue, at 1 kHz: 30 mV in the socket is 1.3 V on the first plate, 56 mV
    // on the second grid is 3.2 V on its plate, and that is 350 mV on the driver's grid.
    const auto& lamplight = ampNamed("amp.lamplight");
    CHECK(-dsp::TriodeStage(lamplight.preamp[0].valve).gain * lamplight.inputPasses ==
          Catch::Approx(1.3 / 0.030).epsilon(0.15));
    CHECK(-dsp::TriodeStage(lamplight.preamp[1].valve).gain == Catch::Approx(3.2 / 0.056).epsilon(0.15));
    // The 3.3M against the 470k alone is 0.125; the diagram's two readings make it 0.109.
    CHECK(lamplight.preamp[1].passes == Catch::Approx(0.35 / 3.2).epsilon(0.2));
}

namespace {

// A two-volume amp's volts at the speaker for a volt at the socket, in dB, with the tone knobs at 5, for a note
// of `level` of full scale (2.2 mV at the socket unless given).
double twoVolumeDb(const char* type, double hz, float first, float second, float presence, float level = 0.0005f)
{
    gear::AmpBlock amp(ampNamed(type));
    set(amp, "gain", first);
    set(amp, "volume2", second);
    set(amp, "presence", presence);
    Runner r(amp);
    auto x = sine(hz, level, 1.5);
    r.run(x);
    const double out = toneBetween(x, 0, hz, 0.75, 1.5), in = toneBetween(sine(hz, level, 1.5), 0, hz, 0.75, 1.5);
    return dbOf(out / in) - amp.model().outputDb - dbOf(dsp::fullScaleVolts);
}
double brambleDb(double hz, float bright, float normal, float presence)
{
    return twoVolumeDb("amp.bramble", hz, bright, normal, presence);
}

} // namespace

TEST_CASE("Bramble passes what its whole circuit does", "[amps][circuit]")
{
    // The 5F6-A drawing solved as one circuit, four tens on the 2 ohm tap, the Bright volume passing 0.3 of
    // its track and Normal at 0: dB at the speaker for a volt in the socket, with Presence at 0 and at 10.
    // Fender's layout marks both volumes 1M AUD., and an audio pot passes 0.3 at 6.56 on the dial.
    const float third = 6.5625f;
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const double none[] = {47.5, 52.8, 45.6, 42.5, 42.5, 48.1, 54.2, 58.6};
    const double all[] = {47.3, 53.3, 46.5, 44.6, 47.1, 54.7, 62.5, 68.8};
    for (std::size_t i = 0; i < std::size(hz); ++i)
    {
        INFO(hz[i]);
        CHECK(brambleDb(hz[i], third, 0.0f, 0.0f) == Catch::Approx(none[i]).margin(0.9));
        CHECK(brambleDb(hz[i], third, 0.0f, 10.0f) == Catch::Approx(all[i]).margin(0.9));
    }
    CHECK(brambleDb(1000.0, third, 0.0f, 5.0f) == Catch::Approx(43.9).margin(0.9));
    // Each volume loads the other through the two 270k mixing resistors. The Bright volume passing a tenth,
    // a half and all of its track (4.94, 7.68 and 10 on the dial) with the Normal one shut, then with it
    // passing half and the lead in both.
    const float half = 7.6776f;
    const std::pair<float, std::pair<double, double>> turned[] = {
        {4.9375f, {35.0, 49.6}}, {half, {46.1, 55.2}}, {10.0f, {54.8, 59.5}}};
    for (const auto& [volume, db] : turned)
    {
        INFO(volume);
        CHECK(brambleDb(1000.0, volume, 0.0f, 0.0f) == Catch::Approx(db.first).margin(1.0));
        CHECK(brambleDb(1000.0, volume, half, 0.0f) == Catch::Approx(db.second).margin(1.0));
    }
}

TEST_CASE("Bramble's tubes rest where the drawing prints and gain what the maker measured", "[amps][circuit]")
{
    // The 5F6-A drawing: +150 V and +2.5 V on the first tube, +180 V and +1.2 V on the second and +180 V under
    // the half that follows it; its voltages may be 20% out.
    const auto& bramble = ampNamed("amp.bramble");
    const dsp::TriodeStage first(bramble.preamp[0].valve), second(bramble.preamp[1].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(150.0).epsilon(0.2));
    CHECK(first.idleCathodeVolts == Catch::Approx(2.5).epsilon(0.2));
    CHECK(second.idlePlateVolts == Catch::Approx(180.0).epsilon(0.2));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.2).epsilon(0.2));
    CHECK(second.idleFollowerVolts == Catch::Approx(180.0).epsilon(0.2));
    // Fender's diagram for the reissue, which has more volts on this tube: 111 mV on its grid is 4.81 V on
    // its plate.
    CHECK(-second.gain == Catch::Approx(4.81 / 0.111).epsilon(0.15));
    // The tail's 10k stands on the 5k Presence pot, with the feedback's 27k beside it: the pair's current
    // lifts that to about 12 V.
    const auto power = dsp::solved(bramble.power);
    CHECK(power->footVolts == Catch::Approx(12.4).margin(1.0));
    CHECK(power->inverterCathodeVolts == Catch::Approx(43.2).margin(2.0));
}

TEST_CASE("Bramble flat out stays whole", "[amps][circuit]")
{
    // Everything at 10 and a hot pickup: no feedback left on the highs, every tube past its swing.
    gear::AmpBlock amp(ampNamed("amp.bramble"));
    for (const char* knob : {"gain", "volume2", "presence", "treble", "bass", "middle"})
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

TEST_CASE("Amberline passes what its whole circuit does", "[amps][circuit]")
{
    // The JTM45 drawing solved as one circuit into 16 ohms, tone knobs at 5: dB at the speaker for a volt in the
    // socket with the first volume at 5 alone, then with Presence at 10, then with both volumes at 5. The rows
    // are for a note too quiet to bend anything, so the amp is played 0.22 mV.
    constexpr float quiet = 0.00005f;
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const double alone[] = {48.2, 48.7, 47.6, 44.9, 45.4, 52.1, 59.2, 64.6};
    const double present[] = {48.2, 48.9, 48.6, 47.9, 53.6, 64.2, 73.5, 79.4};
    const double both[] = {55.6, 56.0, 54.8, 51.7, 50.1, 54.1, 60.0, 65.1};
    for (std::size_t i = 0; i < std::size(hz); ++i)
    {
        INFO(hz[i]);
        CHECK(twoVolumeDb("amp.amberline", hz[i], 5.0f, 0.0f, 0.0f, quiet) == Catch::Approx(alone[i]).margin(1.0));
        CHECK(twoVolumeDb("amp.amberline", hz[i], 5.0f, 0.0f, 10.0f, quiet) == Catch::Approx(present[i]).margin(1.0));
        CHECK(twoVolumeDb("amp.amberline", hz[i], 5.0f, 5.0f, 0.0f, quiet) == Catch::Approx(both[i]).margin(1.0));
    }
    const std::pair<float, double> turned[] = {{2.0f, 31.3}, {7.0f, 53.9}, {10.0f, 64.9}};
    for (const auto& [volume, db] : turned)
    {
        INFO(volume);
        CHECK(twoVolumeDb("amp.amberline", 1000.0, volume, 0.0f, 0.0f, quiet) == Catch::Approx(db).margin(1.0));
    }
    // The second channel alone against the first alone: the capacitors are all on the first one's side.
    const std::pair<double, double> apart[] = {{110.0, 0.0}, {1000.0, -3.6}, {4000.0, -18.6}};
    for (const auto& [at, db] : apart)
    {
        INFO(at);
        CHECK(twoVolumeDb("amp.amberline", at, 0.0f, 5.0f, 0.0f, quiet) -
                  twoVolumeDb("amp.amberline", at, 5.0f, 0.0f, 0.0f, quiet) ==
              Catch::Approx(db).margin(1.0));
    }
}

TEST_CASE("Amberline's tubes rest near where its maker's chart has them", "[amps][circuit]")
{
    // Marshall's JTM45 sheet, measured with a 20,000 ohms-per-volt meter: 220 V and 1.6 V on the first tube,
    // 190 V and 1.1 V on the second, 190 V under the half that follows it, 40 V on the phase inverter's cathodes.
    const auto& amberline = ampNamed("amp.amberline");
    const dsp::TriodeStage first(amberline.preamp[0].valve), second(amberline.preamp[1].valve);
    CHECK(first.idlePlateVolts == Catch::Approx(220.0).epsilon(0.12));
    CHECK(first.idleCathodeVolts == Catch::Approx(1.6).epsilon(0.12));
    CHECK(second.idlePlateVolts == Catch::Approx(190.0).epsilon(0.12));
    CHECK(second.idleCathodeVolts == Catch::Approx(1.1).epsilon(0.12));
    CHECK(second.idleFollowerVolts == Catch::Approx(190.0).epsilon(0.12));
    CHECK(dsp::solved(amberline.power)->inverterCathodeVolts == Catch::Approx(40.0).epsilon(0.12));
}

TEST_CASE("Foxglove passes what its whole circuit does", "[amps][circuit]")
{
    // Unicord's 1959 drawing solved as one circuit into 16 ohms, tone knobs at 5: dB at the speaker for a volt in
    // a socket, the High Treble channel's volume at 5 alone and the Normal's at 5 alone, each with Presence at 0
    // and at 10. The rows are for a note too quiet to bend anything, so the amp is played 0.22 mV: with Presence
    // at 10 the usual 2.2 mV comes out at 48 V, where this circuit gains 1.5 dB more than it does quietly.
    constexpr float quiet = 0.00005f;
    const double hz[] = {60.0, 100.0, 200.0, 400.0, 1000.0, 2000.0, 4000.0, 8000.0};
    const double treble[] = {41.7, 48.1, 56.1, 62.2, 70.4, 75.4, 77.4, 77.8};
    const double treblePresent[] = {41.7, 48.3, 57.0, 65.2, 77.7, 85.2, 88.2, 88.6};
    const double normal[] = {53.0, 53.9, 53.6, 51.9, 50.4, 48.6, 44.3, 38.7};
    const double normalPresent[] = {52.9, 54.1, 54.5, 54.9, 57.8, 58.4, 55.1, 49.5};
    for (std::size_t i = 0; i < std::size(hz); ++i)
    {
        INFO(hz[i]);
        CHECK(twoVolumeDb("amp.foxglove", hz[i], 5.0f, 0.0f, 0.0f, quiet) == Catch::Approx(treble[i]).margin(1.2));
        CHECK(twoVolumeDb("amp.foxglove", hz[i], 5.0f, 0.0f, 10.0f, quiet) ==
              Catch::Approx(treblePresent[i]).margin(1.2));
        CHECK(twoVolumeDb("amp.foxglove", hz[i], 0.0f, 5.0f, 0.0f, quiet) == Catch::Approx(normal[i]).margin(1.2));
        CHECK(twoVolumeDb("amp.foxglove", hz[i], 0.0f, 5.0f, 10.0f, quiet) ==
              Catch::Approx(normalPresent[i]).margin(1.2));
    }
    const std::pair<float, double> turned[] = {{2.0f, 58.6}, {7.0f, 73.5}, {10.0f, 75.0}};
    for (const auto& [volume, db] : turned)
    {
        INFO(volume);
        CHECK(twoVolumeDb("amp.foxglove", 1000.0, volume, 0.0f, 0.0f, quiet) == Catch::Approx(db).margin(1.2));
    }
}

TEST_CASE("Foxglove's tubes rest where its whole circuit puts them", "[amps][circuit]")
{
    // No voltage chart is printed for this drawing: these are its parts solved together from a 491 V supply.
    const auto& foxglove = ampNamed("amp.foxglove");
    const dsp::TriodeStage treble(foxglove.preamp[0].valve), normal(foxglove.secondValve),
        second(foxglove.preamp[1].valve);
    CHECK(treble.idlePlateVolts == Catch::Approx(203.8).margin(3.0));
    CHECK(treble.idleCathodeVolts == Catch::Approx(1.9).margin(0.1));
    CHECK(normal.idlePlateVolts == Catch::Approx(150.9).margin(3.0));
    CHECK(second.idlePlateVolts == Catch::Approx(162.7).margin(3.0));
    CHECK(second.idleFollowerVolts == Catch::Approx(163.2).margin(3.0));
    const auto power = dsp::solved(foxglove.power);
    CHECK(power->inverterCathodeVolts == Catch::Approx(39.0).margin(1.5));
    // Philips' sheet for a pair into 3.4k has 30 mA in each EL34 at rest, and two pairs share this 1.7k.
    CHECK((power->idleAmps - power->idleScreenAmps) / 4.0 == Catch::Approx(0.030).margin(0.003));
}
