#pragma once

#include <array>

namespace openrig::dsp {

// Two volume pots that meet at one grid, as an old two-channel amp has them: each fed from its tube through a
// capacitor, each wiper through a mixing resistor to the grid they share.
struct TwoVolumesParts
{
    struct Side
    {
        double sourceOhms = 0.0;   // the tube that feeds it
        double feedFarads = 0.0;   // from that tube to the top of the pot
        double brightFarads = 0.0; // across the pot's upper part, where there is one
        double mixerFarads = 0.0;  // across its mixing resistor, where there is one
    };
    std::array<Side, 2> side{};
    double potOhms = 1.0e6, mixerOhms = 0.0;
    double gridFarads = 0.0; // what the grid they meet at looks like to them
};

// The voltage on that grid for the two tubes' voltages. Every part loads every other, so the whole network is
// solved together each sample: the capacitors remember, the rest is one small matrix worked out when a knob moves.
class TwoVolumes
{
public:
    // `first` and `second`: how much of each pot is under its wiper, 0..1.
    void set(const TwoVolumesParts& parts, double first, double second, double sampleRate) noexcept;
    void reset() noexcept { held.fill(0.0); }

    float process(float first, float second) noexcept
    {
        const double in[2] = {first, second};
        std::array<double, maxCapacitors> next{};
        for (int c = 0; c < capacitors; ++c)
        {
            const auto k = static_cast<std::size_t>(c);
            double across = fromInput[k][0] * in[0] + fromInput[k][1] * in[1];
            for (int j = 0; j < capacitors; ++j)
                across += fromHeld[k][static_cast<std::size_t>(j)] * held[static_cast<std::size_t>(j)];
            next[k] = across - held[k];
        }
        double grid = gridFromInput[0] * in[0] + gridFromInput[1] * in[1];
        for (int j = 0; j < capacitors; ++j)
            grid += gridFromHeld[static_cast<std::size_t>(j)] * held[static_cast<std::size_t>(j)];
        held = next;
        return static_cast<float>(grid);
    }

private:
    static constexpr int maxCapacitors = 7;
    int capacitors = 0;
    // Each capacitor's remembered current, and what the next one is made of.
    std::array<double, maxCapacitors> held{};
    std::array<std::array<double, maxCapacitors>, maxCapacitors> fromHeld{};
    std::array<std::array<double, 2>, maxCapacitors> fromInput{};
    std::array<double, maxCapacitors> gridFromHeld{};
    std::array<double, 2> gridFromInput{};
};

} // namespace openrig::dsp
