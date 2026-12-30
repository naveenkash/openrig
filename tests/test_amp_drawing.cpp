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
