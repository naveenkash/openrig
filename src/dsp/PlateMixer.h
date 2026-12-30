#pragma once

#include "dsp/Curve.h"
#include "dsp/Tube.h"

#include <array>
#include <compare>
#include <memory>
#include <vector>

namespace openrig::dsp {

// Two triodes whose plates hang on one resistor, each with a volume pot's wiper on its grid: how the two
// channels of some British amps meet. Each has a resistor of its own under its cathode; the first's has a
// small capacitor across it, which holds that cathode still for the treble and lets it follow for the bass.
struct PlateMixerParts
{
    const Tube* tube = nullptr;
    double supplyVolts = 0.0, plateOhms = 0.0;     // the resistor both plates share, and what it hangs from
    double cathodeOhms = 0.0, cathodeFarads = 0.0; // under the first triode
    double otherCathodeOhms = 0.0;                 // under the second, with no capacitor
    double loadOhms = 0.0;                         // what the plates work into past their capacitors, at 1 kHz
    double potOhms = 0.0;                          // each volume pot
    std::array<double, 2> feedFarads{};            // from each channel's first tube to the top of its pot

    auto operator<=>(const PlateMixerParts&) const = default;
};

// What the pair does, worked out once from its parts, off the audio thread.
struct PlateMixerSolved
{
    explicit PlateMixerSolved(const PlateMixerParts& parts);

    PlateMixerParts parts;
    double idlePlateVolts = 0.0, cathodeVolts = 0.0, otherCathodeVolts = 0.0; // at rest
    // A small signal on each grid as it leaves the plates with nothing hung on them, at a pitch high enough
    // that the capacitor holds the first cathode.
    double gain = 0.0, otherGain = 0.0;
    double outputOhms = 0.0; // what the plates look like to the tone controls
    double recovers = 1.0;   // the tables have the load on; this much gives it back to whatever solves it again
    // A volt more on the first cathode is this many volts less on its grid, as its current sees it.
    double liftCounts = 1.0;

    struct Out
    {
        float plate, otherCathode; // the plates' swing about rest, and where the second cathode stands
        float amps, ampsRise;      // through the first triode beyond what it rests at, and per volt on its grid
        float plateRise;           // the plates' swing per volt on the first grid
    };
    // The first grid is given as the tube sees it with its cathode where it rests.
    Out at(float grid, float otherGrid) const noexcept;
    // What a grid takes with that many volts between it and its cathode, and how fast that rises.
    float gridAmps(float above) const noexcept { return taken.at(above) + takenLevel; }
    float gridRise(float above) const noexcept { return rise.at(above) + riseLevel; }

private:
    static constexpr std::size_t steps = 257;
    std::vector<float> plates, cathodes, firstAmps; // by the first grid, then the second
    double lowest = 0.0, perVolt = 1.0;
    float plateAtRest = 0.0f, ampsAtRest = 0.0f;
    Curve taken, rise;
    float takenLevel = 0.0f, riseLevel = 0.0f;
};

std::shared_ptr<const PlateMixerSolved> solved(const PlateMixerParts& parts);

// One channel of sound through it. What remembers is the capacitor into each pot, which a grid that is
// driven past its cathode charges, and the first cathode's own.
class PlateMixer
{
public:
    // `sourceOhms`: what each first tube's plate looks like to its capacitor.
    void prepare(std::shared_ptr<const PlateMixerSolved> circuit, double sourceOhms, double sampleRate);
    // How much of each pot is under its wiper, 0..1.
    void setVolumes(double first, double second) noexcept;
    void reset() noexcept;
    double outputOhms() const noexcept { return circuit->outputOhms; }
    // The two first tubes' plates in, as swings about rest; the shared plates' swing out.
    float process(float first, float second) noexcept;

private:
    struct Side
    {
        float share = 0.0f, seenOhms = 0.0f; // the wiper as a voltage behind a resistance
        float perSeries = 0.0f;              // amps into the capacitor for a volt left over
        float perAmp = 0.0f;                 // volts the capacitor gains in a sample for each amp
        float charge = 0.0f, grid = 0.0f;
    };
    float settle(Side& side, float volts, float cathode) noexcept;

    std::shared_ptr<const PlateMixerSolved> circuit;
    std::array<Side, 2> sides;
    double fedThrough = 0.0, rate = 0.0;
    // Where the first cathode rests and how far its capacitor has let it move; the second cathode.
    float held = 0.0f, lift = 0.0f, lifted = 0.0f;
    float charging = 0.0f; // amps into that capacitor a sample ago
    float liftCounts = 1.0f, perFarad = 0.0f, perCathodeOhm = 0.0f, recovers = 1.0f;
};

} // namespace openrig::dsp
