// Amps worked out from a drawing, against a real one somebody measured. A drawing gives the parts; only a real
// amp says where it breaks up, so each figure here is a capture's, taken at the settings its maker states and
// with its input level stated (SOURCES.md, Against real amps).
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <utility>
#include <vector>

using namespace openrig;
using namespace openrig::test;

namespace {

struct RealAmp
{
    const char* type;
    std::vector<std::pair<const char*, float>> knobs;
    // The level of a 1 kHz note, in dB below the 4.36 V peak the amps take as full scale, at which the real
    // amp has lost 3 dB of the gain it gives a quiet note.
    double lost3At;
};

// The level at which the amp has lost `lost` dB of its quiet gain, stepping a 1 kHz note up 2 dB at a time.
double levelWhereGainHasFallen(const RealAmp& real, double lost)
{
    gear::AmpBlock amp(ampNamed(real.type));
    for (const auto& [id, value] : real.knobs)
        set(amp, id, value);
    Runner r(amp);
    const double step = 0.3, from = -60.0;
    double quiet = 0.0, before = 0.0;
    for (double level = from; level <= 0.0; level += 2.0)
    {
        auto x = sine(1000.0, static_cast<float>(std::pow(10.0, level / 20.0)), step);
        r.run(x);
        const double gain = 20.0 * std::log10(toneBetween(x, 0, 1000.0, step / 2.0, step)) - level;
        if (level == from)
            quiet = gain;
        else if (gain <= quiet - lost)
            return level - 2.0 + 2.0 * (quiet - lost - before) / (gain - before);
        before = gain;
    }
    return 1.0; // never
}

} // namespace

TEST_CASE("Amps from a drawing break up where a real one was measured to", "[amps][real]")
{
    // The tone knobs are the capture's own, read off a dial that runs 1 to 12 where the amp's does.
    const RealAmp real[] = {
        // A 1957 amp, its Bright volume at 4 of 12 and the lead in that channel alone.
        {"amp.bramble",
         {{"presence", 1.82f},
          {"middle", 10.0f},
          {"bass", 1.82f},
          {"treble", 2.73f},
          {"gain", 2.73f},
          {"volume2", 0.0f}},
         -15.9},
        // A 1957 amp, Tone 8 and the first volume 3 of 12.
        {"amp.haystack", {{"treble", 6.36f}, {"gain", 1.82f}, {"volume2", 0.0f}}, -33.0},
        // A 1968 amp, the first channel alone at 6.
        {"amp.foxglove",
         {{"presence", 2.0f}, {"bass", 2.0f}, {"middle", 7.0f}, {"treble", 4.0f}, {"gain", 6.0f}, {"volume2", 0.0f}},
         -48.8},
        // A 1964 amp, the first channel alone at 7 (dials that run 0 to 10).
        {"amp.amberline",
         {{"presence", 4.0f}, {"bass", 0.0f}, {"middle", 6.0f}, {"treble", 7.0f}, {"gain", 7.0f}, {"volume2", 0.0f}},
         -34.9},
    };
    for (const auto& amp : real)
    {
        INFO(amp.type);
        CHECK(levelWhereGainHasFallen(amp, 3.0) == Catch::Approx(amp.lost3At).margin(2.0));
    }
}

TEST_CASE("A note pushed to full scale keeps the level the circuit solved in time keeps", "[amps][real]")
{
    // The 1964 amp's settings again. A 1 kHz note at full scale ends 1.5 dB under the loudest the real amp gets
    // at any level, and 3.0 dB under on the drawing solved in time (SOURCES.md, What feeds the phase
    // inverter's grid). The capacitor in the inverter's lead once drained too slowly and the note ended 6.7 under.
    // The same solve with Treble at 0 and at 10, where the tone controls feed the grid through the least and
    // the most: 0.0 and 6.6 dB.
    const auto ends = [](float treble, double level) {
        gear::AmpBlock amp(ampNamed("amp.amberline"));
        for (const auto& [knob, at] : std::initializer_list<std::pair<const char*, float>>{
                 {"presence", 4.0f},
                 {"bass", 0.0f},
                 {"middle", 6.0f},
                 {"treble", treble},
                 {"gain", 7.0f},
                 {"volume2", 0.0f}})
            set(amp, knob, at);
        Runner r(amp);
        auto x = sine(1000.0, static_cast<float>(std::pow(10.0, level / 20.0)), 0.5);
        r.run(x);
        return 20.0 * std::log10(toneBetween(x, 0, 1000.0, 0.4, 0.5));
    };
    const std::pair<float, double> solved[] = {{0.0f, 0.0}, {7.0f, 3.0}, {10.0f, 6.6}};
    for (const auto& [treble, db] : solved)
    {
        double loudest = -200.0;
        for (double level = -30.0; level <= 0.0; level += 5.0)
            loudest = std::max(loudest, ends(treble, level));
        INFO(treble);
        CHECK(loudest - ends(treble, 0.0) == Catch::Approx(db).margin(2.0));
    }
}
