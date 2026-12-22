// The lead amps. The notes say what each circuit
// follows; SOURCES.md has the drawings, and which numbers are estimates.
#include "gear/amps/AmpBlock.h"
#include "gear/amps/AmpStacks.h"

namespace openrig::gear {

using namespace stacks;

namespace {
// clang-format off: one amp is six short lines, not thirty
const std::vector<AmpModel> models{
    // Silver Jubilee 2555: diodes clip between the tubes. Its stack is not a standard one; this is the nearest fit.
    {.type = "amp.redline", .name = "Redline", .group = "Lead",
     .description = "Singing high-gain lead with plenty of sustain.", .defaultCab = "cab.vintage412",
     .gainMinDb = -24.0f, .gainMaxDb = 24.0f, .inputHighPassHz = 10.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.25f, .couplingHz = 10.0f, .darkHz = 9000.0f, .shelfHz = 232.0f, .shelfDb = 8.6f}, {.gainDb = 10.0f, .bias = 0.05f, .couplingHz = 10.0f, .darkHz = 9000.0f, .hard = true}, {.gainDb = 6.0f, .bias = 0.15f, .couplingHz = 8.0f, .darkHz = 7000.0f}}},
     .stackAfter = 3, .stack = jubilee,
     .powerGainDb = 10.0f, .sag = 0.3f, .presenceHz = 3000.0f, .depthHz = 90.0f,
     .outputDb = -5.5f},
    {.type = "amp.ironclad", .name = "Ironclad", .group = "Lead",
     .description = "Tight, aggressive modern high gain for heavy riffs.", .defaultCab = "cab.modern412",
     .gainMinDb = -18.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 160.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 14.0f, .bias = 0.3f, .couplingHz = 220.0f, .darkHz = 6500.0f}, {.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 220.0f, .darkHz = 6500.0f}, {.gainDb = 8.0f, .bias = 0.15f, .couplingHz = 220.0f, .darkHz = 6500.0f}}},
     .stackAfter = 3, .stack = modern,
     .powerGainDb = 8.0f, .sag = 0.15f, .presenceHz = 3600.0f, .depthHz = 85.0f,
     .outputDb = -6.4f},
    // 2203: a cold 10k stage straight after the gain knob, then a warm one.
    {.type = "amp.nightjar", .name = "Nightjar", .group = "Lead",
     .description = "A hot-rodded rock head: tighter and angrier, with a cutting upper-mid edge.", .defaultCab = "cab.vintage412",
     .gainMinDb = -22.0f, .gainMaxDb = 24.0f, .inputHighPassHz = 8.0f, .brightDb = 4.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = -0.75f, .couplingHz = 7.0f, .darkHz = 8500.0f, .shelfHz = 232.0f, .shelfDb = 8.6f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 7.0f, .darkHz = 8500.0f, .shelfHz = 1400.0f, .shelfDb = 5.0f}, {.gainDb = 5.0f, .bias = 0.1f, .couplingHz = 7.0f, .darkHz = 9000.0f}}},
     .stackAfter = 3, .stack = superLead,
     .powerGainDb = 11.0f, .sag = 0.3f, .presenceHz = 3300.0f, .depthHz = 95.0f,
     .outputDb = -5.0f},
    // Mark IIC+: a Fender stack before everything, then four tubes with 1 nF darkening the lead path. Its graphic EQ is a separate unit here.
    {.type = "amp.stormglass", .name = "Stormglass", .group = "Lead",
     .description = "Liquid, vocal lead with long sustain and smooth highs.", .defaultCab = "cab.closed112",
     .gainMinDb = -24.0f, .gainMaxDb = 22.0f, .inputHighPassHz = 10.0f, .brightDb = 0.0f,
     .stages = 4, .preamp = {{{.gainDb = 9.0f, .bias = 0.15f, .couplingHz = 20.0f, .darkHz = 9000.0f, .shelfHz = 387.0f, .shelfDb = 4.7f}, {.gainDb = 11.0f, .bias = 0.2f, .couplingHz = 20.0f, .darkHz = 3000.0f}, {.gainDb = 8.0f, .bias = 0.2f, .couplingHz = 20.0f, .darkHz = 7000.0f, .shelfHz = 439.0f, .shelfDb = 6.0f}, {.gainDb = 5.0f, .bias = 0.15f, .couplingHz = 20.0f, .darkHz = 8000.0f}}},
     .stackAfter = 0, .stack = blackPanel,
     .powerGainDb = 10.0f, .sag = 0.45f, .presenceHz = 2600.0f, .depthHz = 100.0f,
     .outputDb = -4.0f},
    // Dual Rectifier, Rev F, red channel: a very cold 39k stage with 1 nF across it.
    {.type = "amp.blackthorn", .name = "Blackthorn", .group = "Lead",
     .description = "Huge, scooped rectified wall: deep lows and saturated, grinding gain.", .defaultCab = "cab.oversize412",
     .gainMinDb = -16.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 3000.0f, .shelfHz = 145.0f, .shelfDb = 8.6f}, {.gainDb = 12.0f, .bias = -0.95f, .couplingHz = 12.0f, .darkHz = 2000.0f, .shelfHz = 250.0f, .shelfDb = 5.0f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 9000.0f, .shelfHz = 145.0f, .shelfDb = 4.3f}}},
     .stackAfter = 3, .stack = recto,
     .powerGainDb = 9.0f, .sag = 0.5f, .presenceHz = 3800.0f, .depthHz = 70.0f,
     .outputDb = -4.6f},
    // Powerball lead channel: stiff supply, and a 220 nF bass cap that restores the lows after the clipping.
    {.type = "amp.sawtooth", .name = "Sawtooth", .group = "Lead",
     .description = "Precise, dry high gain that keeps every note of a fast riff apart.", .defaultCab = "cab.modern412",
     .gainMinDb = -20.0f, .gainMaxDb = 30.0f, .inputHighPassHz = 40.0f, .brightDb = 0.0f,
     .stages = 3, .preamp = {{{.gainDb = 13.0f, .bias = 0.15f, .couplingHz = 8.0f, .darkHz = 9000.0f}, {.gainDb = 12.0f, .bias = 0.1f, .couplingHz = 8.0f, .darkHz = 9000.0f, .shelfHz = 120.0f, .shelfDb = 4.0f}, {.gainDb = 8.0f, .bias = 0.08f, .couplingHz = 8.0f, .darkHz = 9000.0f}}},
     .stackAfter = 3, .stack = powerball,
     .powerGainDb = 7.0f, .sag = 0.08f, .presenceHz = 4000.0f, .depthHz = 95.0f,
     .outputDb = -6.7f},
    {.type = "amp.evensong", .name = "Evensong", .group = "Lead",
     .description = "Focused lead with a strong midrange push, from a sweet crunch to singing gain.", .defaultCab = "cab.closed112",
     .gainMinDb = -22.0f, .gainMaxDb = 26.0f, .inputHighPassHz = 120.0f, .brightDb = 3.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 180.0f, .darkHz = 6500.0f}, {.gainDb = 9.0f, .bias = 0.15f, .couplingHz = 180.0f, .darkHz = 6500.0f}, {.gainDb = 5.0f, .bias = 0.1f, .couplingHz = 180.0f, .darkHz = 6500.0f}}},
     .stackAfter = 3, .stack = american,
     .powerGainDb = 10.0f, .sag = 0.25f, .presenceHz = 2900.0f, .depthHz = 110.0f,
     .outputDb = -5.7f},
    // SLO-100: warm, then a cold 39k stage, then warm; everything before the stack.
    {.type = "amp.skylark", .name = "Skylark", .group = "Lead",
     .description = "A smooth, soaring solo head: thick notes, a crisp edge and sustain for days.", .defaultCab = "cab.heavy212",
     .gainMinDb = -20.0f, .gainMaxDb = 27.0f, .inputHighPassHz = 8.0f, .brightDb = 3.0f,
     .stages = 3, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f, .shelfHz = 145.0f, .shelfDb = 8.6f}, {.gainDb = 12.0f, .bias = -0.9f, .couplingHz = 12.0f, .darkHz = 1600.0f, .shelfHz = 250.0f, .shelfDb = 5.0f}, {.gainDb = 8.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f}}},
     .stackAfter = 3, .stack = soloHead,
     .powerGainDb = 11.0f, .sag = 0.2f, .presenceHz = 3400.0f, .depthHz = 120.0f,
     .outputDb = -6.6f},
    // 5150: like the solo head, with more tubes.
    {.type = "amp.thornback", .name = "Thornback", .group = "Lead",
     .description = "Brown, saturated and percussive: a wall of gain with a snarling midrange.", .defaultCab = "cab.bright412",
     .gainMinDb = -20.0f, .gainMaxDb = 28.0f, .inputHighPassHz = 8.0f, .brightDb = 0.0f,
     .stages = 4, .preamp = {{{.gainDb = 12.0f, .bias = 0.2f, .couplingHz = 12.0f, .darkHz = 11000.0f, .shelfHz = 145.0f, .shelfDb = 8.6f}, {.gainDb = 12.0f, .bias = -0.95f, .couplingHz = 15.0f, .darkHz = 2100.0f, .shelfHz = 230.0f, .shelfDb = 5.0f}, {.gainDb = 9.0f, .bias = 0.2f, .couplingHz = 15.0f, .darkHz = 11000.0f, .shelfHz = 145.0f, .shelfDb = 4.3f}, {.gainDb = 6.0f, .bias = 0.15f, .couplingHz = 15.0f, .darkHz = 9000.0f}}},
     .stackAfter = 4, .stack = blockLetter,
     .powerGainDb = 8.0f, .sag = 0.2f, .presenceHz = 4200.0f, .depthHz = 100.0f,
     .outputDb = -5.7f},
    // Overdrive Special, an early drawing: 2.2 nF into the drive knob, and no cold stage.
    {.type = "amp.goldfinch", .name = "Goldfinch", .group = "Lead",
     .description = "Round, singing overdrive from a rare kind of boutique combo: warm, and never harsh.", .defaultCab = "cab.closed112",
     .gainMinDb = -24.0f, .gainMaxDb = 21.0f, .inputHighPassHz = 20.0f, .brightDb = 4.0f,
     .stages = 3, .preamp = {{{.gainDb = 10.0f, .bias = 0.15f, .couplingHz = 175.0f, .darkHz = 9000.0f}, {.gainDb = 8.0f, .bias = 0.1f, .couplingHz = 90.0f, .darkHz = 6000.0f, .shelfHz = 176.0f, .shelfDb = 3.0f}, {.gainDb = 4.0f, .bias = 0.1f, .couplingHz = 20.0f, .darkHz = 6000.0f}}},
     .stackAfter = 0, .stack = odSpecial,
     .powerGainDb = 10.0f, .sag = 0.35f, .presenceHz = 2700.0f, .depthHz = 100.0f,
     .outputDb = -1.3f},
    // RG100ES: transistors into zeners and diodes, then a low-impedance stack.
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
