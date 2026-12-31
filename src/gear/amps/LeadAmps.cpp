// The lead amps. The notes say what each circuit
// does; SOURCES.md has the drawings, and which numbers are estimates.
// How much less the first stage of Nightjar, Sawtooth, Skylark and Thornback gets
// of the lows, and the top of their gain knobs, are measured on captures of real
// amps of each kind, not read from the drawings.
#include "gear/amps/AmpBlock.h"
#include "gear/amps/AmpStacks.h"

namespace openrig::gear {

using namespace stacks;

namespace {
// clang-format off: one amp is six short lines, not thirty
const std::vector<AmpModel> models{
    // The 100 W head's own sheet in volts (SOURCES.md, Redline in volts), its lead channel: two halves of a tube
    // with the Input Gain between them, lamps and diodes that clip, the Lead Master, a stage with a resistor
    // from its output back to its grid, one more stage, tone controls with a Bass pot in two halves and the
    // Output Master on them, and four EL34s. The first two tubes' loads here only place their curves: the
    // networks after them hang on each plate what the knobs make of it.
    {.type = "amp.redline", .name = "Redline", .group = "Lead",
     .description = "Singing high-gain lead with plenty of sustain.", .defaultCab = "cab.vintage412",
     .inputHighPassHz = 3.39f, .brightDb = 0.0f,
     .stages = 4, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 1.0e6f, .valve = {&dsp::twelveAX7, 347.1, 100e3, 2700.0, true, 193.5e3, 68e3}},
         {.couplingHz = 1.0f, .darkHz = 1.0e6f, .valve = {&dsp::twelveAX7, 347.1, 100e3, 1500.0, true, 105.6e3, 102.5e3}},
         {.couplingHz = 5.9f, .darkHz = 298500.0f},
         {.couplingHz = 1.58f, .darkHz = 1.0e6f, .valve = {&dsp::twelveAX7, 367.4, 220e3, 470.0, false, 83.3e3, 9090.9}}}},
     .stackAfter = 4, .volumeAfter = 1,
     .lead = {.plateFarads = 470e-12, .cathodeFarads = 10e-6, .leadFarads = 0.022e-6, .plateLoadOhms = 220e3, .feedOhms = 47e3,
              .lamp = &dsp::redLamp, .diode = &dsp::oneN4007, .diodesUp = 2, .diodesDown = 1, .clipFarads = 1000e-12,
              .volumePotOhms = 220e3, .gridOhms = 47e3, .gridLeakOhms = 110e3, .clampOhms = 47e3, .clampFarads = 2200e-12,
              .feedbackOhms = 1e6, .valve = {&dsp::twelveAX7, 367.4, 100e3, 1500.0, false, 99.1e3},
              .gridPlateFarads = 1.7e-12, .gridCathodeFarads = 1.6e-12, .passes = 10e3 / 110e3},
     .gainPot = {.cathodeFarads = 0.68e-6, .plateFarads = 47e-12, .feedFarads = 0.022e-6, .potOhms = 1e6, .brightFarads = 1000e-12,
                 .leadOhms = 100e3, .leakOhms = 220e3},
     .tandem = {.feedFarads = 0.1e-6, .bassPotOhms = 1e6, .bassFootOhms = 100e3, .pastFarads = 4700e-12, .linkOhms = 100e3,
                .trebleFarads = 220e-12, .treblePotOhms = 220e3, .middleTopFarads = 470e-12, .middlePotOhms = 100e3,
                .middleFarads = 0.01e-6, .lowFarads = 0.1e-6, .lowOhms = 10e3, .footFarads = 2200e-12, .footOhms = 100e3,
                .masterPotOhms = 1e6},
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 411.9, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 10e3, .inverterSourceOhms = 92.5e3,
               .inputFarads = 0.022e-6, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6, .platesFarads = 47e-12,
               .couplingFarads = 0.022e-6, .leakOhms = 220e3, .stopperOhms = 5600.0, .biasVolts = -45.9,
               .tube = &dsp::el34, .perSide = 2, .supplyVolts = 490.3, .screenOhms = 1000.0,
               .screenDropVolts = 2.6, .screenFeedOhms = 105.0, .screenFarads = 50e-6, .primaryOhms = 1700.0,
               .primaryWindingOhms = 31.92, .secondaryWindingOhms = 0.32, .loadOhms = 16.0,
               .tailFootOhms = 4700.0, .feedbackOhms = 100e3, .presenceFarads = 0.1e-6, .presencePotOhms = 22e3,
               .feedbackTurns = 0.5, .supplyOhms = 130.0, .reservoirFarads = 100e-6},
     .pots = {Taper::audio10, Taper::linear, Taper::audio10, Taper::audio10}, .presencePot = Taper::linear,
     .presenceHz = 3000.0f, .depthHz = 90.0f,
     .outputDb = -33.2f,
     .panel = "presence bass middle treble master=Output_Master leadmaster=Lead_Master gain=Input_Gain"},
    {.type = "amp.ironclad", .name = "Ironclad", .group = "Lead",
     .description = "Tight, aggressive modern high gain for heavy riffs.", .defaultCab = "cab.modern412",
     .gainMinDb = -18.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 160.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 14.0f, .bias = 0.3f, .couplingHz = 220.0f, .darkHz = 6500.0f}, {.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 220.0f, .darkHz = 6500.0f}, {.gainDb = 8.0f, .bias = 0.15f, .couplingHz = 220.0f, .darkHz = 6500.0f}}},
     .stackAfter = 3, .stack = modern,
     .powerGainDb = 8.0f, .sag = 0.15f, .presenceHz = 3600.0f, .depthHz = 85.0f,
     .outputDb = -6.4f},
    // A cold 10k stage straight after the gain knob, then a warm one.
    {.type = "amp.nightjar", .name = "Nightjar", .group = "Lead",
     .description = "A hot-rodded rock head: tighter and angrier, with a cutting upper-mid edge.", .defaultCab = "cab.vintage412",
     .gainMinDb = -22.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 8.0f, .brightDb = 4.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = -0.75f, .couplingHz = 7.0f, .darkHz = 8500.0f, .shelfHz = 625.0f, .shelfDb = 13.5f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 7.0f, .darkHz = 8500.0f, .shelfHz = 1400.0f, .shelfDb = 5.0f}, {.gainDb = 5.0f, .bias = 0.1f, .couplingHz = 7.0f, .darkHz = 9000.0f}}},
     .stackAfter = 3, .stack = superLead,
     .powerGainDb = 11.0f, .sag = 0.3f, .presenceHz = 3300.0f, .depthHz = 95.0f,
     .outputDb = -5.0f,
     .panel = "presence bass middle treble master=Master_Volume gain=Preamp_Volume"},
    // A scooped American stack before everything, then four tubes with 1 nF darkening the lead path. Its graphic EQ is a separate unit here.
    {.type = "amp.stormglass", .name = "Stormglass", .group = "Lead",
     .description = "Liquid, vocal lead with long sustain and smooth highs.", .defaultCab = "cab.closed112",
     .gainMinDb = -24.0f, .gainMaxDb = 22.0f, .inputHighPassHz = 10.0f, .brightDb = 0.0f,
     .stages = 4, .preamp = {{{.gainDb = 9.0f, .bias = 0.15f, .couplingHz = 20.0f, .darkHz = 9000.0f, .shelfHz = 387.0f, .shelfDb = 4.7f}, {.gainDb = 11.0f, .bias = 0.2f, .couplingHz = 20.0f, .darkHz = 3000.0f}, {.gainDb = 8.0f, .bias = 0.2f, .couplingHz = 20.0f, .darkHz = 7000.0f, .shelfHz = 439.0f, .shelfDb = 6.0f}, {.gainDb = 5.0f, .bias = 0.15f, .couplingHz = 20.0f, .darkHz = 8000.0f}}},
     .stackAfter = 0, .stack = blackPanel,
     .powerGainDb = 10.0f, .sag = 0.45f, .presenceHz = 2600.0f, .depthHz = 100.0f,
     .outputDb = -4.0f,
     .panel = "treble bass middle gain=Lead_Drive master=Lead_Master presence"},
    // A very cold 39k stage with 1 nF across it.
    {.type = "amp.blackthorn", .name = "Blackthorn", .group = "Lead",
     .description = "Huge, scooped rectified wall: deep lows and saturated, grinding gain.", .defaultCab = "cab.oversize412",
     .gainMinDb = -16.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 3000.0f, .shelfHz = 145.0f, .shelfDb = 8.6f}, {.gainDb = 12.0f, .bias = -0.95f, .couplingHz = 12.0f, .darkHz = 2000.0f, .shelfHz = 250.0f, .shelfDb = 5.0f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 9000.0f, .shelfHz = 145.0f, .shelfDb = 4.3f}}},
     .stackAfter = 3, .stack = darkLead,
     .powerGainDb = 9.0f, .sag = 0.5f, .presenceHz = 3800.0f, .depthHz = 70.0f,
     .outputDb = -4.6f,
     .panel = "master presence bass middle=Mid treble gain"},
    // Stiff supply, and a 220 nF bass cap that restores the lows after the clipping.
    {.type = "amp.sawtooth", .name = "Sawtooth", .group = "Lead",
     .description = "Precise, dry high gain that keeps every note of a fast riff apart.", .defaultCab = "cab.modern412",
     .gainMinDb = -20.0f, .gainMaxDb = 36.0f, .inputHighPassHz = 40.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 13.0f, .bias = 0.15f, .couplingHz = 8.0f, .darkHz = 9000.0f, .shelfHz = 500.0f, .shelfDb = 24.0f}, {.gainDb = 12.0f, .bias = 0.1f, .couplingHz = 8.0f, .darkHz = 9000.0f, .shelfHz = 120.0f, .shelfDb = 4.0f}, {.gainDb = 8.0f, .bias = 0.08f, .couplingHz = 8.0f, .darkHz = 9000.0f}}},
     .stackAfter = 3, .stack = deepLead,
     .powerGainDb = 7.0f, .sag = 0.08f, .presenceHz = 4000.0f, .depthHz = 95.0f,
     .outputDb = -6.7f,
     .panel = "gain bass middle treble presence depth=Depth_Punch master"},
    {.type = "amp.evensong", .name = "Evensong", .group = "Lead",
     .description = "Focused lead with a strong midrange push, from a sweet crunch to singing gain.", .defaultCab = "cab.closed112",
     .gainMinDb = -22.0f, .gainMaxDb = 26.0f, .inputHighPassHz = 120.0f, .brightDb = 3.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 180.0f, .darkHz = 6500.0f}, {.gainDb = 9.0f, .bias = 0.15f, .couplingHz = 180.0f, .darkHz = 6500.0f}, {.gainDb = 5.0f, .bias = 0.1f, .couplingHz = 180.0f, .darkHz = 6500.0f}}},
     .stackAfter = 3, .stack = american,
     .powerGainDb = 10.0f, .sag = 0.25f, .presenceHz = 2900.0f, .depthHz = 110.0f,
     .outputDb = -5.7f},
    // Warm, then a cold 39k stage, then warm; everything before the stack.
    {.type = "amp.skylark", .name = "Skylark", .group = "Lead",
     .description = "A smooth, soaring solo head: thick notes, a crisp edge and sustain for days.", .defaultCab = "cab.heavy212",
     .gainMinDb = -20.0f, .gainMaxDb = 27.0f, .inputHighPassHz = 8.0f, .brightDb = 3.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f, .shelfHz = 700.0f, .shelfDb = 16.0f}, {.gainDb = 12.0f, .bias = -0.9f, .couplingHz = 12.0f, .darkHz = 1600.0f, .shelfHz = 250.0f, .shelfDb = 5.0f}, {.gainDb = 8.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f}}},
     .stackAfter = 3, .stack = soloHead,
     .powerGainDb = 11.0f, .sag = 0.2f, .presenceHz = 3400.0f, .depthHz = 120.0f,
     .outputDb = -6.6f,
     .panel = "gain=Preamp bass middle treble master presence"},
    // Like the solo head, with more tubes.
    {.type = "amp.thornback", .name = "Thornback", .group = "Lead",
     .description = "Brown, saturated and percussive: a wall of gain with a snarling midrange.", .defaultCab = "cab.bright412",
     .gainMinDb = -20.0f, .gainMaxDb = 34.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f,
     .stages = 4, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f, .shelfHz = 575.0f, .shelfDb = 23.0f}, {.gainDb = 12.0f, .bias = -0.95f, .couplingHz = 15.0f, .darkHz = 2100.0f, .shelfHz = 230.0f, .shelfDb = 5.0f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 15.0f, .darkHz = 11000.0f, .shelfHz = 145.0f, .shelfDb = 4.3f}, {.gainDb = 6.0f, .bias = 0.15f, .couplingHz = 15.0f, .darkHz = 9000.0f}}},
     .stackAfter = 4, .stack = highGain,
     .powerGainDb = 8.0f, .sag = 0.2f, .presenceHz = 4200.0f, .depthHz = 100.0f,
     .outputDb = -5.7f,
     .panel = "gain=Pre_Gain bass=Low middle=Mid treble=High master=Post_Gain depth=Resonance presence"},
    // 2.2 nF into the drive knob, and no cold stage.
    {.type = "amp.goldfinch", .name = "Goldfinch", .group = "Lead",
     .description = "Round, singing overdrive from a rare kind of boutique combo: warm, and never harsh.", .defaultCab = "cab.closed112",
     .gainMinDb = -24.0f, .gainMaxDb = 21.0f, .inputHighPassHz = 20.0f, .brightDb = 4.0f,
     .stages = 3, .preamp = {{{.gainDb = 10.0f, .bias = 0.15f, .couplingHz = 175.0f, .darkHz = 9000.0f}, {.gainDb = 8.0f, .bias = 0.1f, .couplingHz = 90.0f, .darkHz = 6000.0f, .shelfHz = 176.0f, .shelfDb = 3.0f}, {.gainDb = 4.0f, .bias = 0.1f, .couplingHz = 20.0f, .darkHz = 6000.0f}}},
     .stackAfter = 0, .stack = smoothLead,
     .powerGainDb = 10.0f, .sag = 0.35f, .presenceHz = 2700.0f, .depthHz = 100.0f,
     .outputDb = -1.3f},
    // Transistors into zeners and diodes, then a low-impedance stack.
    {.type = "amp.cinderblock", .name = "Cinderblock", .group = "Lead",
     .description = "Transistor metal: a cold, dry buzz with a razor-sharp chug.", .defaultCab = "cab.bright412",
     .gainMinDb = -16.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 15.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 13.0f, .bias = 0.0f, .couplingHz = 85.0f, .darkHz = 9400.0f, .hard = true}, {.gainDb = 11.0f, .bias = 0.0f, .couplingHz = 20.0f, .darkHz = 13000.0f, .hard = true}, {.gainDb = 6.0f, .bias = 0.0f, .couplingHz = 20.0f, .darkHz = 13000.0f, .hard = true}}},
     .stackAfter = 3, .stack = scooped,
     .powerGainDb = 5.0f, .sag = 0.0f, .presenceHz = 5200.0f, .depthHz = 80.0f,
     .outputDb = -6.3f},
};
// clang-format on
} // namespace

const std::vector<AmpModel>& leadAmps() { return models; }

} // namespace openrig::gear
