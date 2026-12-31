#pragma once

#include "dsp/Curve.h"
#include "dsp/Diode.h"
#include "dsp/Triode.h"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <memory>
#include <vector>

namespace openrig::dsp {

// A lead channel as one British head of the 1980s has it, between two of its tubes. The plate in front feeds
// a point where two lamps back to back, in a row with rectifier diodes, clip the note to a few volts; a volume
// of its own (the Lead Master) hangs on that point, and its wiper reaches the next grid through a resistor.
// That grid has a resistor from its own stage's output back to it, and a second pair of diodes behind a
// resistor of their own, with a capacitor across them.
struct LeadChannelParts
{
    // The stage in front: the capacitors across its plate resistor and under its cathode.
    double plateFarads = 0.0, cathodeFarads = 0.0;
    double leadFarads = 0.0;     // in that plate's lead
    double plateLoadOhms = 0.0;  // from the lead to ground, past that capacitor
    double feedOhms = 0.0;       // from there to the clipping point
    const Diode* lamp = nullptr; // one of the two back to back
    const Diode* diode = nullptr;
    int diodesUp = 0, diodesDown = 0; // in a row with the lamps, for each way the current goes
    double clipFarads = 0.0;          // across the clipper
    double volumePotOhms = 0.0;
    double gridOhms = 0.0;                     // from its wiper to the grid
    double gridLeakOhms = 0.0;                 // from the grid to ground
    double clampOhms = 0.0, clampFarads = 0.0; // to the second pair of diodes, and the capacitor across them
    double feedbackOhms = 0.0;                 // from the stage's output back to its grid
    // The stage, with all that hangs on its plate as its load. Its grid is the point solved here.
    TriodeStageParts valve{};
    double gridPlateFarads = 0.0, gridCathodeFarads = 0.0; // the tube's own
    double passes = 1.0;                                   // the share of its output that goes on to the next stage

    auto operator<=>(const LeadChannelParts&) const = default;
};

// A current that goes by one voltage alone, read from a table with how fast it rises there.
class Law
{
public:
    struct At
    {
        double amps, perVolt;
    };
    template <typename F> void fill(double from, double to, int points, F&& f)
    {
        table.resize(static_cast<std::size_t>(points));
        for (int i = 0; i < points; ++i)
            table[static_cast<std::size_t>(i)] = f(from + (to - from) * i / (points - 1));
        lowest = from;
        perStep = (points - 1) / (to - from);
        const double rest = at(0.0).amps; // nothing across it, nothing through it
        for (double& v : table)
            v -= rest;
    }
    At at(double volts) const noexcept
    {
        const double place = (volts - lowest) * perStep;
        const auto last = table.size() - 2;
        const auto i = place <= 0.0 ? 0 : std::min(static_cast<std::size_t>(place), last);
        const double rise = table[i + 1] - table[i];
        return {table[i] + rise * (place - static_cast<double>(i)), rise * perStep};
    }

private:
    std::vector<double> table{0.0, 0.0};
    double lowest = 0.0, perStep = 1.0;
};

// What those parts do, worked out once, off the audio thread.
struct LeadChannelSolved
{
    explicit LeadChannelSolved(const LeadChannelParts& parts);

    LeadChannelParts parts;
    Law clip;          // what the lamps and diodes take, by the volts on the clipping point
    Law clamp;         // what the second pair takes, by the volts across it
    Law grid;          // what leaves the grid's point into the grid and the feedback resistor, by the grid's volts
    Curve plate;       // the stage's output for those volts, as the next stage gets it
    double gain = 0.0; // of the stage alone, for a small signal: negative
    double gridFarads = 0.0; // what the grid looks like to what feeds it
};

std::shared_ptr<const LeadChannelSolved> solved(const LeadChannelParts& parts);

// One channel of sound through it. What remembers is the capacitors: under the cathode in front and across
// its plate resistor, in its plate's lead, across the clipper, across the second pair of diodes, and the
// grid's own.
class LeadChannel
{
public:
    void prepare(std::shared_ptr<const LeadChannelSolved> circuit, double sampleRate) noexcept;
    // `front`: the stage in front. `volume`: how far the pot is turned up, 0..1.
    void set(const StageAtRest& front, double volume) noexcept;
    void reset() noexcept;
    // Volts in: what that tube's grid asks of its plate, before the tube's own resistance (mu times the grid's
    // swing, turned over). Volts out: the stage's.
    float process(float volts) noexcept;
    // What the channel hangs on the plate in front, for that stage's own grid.
    PlateLoad frontLoad() const noexcept { return onFront; }

private:
    // The points that follow from their neighbours (inside the tube in front, its plate, its lead past the
    // capacitor, the pot's wiper), then the three with a law on them (the clipper, the grid, the second pair).
    enum { inside, plate, lead, wiper, follow, clip = follow, grid, clamp, count };
    enum { cathodeCap, plateCap, leadCap, clipCap, gridCap, clampCap, caps };
    static constexpr int laws = count - follow;
    using Row = std::array<double, follow>;
    void fold(const std::array<std::array<double, count>, count>& wired) noexcept;

    std::shared_ptr<const LeadChannelSolved> circuit;
    double rate = 0.0, perSource = 0.0;
    std::array<double, caps> step{}, held{}; // each capacitor as it looks for one sample, and what it remembers
    // The following points for a current into each of them, and for a volt on each point with a law.
    std::array<Row, follow> fromInto{};
    std::array<std::array<double, laws>, follow> fromLaw{};
    std::array<Row, laws> intoLaw{}; // what a current into a following point puts into each point with a law
    // The three with laws once the others are folded in: each end only meets the grid.
    double clipSelf = 0.0, clipGrid = 0.0, gridSelf = 0.0, gridClamp = 0.0, clampSelf = 0.0;
    std::array<double, laws> volts{};
    PlateLoad onFront{};
};

} // namespace openrig::dsp
