#pragma once

#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"

#include <array>
#include <cmath>
#include <numbers>

namespace openrig::dsp {

// The shape of a feedback-delay-network reverb: its delay lengths and
// diffusers. Plates use short, dense lines; halls long ones.
struct FdnDesign
{
    std::array<float, 8> lineMs{31.7f, 37.3f, 41.9f, 45.1f, 53.3f, 58.9f, 65.2f, 71.6f};
    std::array<std::array<float, 4>, 2> diffuserMs{{{4.1f, 5.9f, 8.3f, 11.7f}, {4.4f, 6.3f, 8.9f, 12.3f}}};
    float diffusion = 0.6f; // allpass gain of the input diffusers
    float modulationMs = 0.3f;
    float modulationHz = 0.37f;
    float maxScale = 1.5f; // the largest size the lines are allocated for
};

// Stereo FDN reverb core, wet only: pre-delay, input diffusion, 8 lines
// with a Householder matrix, per-line damping and a separate decay for the
// lows, and slow modulation. prepare() allocates; the rest doesn't.
class FdnReverb
{
public:
    static constexpr int lines = 8;

    void prepare(double rate, const FdnDesign& d, double maxPreDelayMs)
    {
        sampleRate = rate;
        design = d;
        const double ms = rate * 0.001;
        for (std::size_t k = 0; k < fdn.size(); ++k)
            fdn[k].prepare(static_cast<int>((d.lineMs[k] * d.maxScale + d.modulationMs * 2.0f) * ms) + 8);
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            for (std::size_t s = 0; s < 4; ++s)
            {
                auto& ap = diffusers[ch][s];
                ap.length = std::max(1, static_cast<int>(d.diffuserMs[ch][s] * ms));
                ap.line.prepare(ap.length + 4);
            }
            preDelay[ch].prepare(static_cast<int>(maxPreDelayMs * ms) + 8);
        }
        scale.prepare(rate, 0.3);
        preDelaySamples.prepare(rate, 0.1);
        for (auto& f : bass)
            f.setLowPass(rate, 250.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : fdn)
            l.reset();
        for (auto& f : damping)
            f.reset();
        for (auto& f : bass)
            f.reset();
        for (auto& channel : diffusers)
            for (auto& ap : channel)
                ap.line.reset();
        for (auto& l : preDelay)
            l.reset();
        lfoPhase = 0.0;
        scale.reset(targetScale);
        preDelaySamples.reset(targetPreDelay);
    }

    // Once per block. sizeScale multiplies the line lengths; rt60 is the
    // mid-band decay; bassRatio multiplies it below 250 Hz; dampingHz sets
    // where the highs start decaying faster; modulation scales the design's.
    void set(float sizeScale, double rt60, double bassRatio, double dampingHz, float preDelayMs,
             float modulation = 1.0f) noexcept
    {
        targetScale = std::clamp(sizeScale, 0.2f, design.maxScale);
        targetPreDelay = static_cast<float>(preDelayMs * 0.001 * sampleRate);
        scale.setTarget(targetScale);
        preDelaySamples.setTarget(targetPreDelay);
        if (dampingHz != lastDamping)
        {
            lastDamping = dampingHz;
            for (auto& f : damping)
                f.setLowPass(sampleRate, dampingHz);
        }
        rt60 = std::max(0.05, rt60);
        const double rtLow = std::max(0.05, rt60 * bassRatio);
        const float ms = static_cast<float>(sampleRate * 0.001);
        for (std::size_t k = 0; k < fdn.size(); ++k)
        {
            const double length = design.lineMs[k] * scale.value() * ms;
            gainMid[k] = static_cast<float>(std::pow(10.0, -3.0 * length / (rt60 * sampleRate)));
            gainLow[k] = static_cast<float>(std::pow(10.0, -3.0 * length / (rtLow * sampleRate)));
        }
        modSamples = design.modulationMs * modulation * ms;
        lfoIncrement = 2.0 * std::numbers::pi * design.modulationHz / sampleRate;
    }

    // One stereo sample in, the wet signal out. `inject` is added to the
    // network after the diffusers (a shimmer's pitch-shifted feedback).
    void process(float inL, float inR, float& outL, float& outR, float inject = 0.0f) noexcept
    {
        const float pre = preDelaySamples.next();
        preDelay[0].push(inL);
        preDelay[1].push(inR);
        float dl = preDelay[0].read(pre);
        float dr = preDelay[1].read(pre);
        for (auto& ap : diffusers[0])
            dl = ap.process(dl, design.diffusion);
        for (auto& ap : diffusers[1])
            dr = ap.process(dr, design.diffusion);
        dl += inject;
        dr += inject;

        const float sc = scale.next();
        const float s = static_cast<float>(std::sin(lfoPhase)) * modSamples;
        const float c = static_cast<float>(std::cos(lfoPhase)) * modSamples;
        lfoPhase += lfoIncrement;
        if (lfoPhase >= 2.0 * std::numbers::pi)
            lfoPhase -= 2.0 * std::numbers::pi;

        const float ms = static_cast<float>(sampleRate * 0.001);
        std::array<float, lines> y{};
        float sum = 0.0f;
        for (std::size_t k = 0; k < fdn.size(); ++k)
        {
            const float mod = (k & 1) != 0 ? ((k & 2) != 0 ? s : -s) : ((k & 2) != 0 ? c : -c);
            const float length = design.lineMs[k] * sc * ms + modSamples + mod;
            const float v = damping[k].lowPass(fdn[k].read(length - 1.0f));
            const float low = bass[k].lowPass(v);
            y[k] = gainMid[k] * (v - low) + gainLow[k] * low;
            sum += y[k];
        }
        sum *= 2.0f / static_cast<float>(lines);
        float wl = 0.0f, wr = 0.0f;
        for (std::size_t k = 0; k < fdn.size(); ++k)
        {
            fdn[k].push(y[k] - sum + (k < lines / 2 ? dl : dr) * 0.5f);
            wl += ((k & 1) != 0 ? -y[k] : y[k]);
            wr += ((k & 2) != 0 ? -y[k] : y[k]);
        }
        outL = 0.35f * wl;
        outR = 0.35f * wr;
    }

    // The pre-delayed, undiffused input, for early-reflection taps.
    float tap(int channel, float delaySamples) const noexcept
    {
        return preDelay[static_cast<std::size_t>(channel)].read(delaySamples);
    }

private:
    struct Allpass
    {
        DelayLine line;
        int length = 1;
        float process(float x, float g) noexcept
        {
            const float delayed = line.readInteger(length - 1);
            const float w = x + g * delayed;
            line.push(w);
            return delayed - g * w;
        }
    };

    FdnDesign design;
    double sampleRate = 48000.0;
    std::array<DelayLine, lines> fdn;
    std::array<OnePole, lines> damping, bass;
    std::array<float, lines> gainMid{}, gainLow{};
    std::array<std::array<Allpass, 4>, 2> diffusers;
    std::array<DelayLine, 2> preDelay;
    Ramp scale, preDelaySamples;
    float targetScale = 1.0f, targetPreDelay = 0.0f, modSamples = 0.0f;
    double lfoPhase = 0.0, lfoIncrement = 0.0, lastDamping = -1.0;
};

} // namespace openrig::dsp
