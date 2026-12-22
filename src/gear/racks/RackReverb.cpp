#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;

namespace {

constexpr double maxPreDelayMs = 250.0;

// Damping knob (0..10) to the frequency where the highs start dying faster.
double dampingHz(float knob) noexcept { return 16000.0 * std::exp2(-0.55 * knob); }

dsp::FdnDesign plateDesign()
{
    dsp::FdnDesign d;
    // A plate: short, closely spaced lines and heavy diffusion, so the
    // build-up is instant and dense with no distinct echoes.
    d.lineMs = {11.3f, 13.7f, 15.1f, 17.9f, 19.3f, 22.1f, 23.9f, 27.7f};
    d.diffuserMs = {{{1.3f, 2.1f, 3.7f, 5.3f}, {1.5f, 2.4f, 3.9f, 5.9f}}};
    d.diffusion = 0.72f;
    d.modulationMs = 0.25f;
    d.modulationHz = 0.9f;
    d.maxScale = 1.0f;
    return d;
}

dsp::FdnDesign hallDesign()
{
    dsp::FdnDesign d;
    d.lineMs = {43.1f, 51.7f, 59.3f, 67.9f, 73.1f, 83.3f, 91.7f, 101.9f};
    d.diffuserMs = {{{5.3f, 7.7f, 11.3f, 16.9f}, {5.9f, 8.3f, 12.1f, 17.7f}}};
    d.diffusion = 0.62f;
    d.modulationMs = 0.45f;
    d.modulationHz = 0.29f;
    d.maxScale = 1.6f;
    return d;
}

dsp::FdnDesign roomDesign()
{
    dsp::FdnDesign d;
    d.lineMs = {17.3f, 20.9f, 23.3f, 26.1f, 29.9f, 33.7f, 37.1f, 41.3f};
    d.diffuserMs = {{{2.3f, 3.9f, 5.7f, 7.9f}, {2.6f, 4.3f, 6.1f, 8.5f}}};
    d.diffusion = 0.55f;
    d.modulationMs = 0.15f;
    d.modulationHz = 0.5f;
    d.maxScale = 1.6f;
    return d;
}

void mixOut(float* const* io, int i, float wl, float wr, float m) noexcept
{
    float d = 0.0f, w = 0.0f;
    dsp::mixGains(m, d, w);
    io[0][i] = d * io[0][i] + w * wl;
    io[1][i] = d * io[1][i] + w * wr;
}

} // namespace

// ---------------------------------------------------------------- plate

PlateReverb::PlateReverb()
    : Block(typeName, {continuous("decay", "Decay", 0.3f, 8.0f, 2.2f, "s", 2.0f),
                       continuous("preDelay", "Pre-Delay", 0.0f, 250.0f, 15.0f, "ms"),
                       continuous("damping", "Damping", 0.0f, 10.0f, 3.0f),
                       continuous("lowCut", "Low Cut", 20.0f, 600.0f, 150.0f, "Hz", 150.0f),
                       continuous("modulation", "Mod", 0.0f, 100.0f, 40.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 25.0f, "%")})
{}

double PlateReverb::tailSeconds() const noexcept
{
    return 2.0 * params().get(Decay) + params().get(PreDelay) * 0.001 + 0.1;
}

void PlateReverb::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    reverb.prepare(sampleRate, plateDesign(), maxPreDelayMs);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void PlateReverb::reset() noexcept
{
    reverb.reset();
    for (auto& f : lowCut)
        f.reset();
    mix.reset(params().get(Mix) * 0.01f);
}

void PlateReverb::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    for (auto& f : lowCut)
        f.setLowPass(sampleRate, params().get(LowCut));
    // Damped, a plate's lows die a little before its mids; let ring, they
    // last twice as long.
    const double decay = params().get(Decay);
    const double lows = std::clamp(0.9 + (decay - 2.0) * 0.44, 0.9, 2.0);
    reverb.set(1.0f, static_cast<float>(decay), lows, dampingHz(params().get(Damping)), params().get(PreDelay),
               params().get(Modulation) * 0.02f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        float wl = 0.0f, wr = 0.0f;
        reverb.process(lowCut[0].highPass(io[0][i]), lowCut[1].highPass(io[1][i]), wl, wr);
        mixOut(io, i, wl, wr, mix.next());
    }
}

// ----------------------------------------------------------------- hall

HallReverb::HallReverb()
    : Block(typeName,
            {continuous("size", "Size", 0.0f, 10.0f, 6.0f), continuous("decay", "Decay", 0.5f, 15.0f, 3.5f, "s", 3.0f),
             continuous("preDelay", "Pre-Delay", 0.0f, 250.0f, 30.0f, "ms"),
             continuous("bass", "Bass Mult", 0.5f, 2.0f, 1.2f, "x", 1.0f),
             continuous("damping", "Damping", 0.0f, 10.0f, 4.0f),
             continuous("width", "Width", 0.0f, 150.0f, 100.0f, "%"),
             continuous("mix", "Mix", 0.0f, 100.0f, 25.0f, "%")})
{}

