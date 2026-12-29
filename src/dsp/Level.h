#pragma once

#include <cmath>
#include <numbers>

namespace openrig::dsp {

// What a full-scale sample stands for inside a rig: a sine that just reaches 1.0 is a signal of this
// many dBu at the guitar lead. The built-in gear's circuits are worked out in volts against it, a
// capture that says what level it was made at is brought to it, and the input is brought to it from
// the interface's own figure once the player has given one (Preferences). Until then the interface
// is taken to be this: 12 dBu is the instrument input of the commonest ones at their lowest gain
// (SOURCES.md, Levels).
inline constexpr double fullScaleDbu = 12.0;

// The interfaces a player can describe: none takes less or more than this at full scale.
inline constexpr double quietestInterfaceDbu = 0.0, loudestInterfaceDbu = 30.0;

// The peak of a sine of so many dBu, in volts. 0 dBu is 0.7746 V RMS.
inline double peakVolts(double dbu) noexcept { return 0.7746 * std::numbers::sqrt2 * std::pow(10.0, dbu / 20.0); }

// What a sample of 1.0 is in volts.
inline const double fullScaleVolts = peakVolts(fullScaleDbu);

} // namespace openrig::dsp
