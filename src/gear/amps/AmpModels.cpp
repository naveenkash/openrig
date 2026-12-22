// The clean amps, and the list of every built-in amp in browser order. The notes say what each circuit
// follows; SOURCES.md has the drawings, and which numbers are estimates.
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
    // Twin Reverb AB763: the stack comes before Volume; heavy feedback, silicon rectifier.
    {.type = "amp.silverbell", .name = "Silverbell", .group = "Clean",
     .description = "Big, loud and glassy: a tall-headroom combo that stays clean on stage.", .defaultCab = "cab.open212",
     .gainMinDb = -20.0f, .gainMaxDb = 15.0f, .inputHighPassHz = 8.0f, .brightDb = 7.0f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.12f, .couplingHz = 8.0f, .darkHz = 14000.0f}, {.gainDb = 0.0f, .bias = 0.08f, .couplingHz = 60.0f, .darkHz = 14000.0f}}},
     .stackAfter = 0, .stack = blackPanel,
     .powerGainDb = 7.0f, .sag = 0.1f, .presenceHz = 4200.0f, .depthHz = 90.0f,
     .outputDb = 6.3f},
    // JC-120 service sheet: a Fender-type stack before Volume, op-amps and no sag.
    {.type = "amp.glasswing", .name = "Glasswing", .group = "Clean",
     .description = "Solid-state clean: fast, flat and very hard to push into breakup.", .defaultCab = "cab.closed112",
     .gainMinDb = -20.0f, .gainMaxDb = 17.0f, .inputHighPassHz = 5.0f, .brightDb = 4.0f,
     .stages = 1, .preamp = {{{.gainDb = 4.0f, .bias = 0.0f, .couplingHz = 5.0f, .darkHz = 18000.0f, .hard = true}}},
     .stackAfter = 0, .stack = jazz,
     .powerGainDb = 4.0f, .sag = 0.0f, .presenceHz = 4800.0f, .depthHz = 80.0f,
     .outputDb = 5.1f},
    // Princeton 5F2-A: one Tone knob and one 6V6.
    {.type = "amp.hearthlight", .name = "Hearthlight", .group = "Clean",
     .description = "Small, warm combo with soft edges that blooms when you dig in.", .defaultCab = "cab.combo110",
     .gainMinDb = -16.0f, .gainMaxDb = 20.0f, .inputHighPassHz = 10.0f, .brightDb = 4.0f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.25f, .couplingHz = 8.0f, .darkHz = 8000.0f}, {.gainDb = 2.0f, .bias = 0.15f, .couplingHz = 28.0f, .darkHz = 8000.0f}}},
     .stackAfter = 0, .eq = &oneKnob,
     .powerGainDb = 11.0f, .sag = 0.3f, .presenceHz = 2800.0f, .depthHz = 110.0f, .singleEnded = true,
     .outputDb = 4.1f},
    // Deluxe Reverb AB763. The 1 nF into the phase inverter trims the lows.
    {.type = "amp.porchlight", .name = "Porchlight", .group = "Clean",
     .description = "A small American combo: scooped and sparkling, and it breaks up sweetly past halfway.", .defaultCab = "cab.open112",
     .gainMinDb = -14.0f, .gainMaxDb = 22.0f, .inputHighPassHz = 20.0f, .brightDb = 5.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.15f, .couplingHz = 8.0f, .darkHz = 11000.0f}, {.gainDb = 2.0f, .bias = 0.2f, .couplingHz = 60.0f, .darkHz = 11000.0f}}},
     .stackAfter = 0, .stack = deluxeReverb,
     .powerGainDb = 12.0f, .sag = 0.6f, .presenceHz = 3800.0f, .depthHz = 105.0f,
     .outputDb = 0.2f},
    // DR103, serial 903: the stack sits between the second and third tubes, whose cathodes are barely bypassed.
    {.type = "amp.highmoor", .name = "Highmoor", .group = "Clean",
     .description = "A hundred British watts that hardly bend: bold, tight and clear, and it loves pedals.", .defaultCab = "cab.stage412",
     .gainMinDb = -18.0f, .gainMaxDb = 19.0f, .inputHighPassHz = 35.0f, .brightDb = 6.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.1f, .couplingHz = 60.0f, .darkHz = 15000.0f, .shelfHz = 1500.0f, .shelfDb = 5.0f}, {.gainDb = 2.0f, .bias = 0.08f, .couplingHz = 35.0f, .darkHz = 15000.0f}}},
     .stackAfter = 1, .stack = loudClean,
     .powerGainDb = 8.0f, .sag = 0.08f, .presenceHz = 3600.0f, .depthHz = 85.0f,
     .outputDb = 1.3f},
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
