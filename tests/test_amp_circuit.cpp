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
#include <cmath>
#include <numbers>
#include <utility>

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

} // namespace

TEST_CASE("Porchlight passes what its whole circuit does", "[amps][circuit]")
{
    // The AB763 drawing solved as one circuit, every part and all three tubes' stages at once, with the knobs
    // at 5, the reverb off and the tubes' data-sheet capacitances: volts at the speaker for a volt at the
    // socket. The amp works stage by stage, so this is what says the stages were joined up right.
    const auto& porchlight = ampNamed("amp.porchlight");
    const std::pair<double, double> solved[] = {{50.0, 53.5},   {100.0, 55.9},  {200.0, 54.9},  {400.0, 52.2},
                                                {1000.0, 54.2}, {2000.0, 58.8}, {4000.0, 62.7}, {8000.0, 66.3}};
    for (const auto& [hz, db] : solved)
    {
        INFO(hz);
        CHECK(throughDb(porchlight, hz) == Catch::Approx(db).margin(1.2));
    }
    // And over the volume knob, with the pot at CTS's 30% taper: 5%, 13.3%, 55% and all of it.
    const std::pair<float, double> turned[] = {{2.0f, 39.0}, {3.0f, 47.4}, {7.0f, 59.3}, {10.0f, 64.6}};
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

TEST_CASE("Porchlight's springs come back at least as loud as the service manual asks", "[amps][circuit]")
{
    // The manual's reverb test at 1 kHz: 1.9 V on the driver's grid, which is 85 mV of dry note on the third
    // grid, and 80 mV or more on the recovery plate, which the 3.3 nF, the Reverb pot at 10 and the 470k
    // bring to 21 mV there. It gives no most, and nothing else found says how loud the springs are.
    const double heard = springsAgainstDry(ampNamed("amp.porchlight"), 1000.0);
    CHECK(heard > 0.25);
    CHECK(heard < 20.0);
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
    // feedback grid and 9.0 V at the speaker; and 85 W at least into 4 ohms at 5% distortion.
    auto parts = ampNamed("amp.silverbell").power;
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
