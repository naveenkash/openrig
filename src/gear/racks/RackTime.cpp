#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;
}

// --------------------------------------------------------- stereo delay

StereoDelay::StereoDelay()
    : Block(typeName, {continuous("timeL", "Time L", 1.0f, 2000.0f, 375.0f, "ms", 400.0f),
                       continuous("timeR", "Time R", 1.0f, 2000.0f, 500.0f, "ms", 400.0f),
                       continuous("feedback", "Feedback", 0.0f, 95.0f, 35.0f, "%"),
                       continuous("cross", "Cross", 0.0f, 100.0f, 0.0f, "%"),
                       continuous("lowCut", "Low Cut", 20.0f, 1000.0f, 120.0f, "Hz", 150.0f),
                       continuous("highCut", "High Cut", 1000.0f, 20000.0f, 6000.0f, "Hz", 5000.0f),
                       continuous("modulation", "Mod", 0.0f, 100.0f, 10.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 30.0f, "%")})
{
}

double StereoDelay::tailSeconds() const noexcept
{
    // Time for the repeats to fall 60 dB, from the longer side.
    const double fb = std::max(0.01, params().get(Feedback) * 0.01);
    const double longest = std::max(params().get(TimeL), params().get(TimeR)) * 0.001;
    return std::min(30.0, longest * (1.0 + 3.0 / -std::log10(fb)));
}

void StereoDelay::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>((maxMs + 10.0) * 0.001 * sampleRate) + 8);
    for (auto* r : {&feedback, &cross, &mix})
        r->prepare(sampleRate, 0.02);
    reset();
}

void StereoDelay::reset() noexcept
{
    for (auto& l : lines)
        l.reset();
    for (auto& f : lowCut)
        f.reset();
    for (auto& f : highCut)
        f.reset();
    time[0] = static_cast<float>(params().get(TimeL) * 0.001 * sampleRate);
    time[1] = static_cast<float>(params().get(TimeR) * 0.001 * sampleRate);
    phase = 0.0;
    feedback.reset(params().get(Feedback) * 0.01f);
    cross.reset(params().get(Cross) * 0.01f);
    mix.reset(params().get(Mix) * 0.01f);
}

void StereoDelay::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const std::array<float, 2> target{static_cast<float>(params().get(TimeL) * 0.001 * sampleRate),
                                      static_cast<float>(params().get(TimeR) * 0.001 * sampleRate)};
    for (auto& f : lowCut)
        f.setLowPass(sampleRate, params().get(LowCut));
    for (auto& f : highCut)
        f.setLowPass(sampleRate, params().get(HighCut));
    // Time changes glide (about 60 ms), like a delay with a tape-style knob.
    const float glide = dsp::onePoleCoefficient(sampleRate, 0.06);
    const float modSamples = static_cast<float>(params().get(Modulation) * 0.01 * 0.002 * sampleRate);
    const double increment = twoPi * 0.6 / sampleRate;
    feedback.setTarget(params().get(Feedback) * 0.01f);
    cross.setTarget(params().get(Cross) * 0.01f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float fb = feedback.next(), x = cross.next(), m = mix.next();
        const float mod = modSamples * static_cast<float>(std::sin(phase));
        phase += increment;
        if (phase >= twoPi)
            phase -= twoPi;
        std::array<float, 2> wet{};
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            time[ch] += glide * (target[ch] - time[ch]);
            wet[ch] = lines[ch].read(std::max(1.0f, time[ch] + (ch == 0 ? mod : -mod) + modSamples) - 1.0f);
        }
        const float inL = io[0][i], inR = io[1][i];
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            // Each side feeds back into itself and, with Cross, into the other.
            const float back = (1.0f - x) * wet[ch] + x * wet[1 - ch];
            float f = highCut[ch].lowPass(back);
            f = lowCut[ch].highPass(f);
            lines[ch].push((ch == 0 ? inL : inR) + fb * dsp::softClip(f));
        }
        float d = 0.0f, w = 0.0f;
        dsp::mixGains(m, d, w);
        io[0][i] = d * inL + w * wet[0];
        io[1][i] = d * inR + w * wet[1];
    }
}

// ------------------------------------------------------------ tape echo

