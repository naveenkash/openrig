// The bass amps. The notes say what each circuit
// does; SOURCES.md has the drawings, and which numbers are estimates.
#include "gear/amps/AmpBlock.h"
#include "gear/amps/AmpStacks.h"

namespace openrig::gear {

using namespace stacks;

namespace {
// clang-format off: one amp is six short lines, not thirty
const std::vector<AmpModel> models{
    {.type = "amp.deepwell", .name = "Deepwell", .group = "Bass",
     .description = "Round, punchy bass amp that growls when pushed.", .defaultCab = "cab.bass410",
     .gainMinDb = -18.0f, .gainMaxDb = 18.0f, .inputHighPassHz = 25.0f, .brightDb = 4.0f,
     .stages = 1, .preamp = {{{.gainDb = 6.0f, .bias = 0.1f, .couplingHz = 20.0f, .darkHz = 9000.0f}}},
     .stackAfter = 1, .stack = bassy,
     .powerGainDb = 10.0f, .sag = 0.3f, .presenceHz = 4000.0f, .depthHz = 60.0f,
     .outputDb = 3.0f},
    // A Baxandall network after soft octal tubes.
    {.type = "amp.undertow", .name = "Undertow", .group = "Bass",
     .description = "Vintage flip-top warmth: round, soft and woody.", .defaultCab = "cab.open115",
     .gainMinDb = -14.0f, .gainMaxDb = 20.0f, .inputHighPassHz = 10.0f, .brightDb = 2.0f,
     .stages = 1, .preamp = {{{.gainDb = 7.0f, .bias = 0.2f, .couplingHz = 18.0f, .darkHz = 5000.0f}}},
     .stackAfter = 1, .eq = &flipTop,
     .powerGainDb = 12.0f, .sag = 0.6f, .presenceHz = 2500.0f, .depthHz = 75.0f,
     .outputDb = 3.6f},
    // A Baxandall network and an 800 Hz midrange; unbypassed tubes and a stiff supply.
    {.type = "amp.groundswell", .name = "Groundswell", .group = "Bass",
     .description = "Big tube rock bass: huge lows and a growl that fills the room.", .defaultCab = "cab.bass810",
     .gainMinDb = -14.0f, .gainMaxDb = 22.0f, .inputHighPassHz = 10.0f, .brightDb = 4.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.12f, .couplingHz = 10.0f, .darkHz = 9000.0f}, {.gainDb = 4.0f, .bias = 0.1f, .couplingHz = 10.0f, .darkHz = 9000.0f}}},
     .stackAfter = 2, .eq = &bassStack, .lowSwitch = &ultraLow, .midSwitchHz = {220.0f, 800.0f, 3000.0f},
     .powerGainDb = 5.6f, .sag = 0.15f, .presenceHz = 3200.0f, .depthHz = 55.0f,
     .outputDb = -8.7f,
     .panel = "gain=Volume treble middle=Midrange bass bright=Ultra_Hi midfrequency=1_2_3 lowboost=Ultra_Lo"},
    // A tube, then active EQ and a transistor power stage.
    {.type = "amp.longwave", .name = "Longwave", .group = "Bass",
     .description = "Modern, fast and clean bass with an extended, even range.", .defaultCab = "cab.bass212",
     .gainMinDb = -20.0f, .gainMaxDb = 17.0f, .inputHighPassHz = 5.0f, .brightDb = 4.0f,
     .stages = 1, .preamp = {{{.gainDb = 4.0f, .bias = 0.1f, .couplingHz = 5.0f, .darkHz = 16000.0f}}},
     .stackAfter = 1, .eq = &studioBass,
     .powerGainDb = 5.0f, .sag = 0.0f, .presenceHz = 5000.0f, .depthHz = 50.0f,
     .outputDb = 11.4f},
    // 34 Hz low cut, transistors.
    {.type = "amp.foghorn", .name = "Foghorn", .group = "Bass",
     .description = "A seventies transistor giant: deep and hollow, with a rude fuzz as Gain comes up.", .defaultCab = "cab.horn118",
     .gainMinDb = -16.0f, .gainMaxDb = 27.0f, .inputHighPassHz = 34.0f, .brightDb = 0.0f,
     .stages = 2, .preamp = {{{.gainDb = 7.0f, .bias = 0.0f, .couplingHz = 18.0f, .darkHz = 5500.0f, .hard = true}, {.gainDb = 7.0f, .bias = 0.0f, .couplingHz = 18.0f, .darkHz = 5500.0f, .hard = true}}},
     .stackAfter = 2, .eq = &folded,
     .powerGainDb = 7.0f, .sag = 0.05f, .presenceHz = 2200.0f, .depthHz = 58.0f,
     .outputDb = -1.2f},
    // Active EQ whose mids sit 6 dB down at noon.
    {.type = "amp.switchback", .name = "Switchback", .group = "Bass",
     .description = "Fast, punchy transistor bass: growling mids and a hard, clean edge.", .defaultCab = "cab.bass210",
     .gainMinDb = -18.0f, .gainMaxDb = 20.0f, .inputHighPassHz = 45.0f, .brightDb = 5.0f,
     .stages = 2, .preamp = {{{.gainDb = 6.0f, .bias = 0.0f, .couplingHz = 60.0f, .darkHz = 9000.0f, .hard = true}, {.gainDb = 3.0f, .bias = 0.0f, .couplingHz = 60.0f, .darkHz = 9000.0f, .hard = true}}},
     .stackAfter = 0, .eq = &punch,
     .powerGainDb = 6.0f, .sag = 0.0f, .presenceHz = 2600.0f, .depthHz = 110.0f,
     .outputDb = 6.1f},
};
// clang-format on
} // namespace

const std::vector<AmpModel>& bassAmps() { return models; }

} // namespace openrig::gear
