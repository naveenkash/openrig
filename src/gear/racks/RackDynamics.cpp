#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using engine::toggle;

namespace {

// Gain reduction in dB for a level over a threshold, with a soft knee.
float reductionDb(float levelDb, float thresholdDb, float ratio, float kneeDb) noexcept
{
    const float x = levelDb - thresholdDb;
    const float slope = 1.0f - 1.0f / ratio;
    if (2.0f * x < -kneeDb)
        return 0.0f;
    if (2.0f * std::abs(x) <= kneeDb)
        return slope * (x + kneeDb * 0.5f) * (x + kneeDb * 0.5f) / (2.0f * kneeDb);
    return slope * x;
}

float levelOf(float l, float r) noexcept { return dsp::gainToDb(std::max(std::abs(l), std::abs(r)), -120.0f); }

} // namespace

// ------------------------------------------------------------------ FET

FetCompressor::FetCompressor()
    : Block(typeName, {continuous("input", "Input", -12.0f, 30.0f, 0.0f, "dB"),
                       continuous("output", "Output", -24.0f, 24.0f, 0.0f, "dB"),
                       continuous("attack", "Attack", 0.02f, 0.8f, 0.2f, "ms"),
                       continuous("release", "Release", 50.0f, 1100.0f, 250.0f, "ms", 300.0f),
                       choice("ratio", "Ratio", {"4:1", "8:1", "12:1", "20:1", "All"}, 0),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void FetCompressor::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto* r : {&input, &output, &mix})
        r->prepare(sampleRate, 0.02);
    reset();
}

void FetCompressor::reset() noexcept
{
    reduction = 0.0f;
    input.reset(dsp::dbToGain(params().get(Input)));
    output.reset(dsp::dbToGain(params().get(Output)));
    mix.reset(params().get(Mix) * 0.01f);
}

void FetCompressor::process(float* const* io, int numChannels, int numSamples) noexcept
{
    constexpr float threshold = -18.0f;
    static constexpr std::array<float, 5> ratios{4.0f, 8.0f, 12.0f, 20.0f, 16.0f};
    const int r = params().getInt(Ratio);
    const bool all = r == 4;
    const float ratio = ratios[static_cast<std::size_t>(std::clamp(r, 0, 4))];
    const float knee = all ? 12.0f : 3.0f;
    const float attack = dsp::onePoleCoefficient(sampleRate, params().get(Attack) * 0.001);
    const float release = dsp::onePoleCoefficient(sampleRate, params().get(Release) * 0.001);
    input.setTarget(dsp::dbToGain(params().get(Input)));
    output.setTarget(dsp::dbToGain(params().get(Output)));
    mix.setTarget(params().get(Mix) * 0.01f);
    float* l = io[0];
    float* rr = numChannels > 1 ? io[1] : nullptr;
    for (int i = 0; i < numSamples; ++i)
    {
        const float in = input.next(), out = output.next(), m = mix.next();
        const float dl = l[i], dr = rr != nullptr ? rr[i] : dl;
        const float xl = dl * in, xr = dr * in;
        const float target = reductionDb(levelOf(xl, xr), threshold, ratio, knee);
        reduction += (target > reduction ? attack : release) * (target - reduction);
        const float g = dsp::dbToGain(-reduction) * out;
        float yl = xl * g, yr = xr * g;
        if (all) // every ratio at once: the compressor overloads a little
        {
            yl = std::tanh(1.3f * yl) / 1.3f;
            yr = std::tanh(1.3f * yr) / 1.3f;
        }
        l[i] = dl + m * (yl - dl);
        if (rr != nullptr)
            rr[i] = dr + m * (yr - dr);
    }
}

// ----------------------------------------------------------------- opto

