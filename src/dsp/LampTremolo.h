#pragma once

#include <cmath>

namespace openrig::dsp {

// A tremolo made of a lamp and a light-dependent resistor: an oscillator lights the lamp for part of each
// turn, the resistor in front of it falls, and it pulls the signal down through the lower part of the
// Intensity pot. The resistor is slow, and slower to let go than to take hold, so the level drops quickly
// and comes back late.
struct LampTremoloParts
{
    double potOhms;    // the Intensity pot, from the signal to ground
    double sourceOhms; // what feeds the pot
    double litOhms;    // the resistor under a lamp left on
    double litShare;   // of each turn, how long the lamp is on
    double onSeconds, offSeconds;
};

class LampTremolo
{
public:
    void prepare(const LampTremoloParts& parts, double sampleRate) noexcept
    {
        pot = static_cast<float>(parts.potOhms);
        source = static_cast<float>(parts.sourceOhms);
        lit = static_cast<float>(1.0 / parts.litOhms);
        rise = static_cast<float>(1.0 - std::exp(-1.0 / (parts.onSeconds * sampleRate)));
        fall = static_cast<float>(1.0 - std::exp(-1.0 / (parts.offSeconds * sampleRate)));
        atRest = (pot + source) / pot;
        conductance = 0.0f;
    }

    void reset() noexcept { conductance = 0.0f; }

    // What is left of the signal, against the lamp never lighting. `above` is the share of the pot between
    // the signal and the wiper: all of it with Intensity at 0, none at 10.
    float process(bool lampOn, float above) noexcept
    {
        conductance += lampOn ? (lit - conductance) * rise : -conductance * fall;
        const float below = pot * (1.0f - above);
        const float seen = pot * above + below / (1.0f + below * conductance);
        return atRest * seen / (seen + source);
    }

private:
    float pot = 1.0f, source = 0.0f, lit = 0.0f, rise = 0.0f, fall = 0.0f, atRest = 1.0f, conductance = 0.0f;
};

} // namespace openrig::dsp
