// What each amp's drawings print, held on the amp itself: a reference solved from the same misreading
// agrees with the amp and proves nothing about the reading.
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

TEST_CASE("Highmoor has the parts its maker's drawings print", "[amps][circuit][highmoor]")
{
    // The three hand-drawn sheets of July 1979 (preamp, 100 W output, 100 W power supply), each part where
    // SOURCES.md, Highmoor in volts, says it was read; the feedback resistor from the maker's 1995 sheet.
    const auto& amp = ampNamed("amp.highmoor");
    // First tube: 220k on each plate, 1k5 under both cathodes (so 3k to each half) with 100 uF across it.
    CHECK(amp.preamp[0].valve.plateOhms == Catch::Approx(220e3));
    CHECK(amp.preamp[0].valve.cathodeOhms == Catch::Approx(2.0 * 1500.0));
    CHECK(amp.preamp[0].valve.bypassed);
    // 1000p and 22n into the two 470k volumes; the second tube's 100k for both plates, 1k under each cathode
    // and 47n across the Brill one.
    CHECK(amp.pair.feedFarads[0] == Catch::Approx(1000e-12));
    CHECK(amp.pair.feedFarads[1] == Catch::Approx(22e-9));
    CHECK(amp.pair.potOhms == Catch::Approx(470e3));
    CHECK(amp.pair.plateOhms == Catch::Approx(100e3));
    CHECK(amp.pair.cathodeOhms == Catch::Approx(1e3));
    CHECK(amp.pair.otherCathodeOhms == Catch::Approx(1e3));
    CHECK(amp.pair.cathodeFarads == Catch::Approx(47e-9));
    // Tone controls: 1000p then 220p to the top of the 220k Treble; 220k to its foot; 22k on to the 100k
    // Middle with 1000p across it; 100k to two 47n, one to ground and one to the 470k Bass; 22k out to the
    // 220k Master.
    const auto& t = amp.tones;
    CHECK(t.firstFarads == Catch::Approx(1000e-12));
    CHECK(t.trebleFarads == Catch::Approx(220e-12));
    CHECK(t.betweenOhms == Catch::Approx(220e3));
    CHECK(t.treblePotOhms == Catch::Approx(220e3));
    CHECK(t.footOhms == Catch::Approx(22e3));
    CHECK(t.middlePotOhms == Catch::Approx(100e3));
    CHECK(t.middleFarads == Catch::Approx(1000e-12));
    CHECK(t.bassFeedOhms == Catch::Approx(100e3));
    CHECK(t.bassFarads == Catch::Approx(47e-9));
    CHECK(t.bassShuntFarads == Catch::Approx(47e-9));
    CHECK(t.bassPotOhms == Catch::Approx(470e3));
    CHECK(t.outOhms == Catch::Approx(22e3));
    CHECK(amp.masterPotOhms == Catch::Approx(220e3));
    // The pots marked LOG are the volumes, Bass and the Master; Treble, Middle and Presence are marked LIN.
    CHECK(amp.pots == std::array{gear::Taper::audio10, gear::Taper::linear, gear::Taper::audio10, gear::Taper::linear});
    CHECK(amp.masterPot == gear::Taper::audio10);
    CHECK(amp.presencePot == gear::Taper::linear);
    // Third tube: 100k on the plate, 1k5 with nothing across it; 1000p from the plate to the Presence pot.
    CHECK(amp.preamp[1].valve.plateOhms == Catch::Approx(100e3));
    CHECK(amp.preamp[1].valve.cathodeOhms == Catch::Approx(1500.0));
    CHECK_FALSE(amp.preamp[1].valve.bypassed);
    CHECK(amp.presenceLeadFarads == Catch::Approx(1000e-12));
    // The pair: 47n in, 100k from that grid to the steady voltage, 100n from the other grid to the feedback;
    // 82k and 91k on the plates, 22k tail on 2k2; 470 ohm and 10n from the feedback's point to ground; the
    // 100k Presence with 100n to that point and 470 ohm from its wiper to ground.
    const auto& p = amp.power;
    CHECK(p.inputFarads == Catch::Approx(47e-9));
    CHECK(p.inverterLeakOhms == Catch::Approx(100e3));
    CHECK(p.otherGridFarads == Catch::Approx(100e-9));
    CHECK(p.inverterPlateOhms == Catch::Approx(82e3));
    CHECK(p.inverterOtherPlateOhms == Catch::Approx(91e3));
    CHECK(p.tailOhms == Catch::Approx(22e3));
    CHECK(p.tailFootOhms == Catch::Approx(2200.0));
    CHECK(p.feedbackShuntOhms == Catch::Approx(470.0));
    CHECK(p.feedbackShuntFarads == Catch::Approx(10e-9));
    CHECK(p.presencePotOhms == Catch::Approx(100e3));
    CHECK(p.presenceFarads == Catch::Approx(100e-9));
    CHECK(p.presenceStopOhms == Catch::Approx(470.0));
    CHECK(p.feedbackOhms == Catch::Approx(10e3)); // the 1995 sheet: the 1979 scan is cut off through it
    // Output: 47n to each side's 100k, 22k in each grid's lead, four EL34 with 100 ohm on each screen from a
    // line fed through 470 ohm with no capacitor after it; 460 V and -38 V printed.
    CHECK(p.couplingFarads == Catch::Approx(47e-9));
    CHECK(p.leakOhms == Catch::Approx(100e3));
    CHECK(p.stopperOhms == Catch::Approx(22e3));
    CHECK(p.perSide == 2);
    CHECK(p.screenOhms == Catch::Approx(100.0));
    CHECK(p.screenFeedOhms == Catch::Approx(470.0));
    CHECK(p.screenFarads == 0.0);
    CHECK(p.supplyVolts == Catch::Approx(460.0));
    CHECK(p.biasVolts == Catch::Approx(-38.0));
    CHECK(p.reservoirFarads == Catch::Approx(110e-6)); // two 220 uF in series
    CHECK(p.loadOhms == Catch::Approx(16.0));          // the feedback is from the 16 ohm tap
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

TEST_CASE("Larkspur has the parts its maker's sheet prints", "[amps][circuit]")
{
    // The maker's sheet for the reissue, "18 WATT COMBO", issue 2 of 2004: SOURCES.md, Larkspur in volts.
    const auto& amp = ampNamed("amp.larkspur");
    const auto& first = amp.preamp[0].valve;
    CHECK(first.plateOhms == Catch::Approx(100e3));   // R2, on both plates
    CHECK(first.cathodeOhms == Catch::Approx(820.0)); // R1, under both cathodes
    CHECK(first.bypassed);                            // C1
    CHECK(first.twin);                                // pins 6, 7 and 8 beside 1, 2 and 3
    CHECK(first.sourceOhms == 0.0);                   // the socket's tip is on the grid: no 68k on this sheet
    CHECK(amp.inputPasses == 1.0f);                   // R26's 1M is across the socket
    // C15 4n7 to the Volume, C14 10n to the Tone, R27 100K between them, both pots A500K.
    CHECK(amp.volumeAfter == 1);
    CHECK(amp.volumeFeedFarads[0] == Catch::Approx(4.7e-9));
    CHECK(amp.volumeOhms == Catch::Approx(500e3));
    CHECK(amp.toneTopFarads == Catch::Approx(10e-9));
    CHECK(amp.tonePotOhms == Catch::Approx(500e3));
    CHECK(amp.toneLinkOhms == Catch::Approx(100e3));
    const auto& power = amp.power;
    CHECK(power.inputFarads == Catch::Approx(10e-9));            // C2
    CHECK(power.inverterLeakOhms == Catch::Approx(470e3));       // R3, R6
    CHECK(power.otherGridFarads == Catch::Approx(22e-9));        // C3
    CHECK(power.inverterCathodeOhms == Catch::Approx(820.0));    // R5
    CHECK(power.tailOhms == Catch::Approx(56e3));                // R4
    CHECK(power.inverterPlateOhms == Catch::Approx(100e3));      // R19
    CHECK(power.inverterOtherPlateOhms == Catch::Approx(100e3)); // R17
    CHECK(power.platesFarads == 0.0);                            // none on the sheet
    CHECK(power.couplingFarads == Catch::Approx(10e-9));         // C10, C11
    CHECK(power.leakOhms == Catch::Approx(470e3));               // R16, R18
    CHECK(power.stopperOhms == Catch::Approx(8200.0));           // R15, R20
    CHECK(power.cathodeOhms == Catch::Approx(91.0));             // R23
    CHECK(power.cathodeFarads == Catch::Approx(470e-6));         // C13
    CHECK(power.perSide == 1);
    CHECK(power.screenOhms == Catch::Approx(200.0));      // R22's 100R carries both screens
    CHECK(power.screenFeedOhms == Catch::Approx(1500.0)); // R29
    CHECK(power.screenFarads == Catch::Approx(16e-6));
    CHECK(power.reservoirFarads == Catch::Approx(32e-6));
    CHECK(power.loadOhms == Catch::Approx(16.0));
    CHECK(power.feedbackOhms == 0.0); // no feedback
}

TEST_CASE("Rustwater has the parts its maker's sheet prints", "[amps][circuit]")
{
    // The maker's sheet with the parts list, on its Bexleyheath letterhead: SOURCES.md, Rustwater in volts.
    const auto& amp = ampNamed("amp.rustwater");
    // R1 and R2 68K from the two sockets' tips, side by side with the lead in Hi, onto R4 220K to ground.
    CHECK(amp.inputPasses == Catch::Approx(220.0 / (220.0 + 34.0)).margin(0.0005));
    for (const auto& stage : {amp.preamp[0].valve, amp.preamp[1].valve})
    {
        CHECK(stage.plateOhms == Catch::Approx(220e3));    // R6, R11
        CHECK(stage.cathodeOhms == Catch::Approx(2200.0)); // R5, R10
        CHECK(stage.bypassed);                             // C1, C2 47 uF
    }
    CHECK(amp.preamp[0].valve.sourceOhms == Catch::Approx(1.0 / (1.0 / 34e3 + 1.0 / 220e3)).epsilon(0.001));
    CHECK(amp.preamp[1].valve.loadOhms == Catch::Approx(320e3)); // R14 and R17 past C15
    const auto& tone = amp.twoBand;
    CHECK(tone.feedFarads == Catch::Approx(0.068e-6));       // C9
    CHECK(tone.bassFeedOhms == Catch::Approx(100e3));        // R7
    CHECK(tone.bassPotOhms == Catch::Approx(1e6));           // VC1
    CHECK(tone.bassTopFarads == Catch::Approx(2200e-12));    // C10, top to wiper
    CHECK(tone.bassFootFarads == Catch::Approx(0.01e-6));    // C11, wiper to foot
    CHECK(tone.bassFootOhms == Catch::Approx(22e3));         // R8
    CHECK(tone.bassOutOhms == Catch::Approx(100e3));         // R9
    CHECK(tone.trebleTopFarads == Catch::Approx(330e-12));   // C13
    CHECK(tone.treblePotOhms == Catch::Approx(1e6));         // VC2
    CHECK(tone.trebleFootFarads == Catch::Approx(2200e-12)); // C12
    CHECK(tone.volumePotOhms == Catch::Approx(1e6));         // VC3
    CHECK(tone.volumeFarads == Catch::Approx(330e-12));      // C14, top to wiper
    // SW2: C20 and C19 4700 pF, C18 2200 pF, C17 1000 pF, C16 330 pF, one more in the row at each step.
    const std::array<double, 5> row{4700e-12, 4700e-12, 2200e-12, 1000e-12, 330e-12};
    for (std::size_t k = 0; k < row.size(); ++k)
        CHECK(amp.lowCutFarads[k] == Catch::Approx(row[k]));
    const auto& power = amp.power;
    CHECK(power.inputFarads == Catch::Approx(0.068e-6));       // C15
    CHECK(power.driverLeadOhms == Catch::Approx(100e3));       // R14
    CHECK(power.driverLeakOhms == Catch::Approx(220e3));       // R17
    CHECK(power.driverPlateOhms == Catch::Approx(390e3));      // R16
    CHECK(power.driverPlateFarads == Catch::Approx(1000e-12)); // C21, across R16
    CHECK(power.driverCathodeOhms == Catch::Approx(1500.0));   // R19
    CHECK(power.drivePotOhms == Catch::Approx(1000.0));        // VC4, 1K lin
    CHECK(power.driveFarads == Catch::Approx(0.47e-6));        // C22, from its wiper to ground
    CHECK(power.feedbackOhms == Catch::Approx(15e3));          // R18, from the 16 ohm tap
    CHECK(power.inverterPlateOhms == Catch::Approx(100e3));    // R21
    CHECK(power.inverterCathodeOhms == Catch::Approx(100e3));  // R20
    CHECK(power.tailOhms == 0.0);
    CHECK(power.inverterLeakOhms == 0.0);                   // its grid is on the plate before it
    CHECK(power.couplingFarads == Catch::Approx(0.068e-6)); // C23, C24
    CHECK(power.leakOhms == Catch::Approx(220e3));          // R22, R23
    CHECK(power.stopperOhms == Catch::Approx(2200.0));      // R24 to R27
    CHECK(power.screenOhms == Catch::Approx(1000.0));       // R35 to R38
    CHECK(power.perSide == 2);
    CHECK(power.reservoirFarads == Catch::Approx(50e-6)); // C25 and C26, 100 uF each, in a row
    CHECK(power.loadOhms == Catch::Approx(16.0));
    // Printed on the sheet of 10th Jan 1974: A 480, B 470, 370 and 330 on the small tubes, bias -39.
    CHECK(power.supplyVolts == 480.0);
    CHECK(power.screenDropVolts == 10.0);
    CHECK(power.biasVolts == -39.0);
    CHECK(power.driverSupplyVolts == 370.0);
    CHECK(power.inverterSupplyVolts == 370.0);
    CHECK(amp.preamp[0].valve.supplyVolts == 330.0);
    CHECK(amp.preamp[1].valve.supplyVolts == 330.0);
}

TEST_CASE("Dustbowl has the parts its maker's sheet prints", "[amps][circuit]")
{
    // The maker's hand-drawn sheet, "AMPLIFIERS MODEL NOS. 510-24", Channel 1: SOURCES.md, Dustbowl in volts.
    const auto& amp = ampNamed("amp.dustbowl");
    // The REGULAR socket: 100K from its tip to the grid, 470K from the grid to ground, nothing else on it.
    CHECK(amp.inputPasses == Catch::Approx(470.0 / 570.0).margin(1.0e-4));
    const auto& first = amp.preamp[0].valve;
    CHECK(first.plateOhms == Catch::Approx(270e3));
    CHECK(first.cathodeOhms == Catch::Approx(2200.0));
    CHECK_FALSE(first.bypassed); // no capacitor under pin 8
    // Above the 270K is a node with .05 to ground and 100K on to the supply: below the pitch those two set,
    // the plate works into 370K. What that adds, and where, is this stage's own solve with and without.
    auto intoBoth = first;
    intoBoth.supplyVolts = amp.power.inverterSupplyVolts;
    intoBoth.plateOhms = 270e3 + 100e3;
    const double more = dsp::TriodeStage(intoBoth).gain / dsp::TriodeStage(first).gain;
    CHECK(amp.preamp[0].shelfDb == Catch::Approx(-20.0 * std::log10(more)).margin(0.01));
    CHECK(amp.preamp[0].shelfHz ==
          Catch::Approx(370.0 / 270.0 / more / (2.0 * std::numbers::pi * 100e3 * 0.05e-6)).epsilon(0.01));
    CHECK_FALSE(first.twin); // the other half is Channel 2's, on its own resistors
    // .005 to the top of the 500K Volume, .0005 from its top to its wiper, 270K from the wiper to the next grid,
    // where the other channel's 270K, the 500K Tone and .0005 to ground hang; .005 from the Tone's wiper to ground.
    CHECK(amp.volumeAfter == 1);
    CHECK(amp.volumeFeedFarads[0] == Catch::Approx(5e-9));
    CHECK(amp.volumeOhms == Catch::Approx(500e3));
    CHECK(amp.brightFarads == Catch::Approx(500e-12f));
    CHECK(amp.mixerOhms == Catch::Approx(270e3));
    CHECK(amp.tonePotOhms == Catch::Approx(500e3));
    CHECK(amp.toneFootFarads == Catch::Approx(5e-9));
    CHECK(amp.toneTopFarads == 0.0);
    CHECK(amp.toneLinkOhms == 0.0);
    CHECK(amp.mixedGridFarads > 500e-12); // the sheet's capacitor, and the tube's own on top
    // V2 pins 1, 2, 3: 270K, 2200 with .05 across it, straight to the first power tube through .01.
    const auto& second = amp.preamp[1].valve;
    CHECK(second.plateOhms == Catch::Approx(270e3));
    CHECK(second.cathodeOhms == Catch::Approx(2200.0));
    CHECK(second.loadOhms == 0.0); // its load is the power stage's to count
    // The .05 across the 2200: with nothing on the plate the stage gains this much less below the capacitor's
    // corner, and its plate looks like this much more, which stands in the plate's lead with a capacitor of
    // its own that turns at the same pitch.
    auto bare = second;
    bare.bypassed = false;
    bare.sourceOhms = 0.0;
    auto capped = bare;
    capped.bypassed = true;
    const dsp::TriodeStage low(bare), high(capped);
    const double step = high.gain / low.gain, cathodeSeconds = 2200.0 * 0.05e-6;
    CHECK(amp.preamp[1].shelfDb == Catch::Approx(20.0 * std::log10(step)).margin(0.01));
    CHECK(amp.preamp[1].shelfHz == Catch::Approx(step / (2.0 * std::numbers::pi * cathodeSeconds)).epsilon(0.01));
    CHECK(amp.power.sourceRiseOhms == Catch::Approx(low.outputOhms - high.outputOhms).epsilon(0.01));
    CHECK(amp.power.sourceRiseOhms * amp.power.sourceRiseFarads == Catch::Approx(cathodeSeconds / step).epsilon(0.01));
    const auto& power = amp.power;
    CHECK(power.couplingFarads == Catch::Approx(10e-9));
    // That grid's leak is 270K and 12K in a row, and the 12K's top is V2 pin 7.
    CHECK(power.leakOhms == Catch::Approx(270e3 + 12e3));
    CHECK(power.tapOhms == Catch::Approx(12e3));
    // V2 pins 6, 7, 8: 270K, 3900 with nothing across it, .01 to the second power tube and 470K to ground.
    CHECK(power.inverterOtherPlateOhms == Catch::Approx(270e3));
    CHECK(power.inverterCathodeOhms == Catch::Approx(3900.0));
    CHECK(power.otherLeakOhms == Catch::Approx(470e3));
    CHECK(power.stopperOhms == 0.0);  // none
    CHECK(power.screenOhms == 0.0);   // the screens are on their node with no resistor of their own
    CHECK(power.feedbackOhms == 0.0); // no feedback
    CHECK(power.feedback == 0.0);
    CHECK(power.platesFarads == 0.0);
    CHECK(power.driver == nullptr);
    CHECK(power.tube == &dsp::sixtyNineSeventyThree);
    CHECK(power.perSide == 1);
    CHECK(power.cathodeOhms == Catch::Approx(250.0)); // 250, 7 W
    CHECK(power.cathodeFarads == Catch::Approx(35e-6));
    CHECK(power.screenFeedOhms == Catch::Approx(1000.0)); // 1K, 1 W
    CHECK(power.screenFarads == Catch::Approx(10e-6));
    CHECK(power.reservoirFarads == Catch::Approx(20e-6));
    for (std::size_t pot = 0; pot < 2; ++pot) // volume, tone: the sheet names no taper
        CHECK(amp.pots[pot] == gear::Taper::audio10);
}

TEST_CASE("Redline has the parts its maker's sheet prints", "[amps][circuit]")
{
    // The maker's sheet for the 100 W head, issue 3 of 6-6-88, its lead channel: SOURCES.md, Redline in volts.
    const auto& amp = ampNamed("amp.redline");
    CHECK(amp.inputHighPassHz == Catch::Approx(1.0 / (2.0 * 3.14159265 * 0.047e-6 * 1e6)).epsilon(0.01)); // C2, R2
    const auto &first = amp.preamp[0].valve, &second = amp.preamp[1].valve, &last = amp.preamp[3].valve;
    CHECK(first.sourceOhms == Catch::Approx(68e3));    // R25
    CHECK(first.plateOhms == Catch::Approx(100e3));    // R26
    CHECK(first.cathodeOhms == Catch::Approx(2700.0)); // R1
    const auto& pot = amp.gainPot;
    CHECK(pot.cathodeFarads == Catch::Approx(0.68e-6)); // C1
    CHECK(pot.plateFarads == Catch::Approx(47e-12));    // C33, plate to cathode
    CHECK(pot.feedFarads == Catch::Approx(0.022e-6));   // C3
    CHECK(pot.potOhms == Catch::Approx(1e6));           // VR1, 1M LOG
    CHECK(pot.brightFarads == Catch::Approx(1000e-12)); // C5, top to wiper
    CHECK(pot.leadOhms == Catch::Approx(100e3));        // R27
    CHECK(pot.leakOhms == Catch::Approx(220e3));        // R6
    CHECK(amp.pots[0] == gear::Taper::audio10);
    CHECK(second.plateOhms == Catch::Approx(100e3));    // R28
    CHECK(second.cathodeOhms == Catch::Approx(1500.0)); // R3
    const auto& lead = amp.lead;
    CHECK(lead.plateFarads == Catch::Approx(470e-12)); // C19, across R28
    CHECK(lead.cathodeFarads == Catch::Approx(10e-6)); // C4
    CHECK(lead.leadFarads == Catch::Approx(0.022e-6)); // C20
    CHECK(lead.plateLoadOhms == Catch::Approx(220e3)); // R7
    CHECK(lead.feedOhms == Catch::Approx(47e3));       // R29
    CHECK(lead.diodesUp == 2);                         // D1 and D2 in a row after the lamps
    CHECK(lead.diodesDown == 1);                       // D3 the other way
    CHECK(lead.lamp == &dsp::redLamp);                 // LED2, LED3 back to back
    CHECK(lead.diode == &dsp::oneN4007);
    CHECK(lead.clipFarads == Catch::Approx(1000e-12));      // C21
    CHECK(lead.volumePotOhms == Catch::Approx(220e3));      // VR2, 220K LIN
    CHECK(lead.gridOhms == Catch::Approx(47e3));            // R11
    CHECK(lead.gridLeakOhms == Catch::Approx(110e3));       // R10 100k and R8 10k in a row
    CHECK(lead.clampOhms == Catch::Approx(47e3));           // R9, to D4 and D5 back to back
    CHECK(lead.clampFarads == Catch::Approx(2200e-12));     // C6
    CHECK(lead.feedbackOhms == Catch::Approx(1e6));         // R12
    CHECK(lead.valve.plateOhms == Catch::Approx(100e3));    // R35
    CHECK(lead.valve.cathodeOhms == Catch::Approx(1500.0)); // R32
    CHECK_FALSE(lead.valve.bypassed);
    CHECK(lead.passes == Catch::Approx(10.0 / 110.0)); // R34 100k onto R33 10k
    CHECK(last.sourceOhms == Catch::Approx(100e3 * 10e3 / 110e3));
    CHECK(last.plateOhms == Catch::Approx(220e3));   // R38
    CHECK(last.cathodeOhms == Catch::Approx(470.0)); // R37
    CHECK_FALSE(last.bypassed);
    const auto& tone = amp.tandem;
    CHECK(tone.feedFarads == Catch::Approx(0.1e-6));       // C27
    CHECK(tone.bassPotOhms == Catch::Approx(1e6));         // VR6, both halves 1M LOG
    CHECK(tone.bassFootOhms == Catch::Approx(100e3));      // R16
    CHECK(tone.pastFarads == Catch::Approx(4700e-12));     // C26
    CHECK(tone.linkOhms == Catch::Approx(100e3));          // R13
    CHECK(tone.trebleFarads == Catch::Approx(220e-12));    // C8
    CHECK(tone.treblePotOhms == Catch::Approx(220e3));     // VR4, 220K LIN
    CHECK(tone.middleTopFarads == Catch::Approx(470e-12)); // C11
    CHECK(tone.middlePotOhms == Catch::Approx(100e3));     // VR5, 100K LOG
    CHECK(tone.middleFarads == Catch::Approx(0.01e-6));    // C10, to its wiper
    CHECK(tone.lowFarads == Catch::Approx(0.1e-6));        // C9
    CHECK(tone.lowOhms == Catch::Approx(10e3));            // R14
    CHECK(tone.footFarads == Catch::Approx(2200e-12));     // C7
    CHECK(tone.footOhms == Catch::Approx(100e3));          // R15
    CHECK(tone.masterPotOhms == Catch::Approx(1e6));       // VR3, 1M LOG
    CHECK(amp.pots[1] == gear::Taper::linear);
    const auto& power = amp.power;
    CHECK(power.inputFarads == Catch::Approx(0.022e-6));         // C28
    CHECK(power.inverterLeakOhms == Catch::Approx(1e6));         // R39, R41
    CHECK(power.otherGridFarads == Catch::Approx(0.1e-6));       // C29
    CHECK(power.inverterPlateOhms == Catch::Approx(82e3));       // R45
    CHECK(power.inverterOtherPlateOhms == Catch::Approx(100e3)); // R46
    CHECK(power.inverterCathodeOhms == Catch::Approx(470.0));    // R40
    CHECK(power.tailOhms == Catch::Approx(10e3));                // R17
    CHECK(power.tailFootOhms == Catch::Approx(4700.0));          // R20
    CHECK(power.presenceFarads == Catch::Approx(0.1e-6));        // C14
    CHECK(power.presencePotOhms == Catch::Approx(22e3));         // VR7, 22K LIN
    CHECK(amp.presencePot == gear::Taper::linear);
    CHECK(power.feedbackOhms == Catch::Approx(100e3)); // R44, from the 4 ohm tap
    CHECK(power.feedbackTurns == Catch::Approx(0.5));
    CHECK(power.couplingFarads == Catch::Approx(0.022e-6)); // C30, C31
    CHECK(power.leakOhms == Catch::Approx(220e3));          // R21, R22
    CHECK(power.platesFarads == Catch::Approx(47e-12));     // C15
    CHECK(power.stopperOhms == Catch::Approx(5600.0));      // R58 to R61
    CHECK(power.screenOhms == Catch::Approx(1000.0));       // R53 to R56
    CHECK(power.perSide == 2);
    CHECK(power.reservoirFarads == Catch::Approx(100e-6)); // C36, "2x 50u" side by side
    CHECK(power.screenFarads == Catch::Approx(50e-6));
}
