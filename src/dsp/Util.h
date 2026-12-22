#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::dsp {

// dB to linear gain. Values within 0.001 dB of zero are exactly unity, so a
// control at 0 dB is bit-transparent. At or below floorDb the gain is 0.
inline float dbToGain(float db, float floorDb = -100.0f) noexcept
{
    if (std::abs(db) < 1.0e-3f)
        return 1.0f;
    if (db <= floorDb)
        return 0.0f;
    return std::pow(10.0f, db * 0.05f);
}

inline float gainToDb(float gain, float floorDb = -100.0f) noexcept
{
    return gain > 0.0f ? std::max(floorDb, 20.0f * std::log10(gain)) : floorDb;
}

inline constexpr float halfPi = std::numbers::pi_v<float> * 0.5f;

// Equal-power crossfade weights for position t in [0, 1]. Right for
// unrelated signals (two different reverbs).
inline void equalPower(float t, float& from, float& to) noexcept
{
    t = std::clamp(t, 0.0f, 1.0f);
    from = std::cos(t * halfPi);
    to = std::sin(t * halfPi);
}

// Raised-cosine crossfade whose weights sum to one. Right for related
// signals (two captures of similar amps): no level bump mid-fade.
inline void raisedCosine(float t, float& from, float& to) noexcept
{
    t = std::clamp(t, 0.0f, 1.0f);
    const float c = std::cos(t * halfPi);
    from = c * c;
    to = 1.0f - from;
}

// Straight up to a rounded corner, then flat at 1.
inline float hardClip(float v) noexcept
{
    v = std::clamp(v, -1.5f, 1.5f);
    return v - v * v * v * (4.0f / 27.0f);
}

inline float softClip(float x) noexcept
{
    if (x > 3.0f)
        return 1.0f;
    if (x < -3.0f)
        return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

} // namespace openrig::dsp
