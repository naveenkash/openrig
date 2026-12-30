// What each amp's drawings print, held on the amp itself: a reference solved from the same misreading
// agrees with the amp and proves nothing about the reading.
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

using namespace openrig;
using namespace openrig::test;

TEST_CASE("Parts that were once left out or misread are the ones each drawing prints", "[amps][circuit]")
{
    // Each of these was wrong in an amp that passed its circuit test, because the reference solved the same
    // misreading (SOURCES.md has the drawing each figure is on).
    for (const char* type : {"amp.bramble", "amp.amberline", "amp.foxglove"})
    {
        INFO(type); // 47 pF from one inverter plate to the other
        CHECK(ampNamed(type).power.platesFarads == Catch::Approx(47e-12));
    }
    CHECK(ampNamed("amp.tarpit").power.platesFarads == Catch::Approx(270e-12));
    // The July 1970 drawing: 250k Treble, 25k Middle, 33k and 500 pF.
    const auto& lead = ampNamed("amp.foxglove").stack;
    CHECK(lead.R1 == Catch::Approx(250e3));
    CHECK(lead.R3 == Catch::Approx(25e3));
    CHECK(lead.R4 == Catch::Approx(33e3));
    CHECK(lead.C1 == Catch::Approx(500e-12));
    // The second 0.022 goes to the Mid Range pot's wiper, as on the amps it was copied from.
    CHECK(ampNamed("amp.tarpit").stack.midAtWiper);
    // What the tone controls measure from the inverter's grid at 1 kHz, knobs at 5 (SOURCES.md, What feeds
    // the phase inverter's grid). All three once had an unsourced 70k and a pushed note fell 10 dB.
    CHECK(ampNamed("amp.amberline").power.inverterSourceOhms == Catch::Approx(127e3));
    CHECK(ampNamed("amp.bramble").power.inverterSourceOhms == Catch::Approx(128e3));
    CHECK(ampNamed("amp.foxglove").power.inverterSourceOhms == Catch::Approx(111e3));
    // Marshall's own sheet for the 1960s amp prints 100 pF across the first volume; 500 pF is a later amp's.
    CHECK(ampNamed("amp.amberline").brightFarads == Catch::Approx(100e-12));
    // Both volumes 1M AUD. on the layout.
    CHECK(ampNamed("amp.bramble").pots[0] == gear::Taper::audio10);
    // The 1M at the sockets is across socket 1, before the two 68k: the grid has all of the lead's voltage.
    // Only the amp with 68k and then 1M at the grid itself divides it.
    for (const char* type : {"amp.porchlight", "amp.silverbell", "amp.lamplight", "amp.hearthlight", "amp.littleember",
                             "amp.haystack", "amp.bramble", "amp.amberline", "amp.foxglove"})
    {
        INFO(type);
        CHECK(ampNamed(type).inputPasses == 1.0f);
    }
    CHECK(ampNamed("amp.tarpit").inputPasses == Catch::Approx(1e6 / (1e6 + 68e3)).margin(0.001));
    // The inverter's other grid: 0.1 uF to the feedback and 1M to the tail, on all six drawings with this pair.
    for (const char* type :
         {"amp.porchlight", "amp.silverbell", "amp.amberline", "amp.bramble", "amp.foxglove", "amp.tarpit"})
    {
        INFO(type);
        CHECK(ampNamed(type).power.otherGridFarads == Catch::Approx(0.1e-6));
        CHECK(ampNamed(type).power.inverterLeakOhms == Catch::Approx(1e6));
    }
}

TEST_CASE("Lamplight's Intensity is the linear pot its layout marks", "[amps][circuit]")
{
    // Fender's AA1164 layout and schematic both mark the pot 250K-L. With half of its track behind the wiper
    // the grids sway 0.67 of what they do at 10 (SOURCES.md, Lamplight's tremolo), and a quiet note's sway
    // in dB follows the grids' volts to within a tenth (5.4 dB for 12 V, 2.4 dB for 5 V).
    const auto swayDb = [](float intensity) {
        gear::AmpBlock amp(ampNamed("amp.lamplight"));
        set(amp, "gain", 2.0f);
        set(amp, "reverb", 0.0f);
        set(amp, "speed", 5.0f);
        set(amp, "intensity", intensity);
        Runner r(amp);
        auto x = sine(600.0, 0.002f, 3.0);
        r.run(x);
        std::vector<double> out;
        for (double from = 1.0; from + 1.0 / 600.0 <= 3.0; from += 1.0 / 600.0)
            out.push_back(toneBetween(x, 0, 600.0, from, from + 1.0 / 600.0));
        const auto [low, high] = std::ranges::minmax(out);
        return 20.0 * std::log10(high / low);
    };
    const double full = swayDb(10.0f);
    CHECK(full > 3.0);
    CHECK(swayDb(5.0f) / full == Catch::Approx(0.67).margin(0.07));
}

