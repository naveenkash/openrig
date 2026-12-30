// The clean amps, and the list of every built-in amp in browser order. The notes say what each circuit
// does; SOURCES.md has the drawings, and which numbers are estimates.
#include "gear/amps/AmpBlock.h"
#include "gear/amps/AmpStacks.h"

namespace openrig::gear {

using namespace stacks;

namespace {
// clang-format off: one amp is six short lines, not thirty
const std::vector<AmpModel> models{
    {.type = "amp.clearwater", .name = "Clearwater", .group = "Clean",
     .description = "Sparkling, open clean with lots of headroom.", .defaultCab = "cab.open112",
     .gainMinDb = -18.0f, .gainMaxDb = 18.0f, .inputHighPassHz = 20.0f, .brightDb = 6.0f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.15f, .couplingHz = 25.0f, .darkHz = 12000.0f}, {.gainDb = 0.0f, .bias = 0.1f, .couplingHz = 25.0f, .darkHz = 12000.0f}}},
     .stackAfter = 2, .stack = american,
     .powerGainDb = 9.0f, .sag = 0.35f, .presenceHz = 3500.0f, .depthHz = 100.0f,
     .outputDb = 3.7f},
    // Its Vibrato channel as the AB763 drawing has it, in volts (SOURCES.md, Silverbell): Porchlight's
    // preamp on a +410 V supply with a Middle pot, then a 12AT7 pair and four 6L6GC on silicon rectifiers.
    {.type = "amp.silverbell", .name = "Silverbell", .group = "Clean",
     .description = "Big, loud and glassy: a tall-headroom combo that stays clean on stage.", .defaultCab = "cab.open212",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f, .brightFarads = 120.0e-12f,
     .stages = 3, .preamp = {{
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 410.0, 100e3, 1500.0, true, 100e3, 34e3}},
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 410.0, 100e3, 1640.0, true, 0.8e6, 100e3}, .passes = 0.137f},
         {.couplingHz = 20.0f, .darkHz = 40000.0f, .shelfHz = 14300.0f, .shelfDb = 9.85f, .valve = {&dsp::twelveAX7, 410.0, 100e3, 1640.0, true, 44.7e3, 150e3}, .passes = 0.539f}}},
     .stackAfter = 1, .volumeAfter = 1, .volumeFollowsStack = true, .stack = blackPanel, .secondChannel = &stacks::blackPanelNormal,
     .power = {.inverter = &dsp::twelveAT7, .inverterSupplyVolts = 450.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 22e3, .inverterSourceOhms = 125e3,
               .inputFarads = 1.0e-9, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 1500.0, .biasVolts = -52.0,
               .tube = &dsp::sixL6, .perSide = 2, .supplyVolts = 460.0, .screenOhms = 470.0, .primaryOhms = 2000.0,
               .primaryWindingOhms = 22.8, .secondaryWindingOhms = 0.41, .loadOhms = 4.0,
               .speaker = stacks::ceramicTwelve.paired(),
               .feedback = 100.0 / 920.0, .supplyOhms = 100.0, .reservoirFarads = 35e-6},
     .pots = {Taper::audio30, Taper::audio30, Taper::audio10, Taper::audio10}, .presenceHz = 4200.0f, .depthHz = 90.0f,
     .outputDb = -46.0f,
     .panel = "input bright2=Normal_Bright volume2=Normal_Volume treble2=Normal_Treble middle2=Normal_Middle bass2=Normal_Bass bright=Vibrato_Bright gain=Vibrato_Volume treble middle bass reverb speed intensity", .reverbInto = 2, .speeds = &stacks::lampSpeeds,
     .lamp = &stacks::lampTremolo},
    // A scooped American stack before Volume, op-amps and no sag.
    {.type = "amp.glasswing", .name = "Glasswing", .group = "Clean",
     .description = "Solid-state clean: fast, flat and very hard to push into breakup.", .defaultCab = "cab.closed112",
     .gainMinDb = -20.0f, .gainMaxDb = 17.0f, .inputHighPassHz = 5.0f, .brightDb = 4.0f,
     .stages = 1, .preamp = {{{.gainDb = 4.0f, .bias = 0.0f, .couplingHz = 5.0f, .darkHz = 18000.0f, .hard = true}}},
     .stackAfter = 0, .stack = jazz,
     .powerGainDb = -10.0f, .sag = 0.0f, .presenceHz = 4800.0f, .depthHz = 80.0f,
     .outputDb = 5.8f,
     .panel = "bright gain=Volume treble middle bass"},
    // The 5F2-A's drawing in volts (SOURCES.md, Hearthlight): Little Ember's circuit with a capacitor under the
    // first triode and a Tone that shares the volume's network.
    {.type = "amp.hearthlight", .name = "Hearthlight", .group = "Clean",
     .description = "Small, warm combo with soft edges that blooms when you dig in.", .defaultCab = "cab.combo110",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 1, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 30000.0f, .valve = {&dsp::twelveAX7, 274.2, 100e3, 1500.0, true, 0.0, 34e3}}}},
     .stackAfter = 1, .volumeAfter = 1,
     .volumeFeedFarads = {0.02e-6, 0.0}, .mixedGridFarads = 28e-12,
     .tonePotOhms = 1e6, .toneTopFarads = 500e-12, .toneFootFarads = 0.005e-6,
     .onePower = {.driver = &dsp::twelveAX7, .driverSupplyVolts = 274.2, .driverPlateOhms = 100e3,
                  .driverCathodeOhms = 1500.0, .driverSourceOhms = 195e3, .feedbackOhms = 22e3,
                  .couplingFarads = 0.02e-6, .leakOhms = 220e3,
                  .tube = &dsp::sixV6, .cathodeOhms = 470.0, .cathodeFarads = 25e-6,
                  .supplyVolts = 360.0, .screenDropVolts = 43.3, .screenFeedOhms = 10e3, .screenFarads = 8e-6,
                  .primaryOhms = 5000.0, .primaryHenries = 14.25,
                  .primaryWindingOhms = 255.84, .secondaryWindingOhms = 0.295, .loadOhms = 3.2,
                  .speaker = stacks::alnicoEight,
                  .supplyOhms = 1200.0, .reservoirFarads = 32e-6},
     .pots = {Taper::linear, Taper::linear}, .presenceHz = 2800.0f, .depthHz = 110.0f,
     .outputDb = -31.4f,
     .panel = "input treble=Tone gain=Volume"},
    // Its Vibrato channel as the AB763 drawing has it, in volts (SOURCES.md, Porchlight): a first tube into the
    // tone controls, the volume, a second tube, the 3.3M that lets the reverb in, a third tube with the tremolo's
    // 50k pot on its plate, 1 nF into the phase inverter, which trims the lows, and two 6V6s.
    {.type = "amp.porchlight", .name = "Porchlight", .group = "Clean",
     .description = "A small American combo: scooped and sparkling, and it breaks up sweetly past halfway.", .defaultCab = "cab.open112",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f, .brightFarads = 47.0e-12f,
     .stages = 3, .preamp = {{
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 273.0, 100e3, 1500.0, true, 102e3, 34e3}},
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 273.0, 100e3, 1640.0, true, 0.8e6, 100e3}, .passes = 0.137f},
         {.couplingHz = 20.0f, .darkHz = 40000.0f, .shelfHz = 14300.0f, .shelfDb = 9.85f, .valve = {&dsp::twelveAX7, 273.0, 100e3, 1640.0, true, 44.7e3, 150e3}, .passes = 0.541f}}},
     .stackAfter = 1, .volumeAfter = 1, .volumeFollowsStack = true, .stack = blackPanelSmall, .secondChannel = &stacks::blackPanelSmallNormal,
     .power = {.inverter = &dsp::twelveAT7, .inverterSupplyVolts = 325.0, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 100e3,
               .inverterCathodeOhms = 470.0, .tailOhms = 22e3, .inverterSourceOhms = 125e3,
               .inputFarads = 1.0e-9, .inverterLeakOhms = 1.0e6, .otherGridFarads = 0.1e-6,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 1500.0, .biasVolts = -35.0,
               .tube = &dsp::sixV6, .supplyVolts = 420.0, .screenOhms = 470.0, .primaryOhms = 6600.0,
               .primaryWindingOhms = 428.0, .secondaryWindingOhms = 0.41, .loadOhms = 8.0,
               .speaker = stacks::ceramicTwelve,
               .feedback = 47.0 / 867.0, .supplyOhms = 450.0, .reservoirFarads = 32e-6},
     .pots = {Taper::audio30, Taper::audio30, Taper::audio10, Taper::audio10}, .presenceHz = 3800.0f, .depthHz = 105.0f,
     .outputDb = -42.5f,
     .panel = "input volume2=Normal_Volume treble2=Normal_Treble bass2=Normal_Bass gain=Vibrato_Volume treble bass reverb speed intensity", .reverbInto = 2, .speeds = &stacks::lampSpeeds,
     .lamp = &stacks::lampTremolo},
    // The AA1164 drawing in volts (SOURCES.md, Lamplight): Porchlight's first tube, tone controls and volume, a
    // second tube, the 3.3M that lets the reverb in, then a stage that takes the speaker's feedback under its
    // cathode, one triode that splits the signal, and two 6V6s on a tube rectifier.
    {.type = "amp.lamplight", .name = "Lamplight", .group = "Clean",
     .description = "A little American combo with one ten: round, sweet cleans that go soft and furry early, with its own spring reverb and tremolo.", .defaultCab = "cab.combo110",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 240.0, 100e3, 1500.0, true, 102e3, 34e3}},
         {.couplingHz = 2.0f, .darkHz = 40000.0f, .valve = {&dsp::twelveAX7, 240.0, 100e3, 1500.0, true, 3.77e6, 100e3}, .passes = 0.125f}}},
     .stackAfter = 1, .volumeAfter = 1, .volumeFollowsStack = true, .stack = blackPanelSmall,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 240.0, .inverterPlateOhms = 56e3,
               .inverterCathodeOhms = 1e3, .tailOhms = 56e3, .inverterSourceOhms = 411e3,
               .inputFarads = 0.02e-6, .inverterLeakOhms = 1.0e6,
               .driver = &dsp::twelveAX7, .driverSupplyVolts = 240.0, .driverPlateOhms = 100e3,
               .driverCathodeOhms = 1500.0, .driverFootOhms = 47.0,
               .couplingFarads = 0.1e-6, .leakOhms = 220e3, .stopperOhms = 0.0, .biasVolts = -34.0,
               .tube = &dsp::sixV6, .supplyVolts = 420.0, .screenOhms = 0.0,
               .screenDropVolts = 20.0, .screenFeedOhms = 1e3, .screenFarads = 20e-6, .primaryOhms = 8500.0,
               .primaryWindingOhms = 300.0, .secondaryWindingOhms = 0.45, .loadOhms = 8.0,
               .speaker = stacks::ceramicTen,
               .feedback = 47.0 / 2747.0, .supplyOhms = 710.0, .reservoirFarads = 20e-6},
     .pots = {Taper::audio30, Taper::audio30, Taper::audio15, Taper::audio10}, .presenceHz = 3800.0f, .depthHz = 105.0f,
     .outputDb = -41.1f,
     .panel = "input gain=Volume treble bass reverb speed intensity", .reverbInto = 2, .speeds = &stacks::biasSpeeds,
     .biasTremolo = &stacks::biasTremolo},
    // The July 1979 drawings in volts (SOURCES.md, Highmoor): a triode for each input on one cathode, each
    // volume's wiper on a triode of its own with the two plates on one resistor, the tone controls with the
    // Master on them, one more triode, a pair whose grids a fourth triode holds at a steady voltage, and
    // four EL34s. The first tube's 1k5 is under both of its halves, so each has twice that to itself.
    {.type = "amp.highmoor", .name = "Highmoor", .group = "Clean",
     .description = "A hundred British watts that hardly bend: bold, tight and clear, and it loves pedals.", .defaultCab = "cab.stage412",
     .inputHighPassHz = 5.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{
         {.couplingHz = 1.0f, .darkHz = 94000.0f, .valve = {&dsp::twelveAX7, 361.9, 220e3, 3000.0, true}},
         {.couplingHz = 1.0f, .darkHz = 94000.0f, .valve = {&dsp::twelveAX7, 361.9, 100e3, 1500.0, false, 0.0, 101e3}}}},
     .stackAfter = 1, .volumeAfter = 1,
     .pair = {.tube = &dsp::twelveAX7, .supplyVolts = 393.5, .plateOhms = 100e3, .cathodeOhms = 1e3, .cathodeFarads = 47e-9,
              .otherCathodeOhms = 1e3, .loadOhms = 81.6e3, .potOhms = 470e3, .feedFarads = {1000e-12, 22e-9}},
     .tones = {.firstFarads = 1000e-12, .trebleFarads = 220e-12, .betweenOhms = 220e3, .treblePotOhms = 220e3,
               .footOhms = 22e3, .middlePotOhms = 100e3, .middleFarads = 1000e-12, .bassFeedOhms = 100e3,
               .bassFarads = 47e-9, .bassShuntFarads = 47e-9, .bassPotOhms = 470e3, .outOhms = 22e3},
     .presenceLeadFarads = 1000e-12,
     .secondInput = &stacks::ownTriode,
     .power = {.inverter = &dsp::twelveAX7, .inverterSupplyVolts = 448.2, .inverterPlateOhms = 82e3, .inverterOtherPlateOhms = 91e3,
               .tailOhms = 22e3, .inverterSourceOhms = 68.1e3,
               .inputFarads = 0.047e-6, .inverterLeakOhms = 100e3, .otherGridFarads = 0.1e-6, .inverterGridVolts = 68.4,
               .couplingFarads = 0.047e-6, .leakOhms = 100e3, .stopperOhms = 22e3, .biasVolts = -38.0,
               .tube = &dsp::el34, .perSide = 2, .supplyVolts = 460.0, .screenOhms = 100.0,
               .screenDropVolts = 15.0, .screenFeedOhms = 470.0, .primaryOhms = 1900.0,
               .primaryWindingOhms = 47.0, .secondaryWindingOhms = 0.37, .loadOhms = 16.0,
               .tailFootOhms = 2200.0, .feedbackOhms = 10e3, .presenceFarads = 0.1e-6, .presencePotOhms = 100e3,
               .presenceStopOhms = 470.0, .feedbackShuntOhms = 470.0, .feedbackShuntFarads = 10e-9,
               .supplyOhms = 112.0, .reservoirFarads = 110e-6},
     .pots = {Taper::audio10, Taper::linear, Taper::audio10, Taper::linear}, .presencePot = Taper::linear, .masterPotOhms = 220e3,
     .presenceHz = 3600.0f, .depthHz = 85.0f,
     .outputDb = -46.5f,
     .panel = "volume2=Normal_Vol gain=Brill_Vol bass treble middle presence master=Master_Vol"},
};
// clang-format on
} // namespace

const std::vector<AmpModel>& cleanAmps() { return models; }

const std::vector<AmpModel>& ampModels()
{
    static const auto all = [] {
        std::vector<AmpModel> list;
        for (const auto* some : {&cleanAmps(), &crunchAmps(), &leadAmps(), &bassAmps()})
            list.insert(list.end(), some->begin(), some->end());
        return list;
    }();
    return all;
}

} // namespace openrig::gear
