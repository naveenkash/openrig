#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

// What the power section's solvers share.
namespace openrig::dsp::solve {

// The root of a function that rises through zero between two bounds.
template <typename F> double rootBetween(double low, double high, int steps, F&& f) noexcept
{
    for (int i = 0; i < steps; ++i)
    {
        const double mid = 0.5 * (low + high);
        (f(mid) < 0.0 ? low : high) = mid;
    }
    return 0.5 * (low + high);
}

// Reads column `which` of rows sorted by their first column, straight between neighbours. Asked for
// rising values only, so it never looks back.
template <std::size_t N> auto between(const std::vector<std::array<double, N>>& rows, std::size_t which)
{
    return [&rows, which, at = std::size_t{0}](double volts) mutable {
        while (at + 2 < rows.size() && rows[at + 1][0] < volts)
            ++at;
        const auto &a = rows[at], &b = rows[at + 1];
        const double along = std::clamp((volts - a[0]) / std::max(1.0e-12, b[0] - a[0]), 0.0, 1.0);
        return a[which] + (b[which] - a[which]) * along;
    };
}

} // namespace openrig::dsp::solve
