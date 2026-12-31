// The crunch amps. The notes say what each circuit
// does; SOURCES.md has the drawings, and which numbers are estimates.
#include "gear/amps/AmpBlock.h"
#include "gear/amps/AmpStacks.h"

namespace openrig::gear {

using namespace stacks;

namespace {
// clang-format off: one amp is six short lines, not thirty
const std::vector<AmpModel> models{
    // The JTM45 drawing in volts (SOURCES.md, Amberline): Bramble's circuit with a 12AX7 first, 500 pF across the
    // first volume and across its mixing resistor, KT66s with a resistor their screens share, and a 16 ohm tap.
    {.type = "amp.amberline", .name = "Amberline", .group = "Crunch",
     .description = "Mid-rich crunch that cleans up with your guitar's volume.", .defaultCab = "cab.vintage412",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f, .brightFarads = 100.0e-12f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 47700.0f, .valve = {&dsp::twelveAX7, 310.0, 100e3, 1640.0, true, 0.0, 34e3}},
         {.couplingHz = 1.0f, .darkHz = 40000.0f, .valve = {&dsp::twelveAX7, 310.0, 100e3, 820.0, false, 50e3, 150e3, 100e3}}}},
     .stackAfter = 2, .volumeAfter = 1, .mixerOhms = 270e3, .mixerFarads = 500e-12,
     .volumeFeedFarads = {0.02e-6, 0.02e-6}, .mixedGridFarads = 71e-12, .stack = earlyBritish, .secondInput = &stacks::bassmanNormal,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 380.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 10e3, .inverterSourceOhms = 127e3,
               .inputFarads = 0.02e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6, .platesFarads = 47e-12,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 0.0, .biasVolts = -45.0,
               .tube = &dsp::kt66, .supplyVolts = 450.0, .screenOhms = 470.0,
               .screenDropVolts = 10.0, .screenFeedOhms = 1000.0, .screenFarads = 32e-6, .primaryOhms = 7371.0,
               .primaryWindingOhms = 84.88, .secondaryWindingOhms = 0.58, .loadOhms = 16.0,
               .tailFootOhms = 5e3, .feedbackOhms = 27e3, .presenceFarads = 0.1e-6,
               .supplyOhms = 425.0, .reservoirFarads = 32e-6},
     .pots = {Taper::audio10, Taper::linear, Taper::audio10, Taper::linear}, .presenceHz = 3200.0f, .depthHz = 95.0f,
     .outputDb = -42.7f,
     .panel = "presence bass middle treble gain=Loudness_1 volume2=Loudness_2"},
    // The maker's two sheets in volts (SOURCES.md, Chimewood): a 12AX7 half, 500 pF into the 500k volume, the Top
    // Boost unit's triode with its other half following it into the tone controls, 220k to a long-tailed pair
    // with no feedback, and four EL84s on one 50 ohm cathode resistor into 4k. The Top Boost triode's own grid
    // capacitance is in the volume's network; the low-pass after it is the inverter's grid, 36 pF against 148k.
    {.type = "amp.chimewood", .name = "Chimewood", .group = "Crunch",
     .description = "Chiming, ringing upper mids that compress sweetly when driven.", .defaultCab = "cab.chime212",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 38200.0f, .valve = {&dsp::twelveAX7, 290.0, 220e3, 3000.0, true, 0.0, 34e3}},
         {.couplingHz = 1.0f, .darkHz = 29500.0f, .valve = {&dsp::twelveAX7, 290.0, 100e3, 1500.0, true, 110e3, 208e3, 56e3}}}},
     .stackAfter = 2, .volumeAfter = 1, .volumeFeedFarads = {500e-12, 0.0}, .volumeOhms = 500e3, .volumeFootFarads = 100e-12,
     .stackMixOhms = 220e3, .mixedGridFarads = 70e-12, .stack = chime, .cut = &stacks::chimeCut,
     .secondChannel = &stacks::chimeNormal, .vibratoChannel = &stacks::chimeVibrato,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 292.0, .inverterPlateOhms = 100e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 1200.0, .tailOhms = 47e3, .inverterSourceOhms = 148e3,
               .inputFarads = 0.047e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.047e-6,
               .couplingFarads = 0.15e-6, .leakOhms = 220e3, .stopperOhms = 1500.0,
               .cathodeOhms = 50.0, .cathodeFarads = 250e-6,
               .tube = &dsp::el84, .perSide = 2, .supplyVolts = 335.0, .screenOhms = 100.0,
               .screenDropVolts = 15.0, .screenFeedOhms = 500.0, .screenFarads = 16e-6, .primaryOhms = 4000.0,
               .primaryWindingOhms = 140.67, .secondaryWindingOhms = 0.72, .loadOhms = 16.0,
               .supplyOhms = 245.0, .reservoirFarads = 16e-6},
     .pots = {Taper::audio10, Taper::audio10, Taper::audio10, Taper::linear}, .presenceHz = 4500.0f, .depthHz = 120.0f,
     .outputDb = -42.8f,
     .panel = "vibspeed=Speed vibmode=Vib-Trem volume3=Vib-Trem_Volume volume2=Normal_Volume gain=Brilliant_Volume treble bass cut vibrato=Foot_Switch"},
    // The 5F6-A drawing in volts (SOURCES.md, Bramble): a 12AY7, the two volumes and their mixing resistors, a
    // 12AX7 with its other half following it to feed the tone controls, a long-tailed pair with the Presence
    // pot under its tail, and two 5881s on a tube rectifier into four tens.
    {.type = "amp.bramble", .name = "Bramble", .group = "Crunch",
     .description = "Raw, early breakup with a loose, woolly low end.", .defaultCab = "cab.open410",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f, .brightFarads = 100.0e-12f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 93000.0f, .valve = {&dsp::twelveAY7, 325.0, 100e3, 1640.0, true, 0.0, 34e3}},
         {.couplingHz = 1.0f, .darkHz = 40000.0f, .valve = {&dsp::twelveAX7, 325.0, 100e3, 820.0, false, 50e3, 150e3, 100e3}}}},
     .stackAfter = 2, .volumeAfter = 1, .mixerOhms = 270e3,
     .volumeFeedFarads = {0.02e-6, 0.02e-6}, .mixedGridFarads = 71e-12, .stack = tweedCrunch, .secondInput = &stacks::bassmanNormal,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 385.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 10e3, .inverterSourceOhms = 128e3,
               .inputFarads = 0.02e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6, .platesFarads = 47e-12,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 0.0, .biasVolts = -48.0,
               .tube = &dsp::sixL6, .supplyVolts = 432.0, .screenOhms = 470.0,
               .screenDropVolts = 2.0, .screenFeedOhms = 108.0, .screenFarads = 20e-6, .primaryOhms = 4000.0,
               .primaryWindingOhms = 89.43, .secondaryWindingOhms = 0.18, .loadOhms = 2.0,
               .speaker = stacks::fourAlnicoTens,
               .tailFootOhms = 5e3, .feedbackOhms = 27e3, .presenceFarads = 0.1e-6,
               .supplyOhms = 300.0, .reservoirFarads = 40e-6},
     .pots = {Taper::audio10, Taper::linear, Taper::audio10, Taper::linear}, .presenceHz = 2600.0f, .depthHz = 85.0f,
     .outputDb = -36.1f,
     .panel = "presence middle bass treble gain=Vol._Bright volume2=Vol._Normal"},
    // The 1959's drawing in volts (SOURCES.md, Foxglove): each input has its own half of the first tube, the
    // High Treble one on 2.7k and 0.68 uF with 2.2 nF after it; four EL34s into 1.7k.
    {.type = "amp.foxglove", .name = "Foxglove", .group = "Crunch",
     .description = "Loud, open rock stack: thick lows, a sharp pick attack and a bark in the mids.", .defaultCab = "cab.vintage412",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f, .brightFarads = 5.0e-9f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 47700.0f, .shelfHz = 233.7f, .shelfDb = 8.61f, .valve = {&dsp::twelveAX7, 272.0, 100e3, 2700.0, true, 0.0, 34e3}},
         {.couplingHz = 1.0f, .darkHz = 40000.0f, .shelfHz = 430.0f, .shelfDb = 3.56f, .valve = {&dsp::twelveAX7, 291.0, 100e3, 820.0, true, 50e3, 250e3, 100e3}}}},
     .stackAfter = 2, .volumeAfter = 1, .mixerOhms = 470e3, .mixerFarads = 500e-12,
     .volumeFeedFarads = {0.0022e-6, 0.022e-6}, .mixedGridFarads = 104e-12,
     .secondValve = {&dsp::twelveAX7, 272.0, 100e3, 820.0, true, 0.0, 34e3},
     .stack = fourInputLead, .secondInput = &stacks::bassmanNormal,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 340.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 10e3, .inverterSourceOhms = 111e3,
               .inputFarads = 0.022e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6, .platesFarads = 47e-12,
               .couplingFarads = 0.022e-6, .leakOhms = 220e3, .stopperOhms = 5600.0, .biasVolts = -46.0,
               .tube = &dsp::el34, .perSide = 2, .supplyVolts = 491.0, .screenOhms = 1000.0,
               .screenDropVolts = 3.0, .screenFeedOhms = 105.0, .screenFarads = 50e-6, .primaryOhms = 1700.0,
               .primaryWindingOhms = 31.92, .secondaryWindingOhms = 0.32, .loadOhms = 16.0,
               .tailFootOhms = 5e3, .feedbackOhms = 47e3, .presenceFarads = 0.1e-6,
               .supplyOhms = 130.0, .reservoirFarads = 50e-6},
     .pots = {Taper::audio10, Taper::linear, Taper::audio10, Taper::linear}, .presenceHz = 3400.0f, .depthHz = 80.0f,
     .outputDb = -47.1f,
     .panel = "presence bass middle treble gain=Loudness_1 volume2=Loudness_2"},
    // The 120 W head's drawing in volts (SOURCES.md, Rustwater in volts): one half of a tube, Bass and Treble
    // ending on the volume, the other half, a six-way switch of capacitors, then a stage straight on the
    // splitter's grid with the speaker fed back under it, and four EL34s.
    {.type = "amp.rustwater", .name = "Rustwater", .group = "Crunch",
     .description = "Thick, fuzzy midrange for slow, heavy riffs.", .defaultCab = "cab.slant412",
     .inputHighPassHz = 5.0f, .inputPasses = 0.866f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 53000.0f, .valve = {&dsp::twelveAX7, 330.0, 220e3, 2200.0, true, 0.0, 29.45e3}},
         {.couplingHz = 1.0f, .darkHz = 1.0e6f, .valve = {&dsp::twelveAX7, 330.0, 220e3, 2200.0, true, 320e3, 90e3}}}},
     .stackAfter = 1,
     .twoBand = {.feedFarads = 0.068e-6, .bassFeedOhms = 100e3, .bassPotOhms = 1e6, .bassTopFarads = 2200e-12,
                 .bassFootFarads = 0.01e-6, .bassFootOhms = 22e3, .bassOutOhms = 100e3, .trebleTopFarads = 330e-12,
                 .treblePotOhms = 1e6, .trebleFootFarads = 2200e-12, .volumePotOhms = 1e6, .volumeFarads = 330e-12,
                 .gridFarads = 116e-12},
     .lowCutFarads = {4700e-12, 4700e-12, 2200e-12, 1000e-12, 330e-12},
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 370.0, .inverterPlateOhms = 100e3, .inverterCathodeOhms = 100e3,
               .inputFarads = 0.068e-6,
               .driver = &dsp::twelveAX7, .driverSupplyVolts = 370.0, .driverPlateOhms = 390e3, .driverCathodeOhms = 1500.0,
               .driverPlateFarads = 1000e-12, .driverLeadOhms = 100e3, .driverLeakOhms = 220e3, .driverGridFarads = 1.7e-12,
               .drivePotOhms = 1e3, .driveFarads = 0.47e-6,
               .couplingFarads = 0.068e-6, .leakOhms = 220e3, .stopperOhms = 2200.0, .biasVolts = -39.0,
               .tube = &dsp::el34, .perSide = 2, .supplyVolts = 480.0, .screenOhms = 1000.0, .screenDropVolts = 10.0,
               .primaryOhms = 1850.0, .loadOhms = 16.0, .feedbackOhms = 15e3, .reservoirFarads = 50e-6},
     .pots = {Taper::audio10, Taper::audio10, Taper::audio10, Taper::linear}, .presenceHz = 2400.0f, .depthHz = 75.0f,
     .outputDb = -48.8f,
     .panel = "lowcut=F.A.C. bass=Hz treble=Khz presence=H.F._Drive gain"},
    // The 5F1's drawing in volts (SOURCES.md, Little Ember): one triode, the volume, a second triode with the
    // speaker's voltage fed back to its cathode, and one 6V6GT into a transformer small enough to lose the lows.
    {.type = "amp.littleember", .name = "Little Ember", .group = "Crunch",
     .description = "A tiny practice amp turned right up: boxy, rude and full of character.", .defaultCab = "cab.practice108",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 1, .preamp = {{
         {.couplingHz = 7.7f, .darkHz = 47000.0f, .valve = {&dsp::twelveAX7, 259.0, 100e3, 1500.0, false, 1e6, 34e3}}}},
     .stackAfter = 0, .volumeAfter = 1, .eq = &untouched,
     .onePower = {.driver = &dsp::twelveAX7, .driverSupplyVolts = 259.0, .driverPlateOhms = 100e3,
                  .driverCathodeOhms = 1500.0, .driverSourceOhms = 90e3, .feedbackOhms = 22e3,
                  .couplingFarads = 0.02e-6, .leakOhms = 220e3,
                  .tube = &dsp::sixV6, .cathodeOhms = 470.0, .cathodeFarads = 25e-6,
                  .supplyVolts = 340.0, .screenDropVolts = 41.0, .screenFeedOhms = 10e3, .screenFarads = 8e-6,
                  .primaryOhms = 5000.0, .primaryHenries = 14.25,
                  .primaryWindingOhms = 255.84, .secondaryWindingOhms = 0.295, .loadOhms = 3.2,
                  .speaker = stacks::alnicoEight,
                  .supplyOhms = 1200.0, .reservoirFarads = 16e-6},
     .presenceHz = 2200.0f, .depthHz = 140.0f,
     .outputDb = -27.5f,
     .panel = "input gain=Volume"},
    // The 5E3's drawing in volts (SOURCES.md, Haystack): both volumes and the one Tone meet on the second
    // tube's grid with no resistors between, that tube drives one triode that splits the signal, and two
    // 6V6GT share a cathode resistor. No feedback, and a 5Y3GT that gives way under load.
    {.type = "amp.haystack", .name = "Haystack", .group = "Crunch",
     .description = "An old tweed combo turned up: it squashes, blooms and goes fuzzy at the edges.", .defaultCab = "cab.tweed112",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 1, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 93000.0f, .valve = {&dsp::twelveAY7, 237.1, 100e3, 1640.0, true, 0.0, 34e3}}}},
     .stackAfter = 1, .volumeAfter = 1,
     .volumeFeedFarads = {0.1e-6, 0.1e-6}, .mixedGridFarads = 107e-12,
     .tonePotOhms = 1e6, .toneTopFarads = 500e-12, .toneFootFarads = 0.005e-6, .secondInput = &stacks::bassmanNormal,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 237.1, .inverterPlateOhms = 56e3,
               .inverterCathodeOhms = 1500.0, .tailOhms = 56e3, .inverterSourceOhms = 160e3,
               .inputFarads = 0.02e-6, .inverterLeakOhms = 1.0e6,
               .driver = &dsp::twelveAX7, .driverSupplyVolts = 237.1, .driverPlateOhms = 100e3,
               .driverCathodeOhms = 1500.0,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 1500.0,
               .cathodeOhms = 250.0, .cathodeFarads = 25e-6,
               .tube = &dsp::sixV6, .supplyVolts = 370.0, .screenOhms = 0.0,
               .screenDropVolts = 43.4, .screenFeedOhms = 5e3, .screenFarads = 16e-6, .primaryOhms = 8500.0,
               .primaryWindingOhms = 300.0, .secondaryWindingOhms = 0.45, .loadOhms = 8.0,
               .speaker = stacks::alnicoTwelve,
               .supplyOhms = 895.0, .reservoirFarads = 16e-6},
     .pots = {Taper::audio10, Taper::audio10, Taper::audio10, Taper::linear}, .presenceHz = 1900.0f, .depthHz = 150.0f,
     .outputDb = -38.1f,
     .panel = "treble=Tone gain=Volume_1 volume2=Volume_2"},
    // The maker's sheet for the reissue in volts (SOURCES.md, Larkspur): the first tube's two halves on one
    // plate resistor and one cathode resistor, the lead on one grid and the empty socket's at ground; 4.7 nF to
    // the volume and 10 nF to a Tone pot whose wiper is at ground; a long-tailed pair with no feedback, and two
    // EL84s on one 91 ohm cathode resistor into 8.4k.
    {.type = "amp.larkspur", .name = "Larkspur", .group = "Crunch",
     .description = "Eighteen quick little watts: chewy, bright and alive, with a snarl when pushed.", .defaultCab = "cab.heavy212",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 1, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 93000.0f, .shelfHz = 24.5f, .shelfDb = 4.79f,
          .valve = {&dsp::twelveAX7, 271.7, 100e3, 820.0, true, 0.0, 0.0, 0.0, true}}}},
     .stackAfter = 1, .volumeAfter = 1,
     .volumeFeedFarads = {4.7e-9, 0.0}, .volumeOhms = 500e3, .mixedGridFarads = 50e-12,
     .tonePotOhms = 500e3, .toneTopFarads = 10e-9, .toneLinkOhms = 100e3,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 271.7, .inverterPlateOhms = 100e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 820.0, .tailOhms = 56e3, .inverterSourceOhms = 46e3,
               .inputFarads = 10e-9, .inverterLeakOhms = 470e3, .otherGridFarads = 22e-9,
               .couplingFarads = 10e-9, .leakOhms = 470e3, .stopperOhms = 8200.0,
               .cathodeOhms = 91.0, .cathodeFarads = 470e-6,
               .tube = &dsp::el84, .supplyVolts = 325.0, .screenOhms = 200.0,
               .screenDropVolts = 20.9, .screenFeedOhms = 1500.0, .screenFarads = 16e-6, .primaryOhms = 8400.0,
               .primaryWindingOhms = 634.39, .secondaryWindingOhms = 1.40, .loadOhms = 16.0,
               .supplyOhms = 377.0, .reservoirFarads = 32e-6},
     .pots = {Taper::audio10, Taper::audio10, Taper::audio10, Taper::linear}, .presenceHz = 3900.0f, .depthHz = 115.0f,
     .outputDb = -37.7f,
     .panel = "treble=Tone gain=Volume"},
    // 2 nF into 150k, then a cold 10k stage. That is the bite.
    {.type = "amp.quickthorn", .name = "Quickthorn", .group = "Crunch",
     .description = "All in your hands: clean when you play softly, on fire when you dig in.", .defaultCab = "cab.heavy212",
     .gainMinDb = -26.0f, .gainMaxDb = 22.0f, .inputHighPassHz = 20.0f, .brightDb = 5.0f,
     .stages = 3, .preamp = {{{.gainDb = 10.0f, .bias = 0.12f, .couplingHz = 420.0f, .darkHz = 12500.0f}, {.gainDb = 8.0f, .bias = -0.7f, .couplingHz = 30.0f, .darkHz = 12500.0f}, {.gainDb = 5.0f, .bias = 0.1f, .couplingHz = 30.0f, .darkHz = 12500.0f}}},
     .stackAfter = 0, .stack = brightLead,
     .powerGainDb = -5.0f, .sag = 0.45f, .presenceHz = 4300.0f, .depthHz = 100.0f,
     .outputDb = -3.1f,
     .panel = "bright gain=Volume treble middle=Mid bass presence"},
    // The maker's sheet in volts (SOURCES.md, Dustbowl): Channel 1 with the lead in its REGULAR socket, a first
    // tube with no capacitor under it, 5 nF to a volume with 500 pF across it, 270k to the grid the other
    // channel's 270k and the Tone hang on, a second tube with 0.05 uF under it straight into one 6973, and its
    // other half turning over 12k of that grid's leak for the second: an uneven pair, with no feedback.
    {.type = "amp.dustbowl", .name = "Dustbowl", .group = "Crunch",
     .description = "A pawn-shop combo: raw, barking mids and a ragged edge for slide and garage rock.", .defaultCab = "cab.combo110",
     .inputHighPassHz = 5.0f, .inputPasses = 0.8246f, .brightDb = 0.0f, .brightFarads = 500e-12f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 22300.0f, .shelfHz = 37.2f, .shelfDb = -1.38f,
          .valve = {&dsp::twelveAX7, 238.0, 270e3, 2200.0, false}},
         {.couplingHz = 1.0f, .darkHz = 93000.0f, .shelfHz = 2422.0f, .shelfDb = 4.475f,
          .valve = {&dsp::twelveAX7, 286.5, 270e3, 2200.0, true, 0.0, 42e3}}}},
     .stackAfter = 1, .volumeAfter = 1, .mixerOhms = 270e3,
     .volumeFeedFarads = {5e-9, 0.0}, .volumeOhms = 500e3, .mixedGridFarads = 613e-12,
     .tonePotOhms = 500e3, .toneFootFarads = 5e-9,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 286.5, .inverterOtherPlateOhms = 270e3,
               .inverterCathodeOhms = 3900.0, .inverterSourceOhms = 59e3, .tapOhms = 12e3,
               .sourceRiseOhms = 85e3, .sourceRiseFarads = 773e-12,
               .couplingFarads = 10e-9, .leakOhms = 282e3, .stopperOhms = 0.0, .otherLeakOhms = 470e3,
               .cathodeOhms = 250.0, .cathodeFarads = 35e-6,
               .tube = &dsp::sixtyNineSeventyThree, .supplyVolts = 352.0, .screenOhms = 0.0,
               .screenDropVolts = 9.5, .screenFeedOhms = 1000.0, .screenFarads = 10e-6, .primaryOhms = 8000.0,
               .primaryWindingOhms = 634.0, .secondaryWindingOhms = 0.70, .loadOhms = 8.0,
               .supplyOhms = 895.0, .reservoirFarads = 20e-6},
     .pots = {Taper::audio10, Taper::audio10, Taper::audio10, Taper::linear}, .presenceHz = 3900.0f, .depthHz = 115.0f,
     .outputDb = -34.1f,
     .panel = "gain=Volume treble=Tone"},
    // The Model T's drawing in volts (SOURCES.md, Tarpit): two volumes mixed into a tube and its follower, the
    // tone controls, a master, and four 6550 with their screens on the transformer's taps.
    {.type = "amp.tarpit", .name = "Tarpit", .group = "Crunch",
     .description = "Slow, crushing doom: enormous lows and a thick, fuzzy roar.", .defaultCab = "cab.stage412",
     .inputHighPassHz = 5.0f, .inputPasses = 0.936f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 22300.0f, .valve = {&dsp::twelveAX7, 351.0, 100e3, 1360.0, true, 0.0, 68e3}},
         {.couplingHz = 1.0f, .darkHz = 40000.0f, .valve = {&dsp::twelveAX7, 351.0, 100e3, 820.0, true, 50e3, 250e3, 100e3}}}},
     .stackAfter = 2, .volumeAfter = 1, .mixerOhms = 470e3, .mixerFarads = 470e-12,
     .volumeFeedFarads = {0.022e-6, 0.022e-6}, .mixedGridFarads = 109e-12,
     .stack = doom, .secondInput = &stacks::bassmanNormal,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 419.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 120e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 4.7e3, .inverterSourceOhms = 113e3,
               .inputFarads = 0.022e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6,
               .platesFarads = 270e-12, .couplingFarads = 0.25e-6, .leakOhms = 100e3, .stopperOhms = 1000.0, .biasVolts = -53.0,
               .tube = &dsp::sixtyFiveFifty, .perSide = 2, .supplyVolts = 519.0, .screenOhms = 1500.0,
               .screenTap = 0.4, .plateLeadOhms = 47.0, .primaryOhms = 2200.0,
               .primaryWindingOhms = 47.1, .secondaryWindingOhms = 0.14, .loadOhms = 4.0,
               .tailFootOhms = 10e3, .feedbackOhms = 22e3, .presenceFarads = 0.022e-6,
               .presencePotOhms = 25e3, .feedbackTurns = 2.0,
               .supplyOhms = 230.0, .reservoirFarads = 40e-6},
     .pots = {Taper::linear, Taper::linear, Taper::linear, Taper::linear}, .masterPot = Taper::linear,
     .masterPotOhms = 1e6, .presenceHz = 3000.0f, .depthHz = 62.0f,
     .outputDb = -39.3f,
     .panel = "gain=Brite_Volume volume2=Normal_Volume bass middle=Mid_Range treble presence master=Master_Volume"},
};
// clang-format on
} // namespace

const std::vector<AmpModel>& crunchAmps() { return models; }

} // namespace openrig::gear
