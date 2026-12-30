#include "dsp/Tube.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {

namespace {

// log(1 + exp(x)) without overflowing.
double softPlus(double x) noexcept { return x > 30.0 ? x : std::log1p(std::exp(x)); }

double above(double x) noexcept { return std::max(x, 0.0); }

} // namespace

double Tube::gridAmps(double grid) const noexcept
{
    const double over = gridSharpness > 0.0 ? softPlus(gridSharpness * grid) / gridSharpness : above(grid);
    return over <= 0.0 ? gridTrickle : gridAmpsAtOneVolt * std::pow(over, gridPower) + gridTrickle;
}

double Tube::plateAmps(double plate, double grid) const noexcept
{
    if (plate <= 0.0)
        return 0.0;
    const double driven = plate / kp * softPlus(kp * (1.0 / mu + grid / std::sqrt(kvb + plate * plate)));
    return 2.0 * std::pow(driven, exponent) / kg1;
}

double Tube::sentAmps(double screen, double grid) const noexcept
{
    if (screen <= 0.0)
        return 0.0;
    const double driven = screen / kp * softPlus(kp * (1.0 / mu + grid / screen));
    return 2.0 * std::pow(driven, exponent) / kg1;
}

double Tube::plateShare(double plate) const noexcept { return std::atan(above(plate) / kvb); }

double Tube::screenAmps(double screen, double grid) const noexcept
{
    if (screen <= 0.0)
        return 0.0;
    if (softScreen)
        return std::pow(screen / kp * softPlus(kp * (1.0 / mu + grid / screen)), exponent) / kg2;
    return std::pow(above(grid + screen / mu), exponent) / kg2;
}

Tube::Amps Tube::amps(double plate, double screen, double grid) const noexcept
{
    return {sentAmps(screen, grid) * plateShare(plate), screenAmps(screen, grid), gridAmps(grid)};
}

} // namespace openrig::dsp
