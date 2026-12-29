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

} // namespace openrig::dsp
