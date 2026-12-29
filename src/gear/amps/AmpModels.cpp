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
    // The stack comes before Volume; heavy feedback, silicon rectifier.
    {.type = "amp.silverbell", .name = "Silverbell", .group = "Clean",
     .description = "Big, loud and glassy: a tall-headroom combo that stays clean on stage.", .defaultCab = "cab.open212",
     .gainMinDb = -20.0f, .gainMaxDb = 15.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f, .brightFarads = 120.0e-12f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.12f, .couplingHz = 8.0f, .darkHz = 14000.0f}, {.gainDb = 7.1f, .bias = 0.08f, .couplingHz = 60.0f, .darkHz = 14000.0f, .shelfHz = 11080.0f, .shelfDb = 7.2f}}},
     .stackAfter = 0, .stack = blackPanel, .secondChannel = &stacks::blackPanelNormal,
     .powerGainDb = 0.8f, .sag = 0.1f, .presenceHz = 4200.0f, .depthHz = 90.0f,
     .outputDb = -2.9f,
     .panel = "input bright2=Normal_Bright volume2=Normal_Volume treble2=Normal_Treble middle2=Normal_Middle bass2=Normal_Bass bright=Vibrato_Bright gain=Vibrato_Volume treble middle bass reverb speed intensity", .reverbInto = 1, .slowestHz = 3.1f, .fastestHz = 11.9f},
    // A scooped American stack before Volume, op-amps and no sag.
    {.type = "amp.glasswing", .name = "Glasswing", .group = "Clean",
     .description = "Solid-state clean: fast, flat and very hard to push into breakup.", .defaultCab = "cab.closed112",
     .gainMinDb = -20.0f, .gainMaxDb = 17.0f, .inputHighPassHz = 5.0f, .brightDb = 4.0f,
     .stages = 1, .preamp = {{{.gainDb = 4.0f, .bias = 0.0f, .couplingHz = 5.0f, .darkHz = 18000.0f, .hard = true}}},
     .stackAfter = 0, .stack = jazz,
     .powerGainDb = -10.0f, .sag = 0.0f, .presenceHz = 4800.0f, .depthHz = 80.0f,
     .outputDb = 5.8f,
     .panel = "bright gain=Volume treble middle bass"},
    // One Tone knob and one 6V6.
    {.type = "amp.hearthlight", .name = "Hearthlight", .group = "Clean",
     .description = "Small, warm combo with soft edges that blooms when you dig in.", .defaultCab = "cab.combo110",
     .gainMinDb = -16.0f, .gainMaxDb = 20.0f, .inputHighPassHz = 10.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.25f, .couplingHz = 8.0f, .darkHz = 8000.0f}, {.gainDb = 2.0f, .bias = 0.15f, .couplingHz = 28.0f, .darkHz = 8000.0f}}},
     .stackAfter = 0, .eq = &oneKnob,
     .powerGainDb = -6.5f, .sag = 0.3f, .presenceHz = 2800.0f, .depthHz = 110.0f, .singleEnded = true,
     .outputDb = 4.7f,
     .panel = "treble=Tone gain=Volume"},
    // Its Vibrato channel as the AB763 drawing has it, in volts (SOURCES.md, Porchlight): a first tube, the tone
    // controls, the volume, a second tube, the 3.3M that lets the reverb in, a third tube, and 1 nF into the
    // phase inverter, which trims the lows.
    {.type = "amp.porchlight", .name = "Porchlight", .group = "Clean",
     .description = "A small American combo: scooped and sparkling, and it breaks up sweetly past halfway.", .defaultCab = "cab.open112",
     .inputHighPassHz = 20.0f, .brightDb = 0.0f, .brightFarads = 47.0e-12f,
     .stages = 3, .preamp = {{
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 257.0, 100e3, 1500.0, true, 190e3, 34e3}},
         {.couplingHz = 8.0f, .darkHz = 11000.0f, .valve = {&dsp::twelveAX7, 257.0, 100e3, 1640.0, true, 3.45e6, 100e3}, .passes = 0.102f},
         {.couplingHz = 60.0f, .darkHz = 40000.0f, .shelfHz = 11080.0f, .shelfDb = 7.2f, .valve = {&dsp::twelveAX7, 257.0, 100e3, 1640.0, true, 478e3, 150e3}, .passes = 0.5f}}},
     .stackAfter = 1, .volumeAfter = 1, .volumeFollowsStack = true, .stack = blackPanelSmall, .secondChannel = &stacks::blackPanelSmallNormal,
     .power = {.inverterGain = 19.0f, .clipVolts = 35.0f, .loopGain = 0.74f}, .sag = 0.012f, .presenceHz = 3800.0f, .depthHz = 105.0f,
     .outputDb = -13.5f,
     .panel = "input volume2=Normal_Volume treble2=Normal_Treble bass2=Normal_Bass gain=Vibrato_Volume treble bass reverb speed intensity", .reverbInto = 2, .slowestHz = 3.1f, .fastestHz = 11.9f},
    // Porchlight's smaller sister, with its own panel: no bright capacitor, no Middle knob and no master volume,
    // and 20 nF where that one has 1 nF, so the lows reach the power stage. Where each number is from: SOURCES.md.
    {.type = "amp.lamplight", .name = "Lamplight", .group = "Clean",
     .description = "A little American combo with one ten: round, sweet cleans that go soft and furry early, with its own spring reverb and tremolo.", .defaultCab = "cab.combo110",
     .gainMinDb = -35.0f, .gainMaxDb = 40.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.3f, .couplingHz = 8.0f, .darkHz = 11000.0f}, {.gainDb = 14.6f, .bias = 0.5f, .couplingHz = 8.0f, .darkHz = 11000.0f}}},
     .stackAfter = 0, .stack = blackPanelSmall,
     .powerGainDb = 0.0f, .sag = 0.7f, .presenceHz = 3800.0f, .depthHz = 105.0f,
     .outputDb = -6.7f,
     // The tremolo's range is where its oscillator's three capacitors (0.02, 0.01, 0.01 uF) and their resistors
     // (Speed's 3M and 100k, then 1M and 1M) shift the phase half a turn, at the Speed pot's two ends.
     .panel = "input gain=Volume treble bass reverb speed intensity", .reverbInto = 1, .slowestHz = 3.1f, .fastestHz = 11.9f},
    // The stack sits between the second and third tubes, whose cathodes are barely bypassed.
    {.type = "amp.highmoor", .name = "Highmoor", .group = "Clean",
     .description = "A hundred British watts that hardly bend: bold, tight and clear, and it loves pedals.", .defaultCab = "cab.stage412",
     .gainMinDb = -18.0f, .gainMaxDb = 19.0f, .inputHighPassHz = 35.0f, .brightDb = 6.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.1f, .couplingHz = 60.0f, .darkHz = 15000.0f, .shelfHz = 1500.0f, .shelfDb = 5.0f}, {.gainDb = 2.0f, .bias = 0.08f, .couplingHz = 35.0f, .darkHz = 15000.0f}}},
     .stackAfter = 1, .stack = loudClean, .secondInput = &stacks::loudCleanNormal,
     .powerGainDb = 8.0f, .sag = 0.08f, .presenceHz = 3600.0f, .depthHz = 85.0f,
     .outputDb = 1.3f,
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
