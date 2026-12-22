#include "gear/stomps/ModPedals.h"

#include "dsp/Util.h"

#include <numbers>

namespace openrig::gear {

using namespace engine;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;

void advance(double& phase, double increment) noexcept
{
    phase += increment;
    if (phase >= 1.0)
        phase -= std::floor(phase);
}
} // namespace

// ---------------------------------------------------------------- tremolo

TremoloPedal::TremoloPedal()
    : Block(typeName,
            {continuous("rate", "Rate", 0.5f, 14.0f, 4.5f, "Hz", 4.0f), continuous("depth", "Depth", 0.0f, 10.0f, 6.0f),
             choice("shape", "Shape", {"Smooth", "Bias", "Chop"}, 0),
             choice("sync", "Sync", {"Free", "1/2", "1/4", "1/8", "1/8T", "1/16"}, 0),
             continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB")})
{}

void TremoloPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    level.prepare(sampleRate, 0.02);
    reset();
}

void TremoloPedal::reset() noexcept
{
    phase = 0.0;
    gain = 1.0f;
    level.reset(dsp::dbToGain(params().get(Level)));
}

void TremoloPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    static constexpr std::array<double, 6> beats{0.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25};
    const auto sync = static_cast<std::size_t>(std::clamp(params().getInt(Sync), 0, 5));
    const double hz = sync == 0 ? params().get(Rate) : std::max(1.0, bpm) / 60.0 / beats[sync];
    const float depth = params().get(Depth) * 0.1f;
    const int shape = params().getInt(Shape);
    const float coef = dsp::onePoleCoefficient(sampleRate, 0.0015); // rounds the chop's corners
    level.setTarget(dsp::dbToGain(params().get(Level)));
    for (int i = 0; i < numSamples; ++i)
    {
        const float wave = 0.5f + 0.5f * static_cast<float>(std::cos(twoPi * phase)); // 1 = loudest
        advance(phase, hz / sampleRate);
        // Bias tremolo falls quickly and lingers in the quiet part.
        const float open = shape == 0 ? wave : shape == 1 ? wave * wave * wave : (wave >= 0.5f ? 1.0f : 0.0f);
        gain += coef * (1.0f - depth * (1.0f - open) - gain);
        const float g = gain * level.next();
        for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
            io[ch][i] *= g;
    }
}

// ---------------------------------------------------------------- phasers

const std::vector<PhaserModel>& phaserModels()
{
    static const std::vector<PhaserModel> models{
        {"phaser",
         "Phaser",
         "Four-stage phaser: a warm, chewy swirl.",
         4,
         {1.0f, 1.0f, 1.0f, 1.0f},
         180.0f,
         2600.0f,
         1.0f,
         0.75f},
        {"vibe",
         "Orbit Vibe",
         "A lopsided, throbbing swirl from four uneven stages.",
         4,
         {0.35f, 2.6f, 0.9f, 6.0f},
         120.0f,
         900.0f,
         2.2f,
         0.3f},
        {"phaser.two",
         "Two-Stage Phaser",
         "One gentle notch: a slow, subtle shimmer that leaves your tone alone.",
         2,
         {1.0f, 1.0f},
         200.0f,
         2200.0f,
         1.0f,
         0.55f},
        {"phaser.pebble",
         "Pebble Phaser",
         "Liquid and vocal: a deep sweep that turns sharp and wet with Colour.",
         4,
         {0.8f, 0.8f, 1.25f, 1.25f},
         90.0f,
         3600.0f,
         1.5f,
         0.92f},
        {"phaser.ten",
         "Ten-Stage Phaser",
         "Five notches at once: a thick, complex swirl for slow chords.",
         10,
         {0.4f, 0.4f, 0.7f, 0.7f, 1.0f, 1.0f, 1.5f, 1.5f, 2.4f, 2.4f},
         160.0f,
         1900.0f,
         1.2f,
         0.6f}};
    return models;
}

PhaserPedal::PhaserPedal(const PhaserModel& model)
    : Block(model.type,
            {continuous("speed", "Speed", 0.05f, 10.0f, 0.8f, "Hz", 1.2f),
             continuous("depth", "Depth", 0.0f, 10.0f, 7.0f), continuous("feedback", "Colour", 0.0f, 10.0f, 2.5f),
             choice("mode", "Mode", {"Phase", "Vibrato"}, 0)}),
      pedal(model)
{}

void PhaserPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    dry.prepare(sampleRate, 0.02);
    reset();
}

void PhaserPedal::reset() noexcept
{
    for (auto& s : state)
        s.fill(0.0f);
    fed.fill(0.0f);
    phase = 0.0;
    dry.reset(params().getInt(Mode) == 0 ? 1.0f : 0.0f);
}

void PhaserPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const double depth = params().get(Depth) * 0.1;
    const float feedback = pedal.feedback * params().get(Feedback) * 0.1f;
    const double middle = std::sqrt(static_cast<double>(pedal.lowHz) * pedal.highHz);
    const double octaves = 0.5 * std::log2(static_cast<double>(pedal.highHz) / pedal.lowHz);
    dry.setTarget(params().getInt(Mode) == 0 ? 1.0f : 0.0f);
    constexpr int chunk = 8; // the notches move every eight samples
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min(chunk, numSamples - start);
        const double rise = std::pow(0.5 - 0.5 * std::cos(twoPi * phase), static_cast<double>(pedal.lean));
        advance(phase, params().get(Speed) * n / sampleRate);
        const double hz = middle * std::exp2(octaves * depth * (2.0 * rise - 1.0));
        std::array<float, maxPhaserStages> a{};
        for (std::size_t s = 0; s < pedal.stages; ++s)
        {
            const double t =
                std::tan(std::numbers::pi *
                         std::clamp(hz * static_cast<double>(pedal.spread[s]), 20.0, sampleRate * 0.45) / sampleRate);
            a[s] = static_cast<float>((t - 1.0) / (t + 1.0));
        }
        const auto dryStart = dry;
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            dry = dryStart;
            const auto ch = static_cast<std::size_t>(c);
            for (int i = start; i < start + n; ++i)
            {
                const float in = io[c][i];
                float x = in + feedback * fed[ch];
                for (std::size_t s = 0; s < pedal.stages; ++s)
                {
                    const float y = a[s] * x + state[ch][s]; // first-order allpass
                    state[ch][s] = x - a[s] * y;
                    x = y;
                }
                fed[ch] = dsp::softClip(x);
                const float d = dry.next();
                io[c][i] = d * 0.7f * in + (1.0f - 0.3f * d) * x; // phase: equal halves, near unity
            }
        }
    }
}

// ------------------------------------------------------------ swept delays

const std::vector<SweptDelayModel>& sweptDelayModels()
{
    static const std::vector<SweptDelayModel> models{
        {"flanger", "Flanger", "Jet-plane sweeps, from a gentle shimmer to a metal ring.", 0.6f, 6.0f, 0.3f, 6.0f, 1.0f,
         0.9f, 9000.0f},
        {"chorus.analog", "Analog Chorus", "Warm, dark bucket-brigade chorus with a slow wobble.", 9.0f, 6.0f, 0.7f,
         6.0f, 1.0f, 0.0f, 4200.0f},
        {"flanger.liquid", "Liquid Flanger", "A slow, glassy sweep with an airy top: more shimmer than jet.", 0.35f,
         10.5f, 0.12f, 3.0f, 1.0f, 0.7f, 14000.0f},
        {"chorus.deep", "Deep Chorus", "Watery and wide: the big, wobbling chorus of nineties clean parts.", 5.0f,
         13.0f, 1.1f, 8.0f, 1.0f, 0.0f, 7000.0f},
        {"vibrato", "Vibrato", "Real pitch vibrato, from a gentle lilt to a seasick warp.", 2.0f, 4.0f, 4.5f, 12.0f,
         0.0f, 0.0f, 12000.0f}};
    return models;
}

namespace {
std::vector<ParamSpec> sweptDelayParams(const SweptDelayModel& m)
{
    std::vector<ParamSpec> p{continuous("rate", "Rate", 0.05f, m.rateMax, m.rateDefault, "Hz", m.rateMax * 0.2f),
                             continuous("depth", "Depth", 0.0f, 10.0f, 5.0f)};
    if (m.feedback > 0.0f)
        p.push_back(continuous("regen", "Regen", 0.0f, 10.0f, 5.0f));
    return p;
}
} // namespace

SweptDelayPedal::SweptDelayPedal(const SweptDelayModel& model)
    : Block(model.type, sweptDelayParams(model)), pedal(model)
{}

void SweptDelayPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>((pedal.baseMs + pedal.sweepMs + 1.0) * 0.001 * sampleRate) + 8);
    for (auto& f : top)
        f.setLowPass(sampleRate, pedal.topHz);
    depth.prepare(sampleRate, 0.05);
    reset();
}

void SweptDelayPedal::reset() noexcept
{
    for (auto& l : lines)
        l.reset();
    for (auto& f : top)
        f.reset();
    fed.fill(0.0f);
    phase = 0.0;
    depth.reset(params().get(Depth) * 0.1f);
}

void SweptDelayPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const double hz = params().get(Rate);
    const float regen = pedal.feedback > 0.0f ? pedal.feedback * params().get(Regen) * 0.1f : 0.0f;
    // The same knob bends the pitch by about the same amount at any rate.
    const float reach = pedal.dry > 0.0f ? 1.0f : static_cast<float>(1.0 / (1.0 + hz * 0.35));
    const float toSamples = static_cast<float>(sampleRate * 0.001);
    const float wet = pedal.dry > 0.0f ? 0.75f : 1.0f;
    depth.setTarget(params().get(Depth) * 0.1f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float lfo = 0.5f - 0.5f * static_cast<float>(std::cos(twoPi * phase));
        advance(phase, hz / sampleRate);
        const float at = (pedal.baseMs + pedal.sweepMs * reach * depth.next() * lfo) * toSamples;
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            const auto ch = static_cast<std::size_t>(c);
            const float in = io[c][i];
            lines[ch].push(in + regen * fed[ch]);
            const float late = top[ch].lowPass(lines[ch].read(at));
            fed[ch] = dsp::softClip(late);
            io[c][i] = wet * (pedal.dry * in + late);
        }
    }
}

} // namespace openrig::gear