TEST_CASE("Chimewood has the parts its maker's two sheets print", "[amps][circuit]")
{
    // The amplifier's sheet (issue 4, 1964) and the Top Boost unit's (issue 3, 1965): SOURCES.md, Chimewood in
    // volts, says which part is on which.
    const auto& amp = ampNamed("amp.chimewood");
    const auto& first = amp.preamp[0].valve;
    CHECK(first.plateOhms == Catch::Approx(220e3));
    CHECK(first.cathodeOhms == Catch::Approx(3000.0)); // 1.5k under both halves
    CHECK(first.bypassed);
    CHECK(first.sourceOhms == Catch::Approx(34e3)); // the sockets' two 68k
    // 500 pF into a 500k volume, and the unit's 100 pF from the wiper to the pot's foot.
    CHECK(amp.volumeAfter == 1);
    CHECK(amp.volumeFeedFarads[0] == Catch::Approx(500e-12));
    CHECK(amp.volumeOhms == Catch::Approx(500e3));
    CHECK(amp.volumeFootFarads == Catch::Approx(100e-12));
    const auto& boost = amp.preamp[1].valve;
    CHECK(boost.plateOhms == Catch::Approx(100e3));
    CHECK(boost.cathodeOhms == Catch::Approx(1500.0));
    CHECK(boost.bypassed);
    CHECK(boost.followerOhms == Catch::Approx(56e3));
    // The tone controls: 50 pF, 100k, two 0.022 uF, two 1M pots and 10k, the Bass pot's far end at ground.
    CHECK(amp.stackAfter == 2);
    CHECK(amp.stack.C1 == Catch::Approx(50e-12));
    CHECK(amp.stack.R4 == Catch::Approx(100e3));
    CHECK(amp.stack.C2 == Catch::Approx(22e-9));
    CHECK(amp.stack.C3 == Catch::Approx(22e-9));
    CHECK(amp.stack.R1 == Catch::Approx(1e6));
    CHECK(amp.stack.R2 == Catch::Approx(1e6));
    CHECK(amp.stack.R3 == Catch::Approx(20e3)); // no Middle knob: the 10k is this at noon
    CHECK(amp.stack.bassFootGrounded);
    CHECK(amp.stackMixOhms == Catch::Approx(220e3));
    const auto& power = amp.power;
    CHECK(power.inverterPlateOhms == Catch::Approx(100e3));
    CHECK(power.inverterOtherPlateOhms == Catch::Approx(100e3));
    CHECK(power.inverterCathodeOhms == Catch::Approx(1200.0));
    CHECK(power.tailOhms == Catch::Approx(47e3));
    CHECK(power.inputFarads == Catch::Approx(0.047e-6));
    CHECK(power.otherGridFarads == Catch::Approx(0.047e-6));
    CHECK(power.inverterLeakOhms == Catch::Approx(1e6));
    CHECK(power.platesFarads == 0.0); // none on the sheet
    CHECK(power.couplingFarads == Catch::Approx(0.15e-6));
    CHECK(power.leakOhms == Catch::Approx(220e3));
    CHECK(power.stopperOhms == Catch::Approx(1500.0));
    CHECK(power.cathodeOhms == Catch::Approx(50.0)); // issue 4: "was 80"
    CHECK(power.cathodeFarads == Catch::Approx(250e-6));
    CHECK(power.perSide == 2);
    CHECK(power.screenOhms == Catch::Approx(100.0));
    CHECK(power.primaryOhms == Catch::Approx(4000.0));
    CHECK(power.loadOhms == Catch::Approx(16.0));
    CHECK(power.feedbackOhms == 0.0); // no feedback
    CHECK(power.reservoirFarads == Catch::Approx(16e-6));
    CHECK(power.screenFarads == Catch::Approx(16e-6));
    // Cut: 4.7 nF and a 250k pot from one power tube's grid lead to the other's, nothing across the pot.
    REQUIRE(amp.cut != nullptr);
    CHECK(amp.cut->potOhms == Catch::Approx(250e3));
    CHECK(amp.cut->farads == Catch::Approx(4.7e-9));
    // Every pot is marked LOG.
    for (std::size_t pot = 0; pot < 3; ++pot) // volume, treble, bass
        CHECK(amp.pots[pot] == gear::Taper::audio10);
}
