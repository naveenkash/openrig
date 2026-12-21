#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::dsp {

// Linear ramp toward a target over a fixed time. Reaches the target exactly,
// so a control that settles at unity is bit-transparent afterwards.
class Ramp
{
public:
    void prepare(double sampleRate, double seconds) noexcept
    {
        steps = std::max(1, static_cast<int>(sampleRate * seconds));
    }

    void reset(float v) noexcept
    {
        current = target = v;
        remaining = 0;
    }

    void setTarget(float t) noexcept
    {
        if (t == target)
            return;
        target = t;
        remaining = steps;
        step = (target - current) / static_cast<float>(steps);
    }

    float next() noexcept
    {
        if (remaining > 0)
        {
            current += step;
            if (--remaining == 0)
                current = target;
        }
        return current;
    }

    // Advances n samples at once (for controls only needed per block).
    float skip(int n) noexcept
    {
        if (remaining <= 0)
            return current;
        if (n >= remaining)
        {
            remaining = 0;
            current = target;
        }
        else
        {
            remaining -= n;
            current += step * static_cast<float>(n);
        }
        return current;
    }

    bool isSmoothing() const noexcept { return remaining > 0; }
    float value() const noexcept { return current; }
    float targetValue() const noexcept { return target; }

private:
    float current = 0.0f, target = 0.0f, step = 0.0f;
    int remaining = 0, steps = 1;
};

// Coefficient for a one-pole smoother reaching ~63% in `seconds`.
inline float onePoleCoefficient(double sampleRate, double seconds) noexcept
{
    if (seconds <= 0.0)
        return 1.0f;
    return static_cast<float>(1.0 - std::exp(-1.0 / (seconds * sampleRate)));
}

// One-pole low-pass, for tone controls and damping. Allocation-free.
class OnePole
{
public:
    void setLowPass(double sampleRate, double freq) noexcept
    {
        freq = std::clamp(freq, 1.0, sampleRate * 0.49);
        a = static_cast<float>(1.0 - std::exp(-2.0 * std::numbers::pi * freq / sampleRate));
    }
    void reset(float v = 0.0f) noexcept { z = v; }
    float lowPass(float x) noexcept { return z += a * (x - z); }
    float highPass(float x) noexcept { return x - lowPass(x); }

private:
    float a = 1.0f, z = 0.0f;
};

// Peak envelope follower with separate attack and release times.
class EnvelopeFollower
{
public:
    void prepare(double sampleRate, double attackSeconds, double releaseSeconds) noexcept
    {
        attack = onePoleCoefficient(sampleRate, attackSeconds);
        release = onePoleCoefficient(sampleRate, releaseSeconds);
    }
    void setRelease(double sampleRate, double releaseSeconds) noexcept
    {
        release = onePoleCoefficient(sampleRate, releaseSeconds);
    }
    void reset() noexcept { env = 0.0f; }
    float process(float x) noexcept
    {
        const float a = std::abs(x);
        env += (a > env ? attack : release) * (a - env);
        return env;
    }
    float value() const noexcept { return env; }

private:
    float attack = 1.0f, release = 1.0f, env = 0.0f;
};

// Topology-preserving state-variable filter (zero-delay feedback). Stable
// under fast modulation, which wahs and envelope filters need.
class Svf
{
public:
    struct Out
    {
        float low, band, high;
    };

    void set(double sampleRate, double freq, double q) noexcept
    {
        freq = std::clamp(freq, 10.0, sampleRate * 0.45);
        g = static_cast<float>(std::tan(std::numbers::pi * freq / sampleRate));
        k = static_cast<float>(1.0 / std::max(q, 0.05));
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    Out process(float v0) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return {v2, v1, v0 - k * v1 - v2};
    }

private:
    float g = 0.0f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float ic1 = 0.0f, ic2 = 0.0f;
};

// Dry/wet law shared by the time-based effects: up to 50% the dry signal
// stays at full level while the effect fades in; beyond 50% the dry fades
// out. 50% is dry and effect both at full level, like a pedal's level knob.
inline void mixGains(float mix, float& dry, float& wet) noexcept
{
    mix = std::clamp(mix, 0.0f, 1.0f);
    dry = std::min(1.0f, 2.0f * (1.0f - mix));
    wet = std::min(1.0f, 2.0f * mix);
}

} // namespace openrig::dsp