OptoLeveler::OptoLeveler()
    : Block(typeName,
            {continuous("peakReduction", "Peak Reduction", 0.0f, 100.0f, 40.0f),
             continuous("gain", "Gain", -10.0f, 30.0f, 6.0f, "dB"), choice("mode", "Mode", {"Compress", "Limit"}, 0),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void OptoLeveler::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    gain.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void OptoLeveler::reset() noexcept
{
    reduction = envelope = held = deepest = 0.0f;
    gain.reset(dsp::dbToGain(params().get(Gain)));
    mix.reset(params().get(Mix) * 0.01f);
}

void OptoLeveler::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float threshold = -10.0f - 0.4f * params().get(PeakReduction);
    const bool limit = params().getInt(Mode) == 1;
    const float ratio = limit ? 12.0f : 3.0f;
    const float detector = dsp::onePoleCoefficient(sampleRate, 0.01);
    const float attack = dsp::onePoleCoefficient(sampleRate, 0.01);
    // The cell lets go of the first half in 60 ms. The rest takes longer the
    // longer it has been working: half a second to five.
    const float firstHalf = dsp::onePoleCoefficient(sampleRate, 0.087);
    const float rest = dsp::onePoleCoefficient(sampleRate, 0.2 + 0.4 * std::min(held, 4.0f));
    gain.setTarget(dsp::dbToGain(params().get(Gain)));
    mix.setTarget(params().get(Mix) * 0.01f);
    float* l = io[0];
    float* r = numChannels > 1 ? io[1] : nullptr;
    for (int i = 0; i < numSamples; ++i)
    {
        const float dl = l[i], dr = r != nullptr ? r[i] : dl;
        const float power = 0.5f * (dl * dl + dr * dr);
        envelope += detector * (power - envelope);
        const float levelDb = 10.0f * std::log10(std::max(envelope, 1.0e-12f)) + 3.0f; // RMS to about peak
        const float target = reductionDb(levelDb, threshold, ratio, 10.0f);
        if (target > reduction)
            deepest = reduction;
        const float release = reduction > 0.5f * deepest ? firstHalf : rest;
        reduction += (target > reduction ? attack : release) * (target - reduction);
        const float g = dsp::dbToGain(-reduction) * gain.next();
        const float m = mix.next();
        l[i] = dl + m * (dl * g - dl);
        if (r != nullptr)
            r[i] = dr + m * (dr * g - dr);
    }
    const float seconds = static_cast<float>(numSamples / sampleRate);
    held = reduction > 1.0f ? held + seconds : std::max(0.0f, held - 2.0f * seconds);
}

// -------------------------------------------------------------- vari-mu

TubeCompressor::TubeCompressor()
    : Block(typeName,
            {continuous("threshold", "Threshold", -40.0f, 0.0f, -18.0f, "dB"),
             choice("attack", "Attack", {"Fast", "Medium", "Slow"}, 1),
             choice("release", "Release", {"0.3 s", "0.8 s", "2 s", "5 s"}, 1),
             continuous("output", "Output", -12.0f, 24.0f, 3.0f, "dB"), continuous("drive", "Tube", 0.0f, 10.0f, 3.0f),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void TubeCompressor::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto* r : {&output, &mix, &drive})
        r->prepare(sampleRate, 0.02);
    for (auto& f : dcBlock)
        f.setLowPass(sampleRate, 10.0);
    reset();
}

void TubeCompressor::reset() noexcept
{
    reduction = 0.0f;
    for (auto& f : dcBlock)
        f.reset();
    output.reset(dsp::dbToGain(params().get(Output)));
    mix.reset(params().get(Mix) * 0.01f);
    drive.reset(params().get(Drive));
}

void TubeCompressor::process(float* const* io, int numChannels, int numSamples) noexcept
{
    static constexpr std::array<double, 3> attackMs{0.2, 0.4, 0.8};
    static constexpr std::array<double, 4> releaseS{0.3, 0.8, 2.0, 5.0};
    const float threshold = params().get(Threshold);
    const float attack = dsp::onePoleCoefficient(
        sampleRate, attackMs[static_cast<std::size_t>(std::clamp(params().getInt(Attack), 0, 2))] * 0.001);
    const float release = dsp::onePoleCoefficient(
        sampleRate, releaseS[static_cast<std::size_t>(std::clamp(params().getInt(Release), 0, 3))]);
    output.setTarget(dsp::dbToGain(params().get(Output)));
    mix.setTarget(params().get(Mix) * 0.01f);
    drive.setTarget(params().get(Drive));
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        const float dl = io[0][i], dr = chans > 1 ? io[1][i] : dl;
        // Soft over-threshold level (softplus), then a ratio that grows
        // with it: gentle at first, firm when pushed.
        const float x = levelOf(dl, dr) - threshold;
        const float over = 6.0f * std::log1p(std::exp(std::min(x, 60.0f) / 6.0f));
        const float ratio = std::min(10.0f, 1.5f + over / 6.0f);
        const float target = over * (1.0f - 1.0f / ratio);
        reduction += (target > reduction ? attack : release) * (target - reduction);
        const float g = dsp::dbToGain(-reduction);
        const float d = drive.next(), out = output.next(), m = mix.next();
        const float k = 1.0f + 0.25f * d;
        for (int ch = 0; ch < chans; ++ch)
        {
            const float dry = ch == 0 ? dl : dr;
            float y = dry * g;
            if (d > 0.0f) // the tube: soft and a little asymmetric
            {
                y = std::tanh(k * y) / k + 0.04f * d * y * y;
                y = dcBlock[static_cast<std::size_t>(ch)].highPass(y);
            }
            io[ch][i] = dry + m * (y * out - dry);
        }
    }
}

