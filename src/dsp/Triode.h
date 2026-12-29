#pragma once

#include <cstddef>
#include <vector>

namespace openrig::dsp {

// What something with no memory does to a voltage, read from a table: straight lines between its
// points and beyond its ends. Filled off the audio thread.
class Curve
{
public:
    // `f` at `points` even steps from `from` to `to`.
    template <typename F> void fill(double from, double to, int points, F&& f)
    {
        table.resize(static_cast<std::size_t>(points));
        for (int i = 0; i < points; ++i)
            table[static_cast<std::size_t>(i)] = static_cast<float>(f(from + (to - from) * i / (points - 1)));
        lowest = static_cast<float>(from);
        highest = static_cast<float>(to);
        perVolt = static_cast<float>((points - 1) / (to - from));
        lowSlope = (table[1] - table[0]) * perVolt;
        highSlope = (table[table.size() - 1] - table[table.size() - 2]) * perVolt;
        restAtZero();
    }

    float at(float volts) const noexcept { return read(volts) - rest; }

    void scale(float by) noexcept
    {
        for (float& v : table)
            v *= by;
        lowSlope *= by;
        highSlope *= by;
        restAtZero();
    }

private:
    // Silence in has to be exact silence out, or every reset is a small step into the filters that
    // follow. Between two table points a straight line doesn't land on zero by itself.
    void restAtZero() noexcept
    {
        rest = 0.0f;
        rest = read(0.0f);
    }

    float read(float volts) const noexcept
    {
        const float place = (volts - lowest) * perVolt;
        if (place <= 0.0f)
            return table.front() + (volts - lowest) * lowSlope;
        const auto last = static_cast<float>(table.size() - 1);
        if (place >= last)
            return table.back() + (volts - highest) * highSlope;
        const auto i = static_cast<std::size_t>(place);
        return table[i] + (table[i + 1] - table[i]) * (place - static_cast<float>(i));
    }

    std::vector<float> table{0.0f, 0.0f};
    float lowest = 0.0f, highest = 1.0f, perVolt = 1.0f, lowSlope = 0.0f, highSlope = 0.0f, rest = 0.0f;
};

// A triode's currents from its voltages, in the form Dempwolf and Zölzer fitted to measured valves
// (DAFx-11): the cathode current follows the plate and grid voltages by a smoothed power law, and the
// grid takes current of its own once it nears the cathode. Volts in, amps out.
struct Triode
{
    double G, mu, gamma, C; // cathode current
    double Gg, xi, Cg, Ig0; // grid current

    double cathodeAmps(double plateToCathode, double gridToCathode) const noexcept;
    double gridAmps(double gridToCathode) const noexcept;
};

// A 12AX7 (ECC83, 7025): the second of the three valves Dempwolf and Zölzer measured, the one whose
// amplification is nearest the type's 100. SOURCES.md, Tubes, says how it sits against the data sheet.
inline constexpr Triode twelveAX7{2.173e-3, 100.2, 1.28, 3.19, 5.911e-4, 1.358, 11.76, 4.527e-8};

// One common-cathode stage as its drawing gives it.
struct TriodeStageParts
{
    const Triode* tube = nullptr;
    double supplyVolts = 0.0; // at the top of the plate resistor
    double plateOhms = 0.0;
    double cathodeOhms = 0.0;
    bool bypassed = true;    // a capacitor across the cathode resistor holds the cathode still
    double loadOhms = 0.0;   // what hangs on the plate past its coupling capacitor; 0 for nothing
    double sourceOhms = 0.0; // what the grid is fed through
};

// What such a stage does to a voltage, with nothing in it that remembers: its coupling capacitor is
// taken as charged to the idle plate voltage and a bypassed cathode as held at its idle voltage.
struct TriodeStage
{
    explicit TriodeStage(const TriodeStageParts& parts);

    // The plate's swing about its idle voltage, for a swing at the far end of the source resistance.
    // A stage turns the signal over.
    Curve swing;
    double idlePlateVolts = 0.0, idleCathodeVolts = 0.0;
    double gain = 0.0;       // of a small signal at idle: negative, since it inverts
    double outputOhms = 0.0; // what the plate looks like to the next part of the circuit
};

} // namespace openrig::dsp
