#pragma once

#include <cmath>

namespace openrig::dsp {

// A diode's volts for the current through it, forward: Shockley's law with the resistance of its own body in
// series. SOURCES.md, Redline in volts, has where each one's figures are from.
struct Diode
{
    double saturationAmps, slopeVolts, bodyOhms;

    double volts(double amps) const noexcept
    {
        return slopeVolts * std::log1p(amps / saturationAmps) + amps * bodyOhms;
    }
    // Two of them back to back, without their bodies: amps for the volts across the pair.
    double pairAmps(double volts) const noexcept { return 2.0 * saturationAmps * std::sinh(volts / slopeVolts); }
};

// A 1N4007 rectifier at 27 C.
inline constexpr Diode oneN4007{1.43733e-8, 1.80829 * 0.0258649, 0.0414712};
// A standard red 3 mm indicator lamp (gallium arsenide phosphide), fitted to its sheet's curve from 0.1 to 21 mA.
inline constexpr Diode redLamp{9.4370e-24, 1.3817 * 0.0258649, 11.51};

} // namespace openrig::dsp