double HallReverb::tailSeconds() const noexcept
{
    return params().get(Decay) * std::max(1.0f, params().get(Bass)) + params().get(PreDelay) * 0.001 + 0.1;
}

void HallReverb::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    reverb.prepare(sampleRate, hallDesign(), maxPreDelayMs);
    mix.prepare(sampleRate, 0.02);
    width.prepare(sampleRate, 0.02);
    reset();
}

void HallReverb::reset() noexcept
{
    reverb.reset();
    mix.reset(params().get(Mix) * 0.01f);
    width.reset(params().get(Width) * 0.01f);
}

void HallReverb::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    reverb.set(0.6f + 0.1f * params().get(Size), params().get(Decay), params().get(Bass),
               dampingHz(params().get(Damping)), params().get(PreDelay));
    mix.setTarget(params().get(Mix) * 0.01f);
    width.setTarget(params().get(Width) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        float wl = 0.0f, wr = 0.0f;
        reverb.process(io[0][i], io[1][i], wl, wr);
        // Width on the wet signal, mid/side.
        const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width.next();
        mixOut(io, i, mid + side, mid - side, mix.next());
    }
}

// ----------------------------------------------------------------- room

namespace {
// Early reflections: delays (ms at size 1) and gains, per side.
constexpr std::array<std::array<float, 6>, 2> earlyMs{
    {{4.3f, 7.9f, 11.3f, 15.7f, 19.9f, 26.3f}, {5.1f, 8.7f, 12.9f, 16.3f, 21.7f, 24.1f}}};
constexpr std::array<float, 6> earlyGain{0.55f, -0.45f, 0.38f, 0.32f, -0.26f, 0.2f};
} // namespace

RoomReverb::RoomReverb()
    : Block(typeName,
            {continuous("size", "Size", 0.0f, 10.0f, 4.0f), continuous("decay", "Decay", 0.1f, 3.0f, 0.7f, "s", 0.8f),
             continuous("preDelay", "Pre-Delay", 0.0f, 100.0f, 2.0f, "ms"),
             continuous("early", "Early", 0.0f, 100.0f, 60.0f, "%"),
             continuous("damping", "Damping", 0.0f, 10.0f, 5.0f), continuous("mix", "Mix", 0.0f, 100.0f, 25.0f, "%")})
{}

double RoomReverb::tailSeconds() const noexcept { return params().get(Decay) + params().get(PreDelay) * 0.001 + 0.1; }

void RoomReverb::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    reverb.prepare(sampleRate, roomDesign(), maxPreDelayMs);
    mix.prepare(sampleRate, 0.02);
    early.prepare(sampleRate, 0.02);
    reset();
}

void RoomReverb::reset() noexcept
{
    reverb.reset();
    mix.reset(params().get(Mix) * 0.01f);
    early.reset(params().get(Early) * 0.01f);
}

void RoomReverb::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float scale = 0.5f + 0.1f * params().get(Size);
    reverb.set(scale, params().get(Decay), 1.0, dampingHz(params().get(Damping)), params().get(PreDelay));
    mix.setTarget(params().get(Mix) * 0.01f);
    early.setTarget(params().get(Early) * 0.01f);
    const float ms = static_cast<float>(sampleRate * 0.001) * scale;
    for (int i = 0; i < numSamples; ++i)
    {
        float wl = 0.0f, wr = 0.0f;
        reverb.process(io[0][i], io[1][i], wl, wr);
        // Discrete early reflections, tapped off the pre-delay line.
        const float e = early.next();
        float el = 0.0f, er = 0.0f;
        for (std::size_t k = 0; k < earlyGain.size(); ++k)
        {
            el += earlyGain[k] * reverb.tap(0, earlyMs[0][k] * ms);
            er += earlyGain[k] * reverb.tap(1, earlyMs[1][k] * ms);
        }
        mixOut(io, i, wl + e * el, wr + e * er, mix.next());
    }
}

// -------------------------------------------------------------- shimmer

ShimmerReverb::ShimmerReverb()
    : Block(typeName, {continuous("decay", "Decay", 1.0f, 20.0f, 6.0f, "s", 5.0f),
                       continuous("shimmer", "Shimmer", 0.0f, 100.0f, 50.0f, "%"),
                       choice("interval", "Interval", {"+12", "+7", "+5", "-12", "+19"}, 0),
                       continuous("tone", "Tone", 0.0f, 10.0f, 6.0f),
                       continuous("preDelay", "Pre-Delay", 0.0f, 250.0f, 40.0f, "ms"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 35.0f, "%")})
{}

double ShimmerReverb::tailSeconds() const noexcept
{
    return params().get(Decay) * 1.5 + params().get(PreDelay) * 0.001 + 0.2;
}

void ShimmerReverb::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    reverb.prepare(sampleRate, hallDesign(), maxPreDelayMs);
    shifter.prepare(sampleRate, 60.0);
    shimmerLowCut.setLowPass(sampleRate, 300.0);
    mix.prepare(sampleRate, 0.02);
    amount.prepare(sampleRate, 0.05);
    reset();
}

