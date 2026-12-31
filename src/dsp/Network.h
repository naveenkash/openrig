#pragma once

#include <array>

namespace openrig::dsp {

// A handful of resistors and capacitors between two tubes and a grid, where every part loads every other:
// the volume and tone pots of an old amp. The whole network is solved together each sample: the capacitors
// remember, the rest is one small matrix worked out when a knob moves.
class Network
{
public:
    static constexpr int ground = -1, maxNodes = 11, maxCapacitors = 8;

    // Wiring it: start, name the parts, then say which node is listened to. Parts named in the same order
    // as last time keep what their capacitors remembered, so a knob can move while it plays.
    void start(int nodes, double sampleRate) noexcept;
    void resistor(int a, int b, double ohms) noexcept;    // a pot at its end stop is as good as shut
    void capacitor(int a, int b, double farads) noexcept; // none where this is zero
    // One of the two voltages coming in, through the resistance of what makes it.
    void source(int which, int node, double ohms) noexcept;
    // `share` of a second node's voltage can be added to what is heard.
    void listenAt(int node, int also = ground, double share = 0.0) noexcept;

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
        double out = outFromInput[0] * in[0] + outFromInput[1] * in[1];
        for (int j = 0; j < capacitors; ++j)
            out += outFromHeld[static_cast<std::size_t>(j)] * held[static_cast<std::size_t>(j)];
        held = next;
        return static_cast<float>(out);
    }

private:
    using Matrix = std::array<std::array<double, maxNodes>, maxNodes>;
    void join(int a, int b, double siemens) noexcept;

    struct Capacitor
    {
        int from = 0, to = 0;
        double siemens = 0.0; // what it looks like for one sample: 2 C over the sample's time
    };
    struct Source
    {
        int node = ground;
        double siemens = 0.0;
    };
    // While it is being wired.
    Matrix wired{};
    std::array<Capacitor, maxCapacitors> found{};
    std::array<Source, 2> sources{};
    int nodes = 0, count = 0;
    double rate = 0.0;

    int capacitors = 0;
    // Each capacitor's remembered current, and what the next one is made of.
    std::array<double, maxCapacitors> held{};
    std::array<std::array<double, maxCapacitors>, maxCapacitors> fromHeld{};
    std::array<std::array<double, 2>, maxCapacitors> fromInput{};
    std::array<double, maxCapacitors> outFromHeld{};
    std::array<double, 2> outFromInput{};
};

} // namespace openrig::dsp