// -------------------------------------------------------------- limiter

BusLimiter::BusLimiter()
    : Block(typeName, {continuous("input", "Input", 0.0f, 24.0f, 0.0f, "dB"),
                       continuous("ceiling", "Ceiling", -12.0f, 0.0f, -0.3f, "dB"),
                       continuous("release", "Release", 10.0f, 1000.0f, 80.0f, "ms", 150.0f)})
{}

void BusLimiter::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    lookahead = std::max(1, static_cast<int>(std::lround(lookaheadMs * 0.001 * sampleRate)));
    for (auto& d : delay)
        d.prepare(lookahead + 4);
    required.assign(static_cast<std::size_t>(lookahead + 1), 1.0f);
    input.prepare(sampleRate, 0.02);
    reset();
}

void BusLimiter::reset() noexcept
{
    for (auto& d : delay)
        d.reset();
    std::fill(required.begin(), required.end(), 1.0f);
    ringPos = 0;
    gain = 1.0f;
    input.reset(dsp::dbToGain(params().get(Input)));
}

void BusLimiter::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float ceiling = dsp::dbToGain(params().get(Ceiling));
    const float release = dsp::onePoleCoefficient(sampleRate, params().get(Release) * 0.001);
    // Fast enough to reach the needed gain within the look-ahead.
    const float attack = dsp::onePoleCoefficient(sampleRate, lookahead / 5.0 / sampleRate);
    input.setTarget(dsp::dbToGain(params().get(Input)));
    const auto ring = required.size();
    for (int i = 0; i < numSamples; ++i)
    {
        const float in = input.next();
        const float l = io[0][i] * in, r = io[1][i] * in;
        delay[0].push(l);
        delay[1].push(r);
        const float peak = std::max(std::abs(l), std::abs(r));
        required[static_cast<std::size_t>(ringPos)] = peak > ceiling ? ceiling / peak : 1.0f;
        ringPos = (ringPos + 1) % static_cast<int>(ring);
        float needed = 1.0f;
        for (float g : required)
            needed = std::min(needed, g);
        gain += (needed < gain ? attack : release) * (needed - gain);
        gain = std::min(gain, 1.0f);
        // The clamp catches the little the smoothed gain can still miss.
        io[0][i] = std::clamp(delay[0].readInteger(lookahead) * gain, -ceiling, ceiling);
        io[1][i] = std::clamp(delay[1].readInteger(lookahead) * gain, -ceiling, ceiling);
    }
}

} // namespace openrig::gear::racks