void ShimmerReverb::reset() noexcept
{
    reverb.reset();
    shifter.reset();
    shimmerLowCut.reset();
    lastWet = 0.0f;
    mix.reset(params().get(Mix) * 0.01f);
    amount.reset(params().get(Shimmer) * 0.01f);
}

void ShimmerReverb::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    static constexpr std::array<float, 5> semitones{12.0f, 7.0f, 5.0f, -12.0f, 19.0f};
    shifter.setRatio(
        dsp::PitchShifter::ratioFor(semitones[static_cast<std::size_t>(std::clamp(params().getInt(Interval), 0, 4))]));
    reverb.set(1.4f, params().get(Decay), 0.7, 2500.0 * std::exp2(params().get(Tone) * 0.3), params().get(PreDelay),
               1.5f);
    mix.setTarget(params().get(Mix) * 0.01f);
    amount.setTarget(params().get(Shimmer) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        // The tail, shifted and fed back in: each pass climbs another
        // interval. The soft clip keeps the loop bounded at any setting.
        const float shifted = shimmerLowCut.highPass(shifter.process(lastWet));
        const float inject = dsp::softClip(0.55f * amount.next() * shifted);
        float wl = 0.0f, wr = 0.0f;
        reverb.process(io[0][i], io[1][i], wl, wr, inject);
        lastWet = 0.5f * (wl + wr);
        mixOut(io, i, wl, wr, mix.next());
    }
}

// -------------------------------------------------------------- reverse

ReverseReverb::ReverseReverb()
    : Block(typeName,
            {continuous("length", "Length", 100.0f, 1500.0f, 500.0f, "ms", 500.0f),
             continuous("preDelay", "Pre-Delay", 0.0f, 250.0f, 0.0f, "ms"),
             continuous("tone", "Tone", 0.0f, 10.0f, 6.0f), continuous("mix", "Mix", 0.0f, 100.0f, 40.0f, "%")})
{}

double ReverseReverb::tailSeconds() const noexcept
{
    return (params().get(Length) + params().get(PreDelay)) * 0.001 + 0.05;
}

void ReverseReverb::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    line.prepare(static_cast<int>((1500.0 + maxPreDelayMs + 10.0) * 0.001 * sampleRate) + 8);
    static constexpr std::array<std::array<float, 3>, 2> apMs{{{3.1f, 4.7f, 7.3f}, {3.4f, 5.3f, 7.9f}}};
    for (std::size_t ch = 0; ch < 2; ++ch)
        for (std::size_t s = 0; s < 3; ++s)
        {
            auto& ap = diffusers[ch][s];
            ap.length = std::max(1, static_cast<int>(apMs[ch][s] * 0.001 * sampleRate));
            ap.line.prepare(ap.length + 4);
        }
    mix.prepare(sampleRate, 0.02);
    lastLength = -1.0f;
    reset();
}

void ReverseReverb::reset() noexcept
{
    line.reset();
    for (auto& side : diffusers)
        for (auto& ap : side)
            ap.line.reset();
    for (auto& t : tone)
        t.reset();
    mix.reset(params().get(Mix) * 0.01f);
}

void ReverseReverb::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float length = params().get(Length);
    if (length != lastLength)
    {
        lastLength = length;
        // Taps spread over the length with a little jitter (fixed, so the
        // sound is repeatable), louder the later they are: the swell. Each
        // side gets its own jitter for width.
        float sum = 0.0f;
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (std::size_t k = 0; k < taps; ++k)
            {
                const float t =
                    (static_cast<float>(k) + 0.5f + 0.35f * std::sin(static_cast<float>(k * 7 + ch * 13))) / taps;
                tapPos[ch][k] = std::clamp(t, 0.0f, 1.0f) * length * 0.001f * static_cast<float>(sampleRate);
                tapGain[ch][k] = (k % 2 == 0 ? 1.0f : -1.0f) * std::pow(t, 1.6f);
                if (ch == 0)
                    sum += tapGain[ch][k] * tapGain[ch][k];
            }
        const float norm = 1.0f / std::sqrt(std::max(sum, 1.0e-6f));
        for (auto& side : tapGain)
            for (auto& g : side)
                g *= norm;
    }
    for (auto& t : tone)
        t.setLowPass(sampleRate, 2000.0 * std::exp2(params().get(Tone) * 0.35));
    const float pre = static_cast<float>(params().get(PreDelay) * 0.001 * sampleRate);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        line.push(0.5f * (io[0][i] + io[1][i]));
        std::array<float, 2> wet{};
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            float w = 0.0f;
            // The longer a tap's delay, the louder it is: the sound swells
            // and stops dead at the full length.
            for (std::size_t k = 0; k < taps; ++k)
                w += tapGain[ch][k] * line.read(pre + tapPos[ch][k]);
            for (auto& ap : diffusers[ch])
                w = ap.process(w);
            wet[ch] = tone[ch].lowPass(w);
        }
        mixOut(io, i, wet[0], wet[1], mix.next());
    }
}

} // namespace openrig::gear::racks