TapeEcho::TapeEcho()
    : Block(typeName, {choice("heads", "Heads", {"1", "2", "3", "1+2", "2+3", "1+3", "1+2+3"}, 3),
                       continuous("time", "Repeat Rate", 60.0f, 700.0f, 330.0f, "ms", 300.0f),
                       continuous("feedback", "Intensity", 0.0f, 110.0f, 45.0f, "%"),
                       continuous("wow", "Wow/Flutter", 0.0f, 100.0f, 25.0f, "%"),
                       continuous("tone", "Tone", 0.0f, 10.0f, 5.0f),
                       continuous("drive", "Record Level", 0.0f, 10.0f, 4.0f),
                       continuous("mix", "Mix", 0.0f, 100.0f, 35.0f, "%")})
{
}

void TapeEcho::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    tape.prepare(static_cast<int>((maxRepeatMs + 20.0) * 0.001 * sampleRate) + 8);
    lowCut.setLowPass(sampleRate, 90.0);
    feedback.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void TapeEcho::reset() noexcept
{
    tape.reset();
    toneFilter.reset();
    lowCut.reset();
    wowPhase = flutterPhase = 0.0;
    // `spacing` is the third head's delay in samples; heads 1 and 2 sit at
    // one and two thirds of it.
    spacing = static_cast<float>(params().get(Time) * 0.001 * sampleRate);
    feedback.reset(params().get(Feedback) * 0.01f);
    mix.reset(params().get(Mix) * 0.01f);
}

void TapeEcho::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    // Which heads play, for each Heads choice.
    static constexpr std::array<std::array<bool, 3>, 7> heads{{{true, false, false},
                                                                {false, true, false},
                                                                {false, false, true},
                                                                {true, true, false},
                                                                {false, true, true},
                                                                {true, false, true},
                                                                {true, true, true}}};
    const auto& on = heads[static_cast<std::size_t>(std::clamp(params().getInt(Heads), 0, 6))];
    int count = 0;
    for (bool b : on)
        count += b ? 1 : 0;
    const float headGain = 1.0f / std::sqrt(static_cast<float>(count));
    const float target = static_cast<float>(params().get(Time) * 0.001 * sampleRate);
    // The motor changes speed slowly: the repeats pitch-glide to the new time.
    const float glide = dsp::onePoleCoefficient(sampleRate, 0.25);
    toneFilter.setLowPass(sampleRate, 1500.0 * std::exp2(params().get(Tone) * 0.35));
    const float wow = params().get(Wow) * 0.01f;
    const float wowDepth = wow * static_cast<float>(0.0025 * sampleRate);
    const float flutterDepth = wow * static_cast<float>(0.00025 * sampleRate);
    const double wowInc = twoPi * 0.7 / sampleRate, flutterInc = twoPi * 9.3 / sampleRate;
    const float drive = 1.0f + 0.25f * params().get(Drive);
    feedback.setTarget(params().get(Feedback) * 0.01f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        spacing += glide * (target - spacing);
        const float wobble = wowDepth * static_cast<float>(std::sin(wowPhase)) +
                             flutterDepth * static_cast<float>(std::sin(flutterPhase));
        wowPhase += wowInc;
        flutterPhase += flutterInc;
        if (wowPhase >= twoPi)
            wowPhase -= twoPi;
        if (flutterPhase >= twoPi)
            flutterPhase -= twoPi;
        float wet = 0.0f;
        for (std::size_t h = 0; h < 3; ++h)
            if (on[h])
                wet += tape.read(spacing * static_cast<float>(h + 1) / 3.0f + wowDepth + wobble);
        wet = toneFilter.lowPass(wet * headGain);
        wet = lowCut.highPass(wet);
        const float inL = io[0][i], inR = io[1][i];
        const float in = 0.5f * (inL + inR);
        // The record head saturates; past 100% the loop builds up into
        // self-oscillation but the tape's limit keeps it bounded.
        const float fb = feedback.next();
        tape.push(std::tanh(drive * (in + fb * wet)) / drive);
        const float m = mix.next();
        float d = 0.0f, w = 0.0f;
        dsp::mixGains(m, d, w);
        io[0][i] = d * inL + w * wet;
        io[1][i] = d * inR + w * wet;
    }
}

} // namespace openrig::gear::racks
