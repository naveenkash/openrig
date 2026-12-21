#pragma once

#include "dsp/DelayLine.h"

#include <cmath>
#include <numbers>

namespace openrig::dsp {

// Granular pitch shifter: two taps sweep through a short delay line at the
// pitch ratio, half a window apart, each faded in and out by a Hann window
// (the two windows sum to one), so each tap's jump back is silent.
// prepare() allocates; process() doesn't.
class PitchShifter
{
public:
    void prepare(double sampleRate, double windowMs = 50.0)
    {
        window = std::max(64.0f, static_cast<float>(windowMs * 0.001 * sampleRate));
        line.prepare(static_cast<int>(window) * 2 + 8);
        reset();
    }

    void reset() noexcept
    {
        line.reset();
        phase = 0.0f;
    }

    // Frequency ratio: 2 is an octave up, 0.5 an octave down.
    void setRatio(float r) noexcept { ratio = std::clamp(r, 0.25f, 4.0f); }
    static float ratioFor(float semitones) noexcept { return std::exp2(semitones / 12.0f); }

    float process(float x) noexcept
    {
        line.push(x);
        // The delay changes by (1 - ratio) samples per sample; phase is that
        // delay as a fraction of the window.
        phase += (1.0f - ratio) / window;
        phase -= std::floor(phase);
        float other = phase + 0.5f;
        other -= std::floor(other);
        const float a = std::sin(std::numbers::pi_v<float> * phase);
        const float b = std::sin(std::numbers::pi_v<float> * other);
        return a * a * line.read(phase * window) + b * b * line.read(other * window);
    }

    // Latency of the shifted signal: half a window on average.
    float averageDelay() const noexcept { return window * 0.5f; }

private:
    DelayLine line;
    float window = 2400.0f, phase = 0.0f, ratio = 1.0f;
};

} // namespace openrig::dsp
