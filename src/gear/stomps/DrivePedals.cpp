#include "gear/stomps/DrivePedals.h"

#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

#include <algorithm>

namespace openrig::gear {

using namespace engine;
using Filter = dsp::Biquad::Type;

namespace {

// Straight up to a rounded corner, then flat at 1.
inline float hardClip(float v) noexcept
{
    v = std::clamp(v, -1.5f, 1.5f);
    return v - v * v * v * (4.0f / 27.0f);
}

inline float clipSample(Clip clip, float v) noexcept
{
    switch (clip)
    {
    case Clip::Soft:
        return std::tanh(v);
    case Clip::Hard:
        return hardClip(v);
    case Clip::Uneven:
        return v >= 0.0f ? std::tanh(v) : 0.45f * std::tanh(v * (1.0f / 0.45f));
    case Clip::Gated:
    {
        // Nothing passes until the wave gets over the transistor's threshold.
        const float over = std::abs(v) - 0.6f;
        return over <= 0.0f ? 0.0f : std::copysign(hardClip(over), v);
    }
    case Clip::Octave:
        return hardClip(v);
    }
    return v;
}

} // namespace

DrivePedal::DrivePedal(const DriveModel& model)
    : Block(model.type, {continuous("drive", "Drive", 0.0f, 10.0f, 5.0f), continuous("tone", "Tone", 0.0f, 10.0f, 5.0f),
                         continuous("body", "Body", -12.0f, 12.0f, 0.0f, "dB"),
                         continuous("level", "Level", -24.0f, 12.0f, 0.0f, "dB")}),
      pedal(model)
{}

DrivePedal::~DrivePedal() = default;

float DrivePedal::driveGain() const noexcept
{
    return dsp::dbToGain(pedal.gainMinDb + (pedal.gainMaxDb - pedal.gainMinDb) * params().get(Drive) * 0.1f);
}

float DrivePedal::levelGain() const noexcept { return dsp::dbToGain(params().get(Level) + pedal.outputDb); }

void DrivePedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));
    const double osRate = sampleRate * 4.0;
    for (auto& ch : channels)
    {
        ch.highPass.setLowPass(osRate, pedal.highPassHz);
        ch.push.set(Filter::Peak, osRate, pedal.midHz, 0.7, pedal.midDb);
        ch.between.setLowPass(osRate, pedal.clip == Clip::Octave ? 120.0 : 5000.0);
        ch.scoop.set(Filter::Peak, sampleRate, pedal.scoopHz, 0.7, pedal.scoopDb);
        ch.fizz.set(Filter::LowPass, sampleRate, pedal.fizzHz, 0.7071);
        ch.dcBlock.setLowPass(sampleRate, 14.0);
    }
    gainRamp.prepare(osRate, 0.02);
    level.prepare(sampleRate, 0.02);
    lastTone = lastBody = -100.0f;
    reset();
}

void DrivePedal::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& ch : channels)
    {
        for (auto* f : {&ch.highPass, &ch.between, &ch.tone, &ch.dcBlock})
            f->reset();
        for (auto* f : {&ch.push, &ch.scoop, &ch.body, &ch.fizz})
            f->reset();
    }
    gainRamp.reset(driveGain());
    level.reset(levelGain());
}

void DrivePedal::updateFilters() noexcept
{
    if (const float t = params().get(Tone); t != lastTone)
    {
        lastTone = t;
        for (auto& ch : channels)
            ch.tone.setLowPass(sampleRate, 700.0 * std::exp2(static_cast<double>(t) * 0.46)); // 700 Hz .. 17 kHz
    }
    if (const float b = params().get(Body); b != lastBody)
    {
        lastBody = b;
        for (auto& ch : channels)
            ch.body.set(Filter::LowShelf, sampleRate, pedal.bodyHz, 0.7, b);
    }
}

void DrivePedal::clipSamples(float* d, int n, std::size_t c, dsp::Ramp& gain) noexcept
{
    auto& ch = channels[c];
    const float second = pedal.secondStageDb > 0.0f ? dsp::dbToGain(pedal.secondStageDb) : 0.0f;
    const float room = pedal.headroom, perRoom = 1.0f / pedal.headroom;
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        float v = ch.push.process(ch.highPass.highPass(x));
        // Folding the wave over doubles its pitch. It has to happen before
        // the clipping: a square wave folded over is nothing at all.
        if (pedal.clip == Clip::Octave)
            v = ch.between.highPass(std::abs(v)) + 0.12f * v;
        float y = clipSample(pedal.clip, v * gain.next() * perRoom);
        if (second > 0.0f)
            y = std::tanh(second * ch.between.lowPass(y));
        d[i] = room * y + pedal.clean * x;
    }
}

void DrivePedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (oversampling == nullptr)
        return;
    numChannels = std::min(numChannels, 2);
    updateFilters();
    gainRamp.setTarget(driveGain());
    level.setTarget(levelGain());

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const auto gainStart = gainRamp;
    for (int c = 0; c < numChannels; ++c)
    {
        gainRamp = gainStart; // both channels follow the same moving knob
        clipSamples(up.getChannelPointer(static_cast<std::size_t>(c)), static_cast<int>(up.getNumSamples()),
                    static_cast<std::size_t>(c), gainRamp);
    }
    oversampling->processSamplesDown(block);

    const auto levelStart = level;
    for (int c = 0; c < numChannels; ++c)
    {
        level = levelStart;
        auto& ch = channels[static_cast<std::size_t>(c)];
        for (int i = 0; i < numSamples; ++i)
        {
            const float y = ch.body.process(ch.scoop.process(ch.dcBlock.highPass(io[c][i])));
            io[c][i] = ch.fizz.process(ch.tone.lowPass(y)) * level.next();
        }
    }
}

// ----------------------------------------------------------------- models

const std::vector<DriveModel>& driveModels()
{
    // type, name, description; clip; high-pass Hz; push Hz, dB; gain min,
    // max; second stage dB; headroom; clean; scoop Hz, dB; fizz Hz; body Hz;
    // output trim
    static const std::vector<DriveModel> models{
        {"boost.clean", "Clean Boost", "Louder without changing the sound: drives the amp, not itself.", Clip::Soft, 10,
         1000, 0, 0, 10, 0, 4.0f, 0, 1000, 0, 20000, 200, 0},
        {"boost.treble", "Treble Boost", "Thins the lows and pushes the top, to wake up a dark amp.", Clip::Uneven, 700,
         2600, 4, 6, 24, 0, 1.2f, 0, 1000, 0, 12000, 300, -8},
        {"drive.open", "Open Drive", "Transparent overdrive: your own tone, with a little grit.", Clip::Soft, 60, 900,
         1, 4, 30, 0, 0.6f, 0.45f, 1000, 0, 14000, 180, -9},
        {"drive.stack", "Stack Drive", "A cranked rock amp in a pedal: open, loud mids and a hard edge.", Clip::Uneven,
         120, 800, 3, 10, 40, 6, 0.5f, 0, 500, 2, 9000, 150, -8},
        {"drive.gold", "Gold Drive", "Smooth, sweet lead overdrive with a rounded top.", Clip::Soft, 250, 1100, 5, 10,
         42, 4, 0.5f, 0.1f, 700, 1, 6500, 200, -9},
        {"dist.classic", "Distortion", "Straight-ahead hard-clipped distortion with a sharp attack.", Clip::Hard, 90,
         1000, 2, 14, 48, 0, 0.35f, 0, 800, 0, 8000, 160, -6},
        {"dist.grit", "Grit Distortion", "Gnarly, compressed distortion that turns into a fuzz at the top.", Clip::Hard,
         50, 1400, 4, 18, 60, 0, 0.35f, 0, 1200, 2, 6000, 180, -7},
        {"dist.scoop", "Scooped Metal", "Heavy, hollowed-out metal: big lows, no mids, cutting top.", Clip::Hard, 110,
         1200, 3, 20, 58, 8, 0.35f, 0, 650, -11, 8500, 110, -1.5},
        {"dist.tight", "Tight Metal", "Precise high gain with trimmed lows, for fast palm mutes.", Clip::Hard, 320,
         1500, 6, 18, 54, 8, 0.35f, 0, 1600, 3, 7500, 130, -7.5},
        {"dist.bass", "Bass Drive", "Growl on top, with your clean low end kept underneath.", Clip::Uneven, 350, 900, 3,
         10, 44, 0, 0.35f, 0.7f, 600, 0, 7000, 90, -5},
        {"fuzz.round", "Round Fuzz", "Sixties fuzz: warm, woolly, and it cleans up as you play softer.", Clip::Uneven,
         60, 500, 2, 16, 52, 0, 0.4f, 0, 500, 1, 5500, 150, -4.5},
        {"fuzz.wall", "Wall Fuzz", "Endless sustain behind a wide, scooped wall of fuzz.", Clip::Soft, 80, 700, 0, 20,
         60, 20, 0.4f, 0, 1000, -8, 6500, 120, -3},
        {"fuzz.torn", "Torn Fuzz", "A dying battery: notes rip, splutter and cut off short.", Clip::Gated, 90, 1200, 3,
         24, 56, 0, 0.4f, 0, 900, 0, 7000, 150, -7},
        {"fuzz.octave", "Octave Fuzz", "Fuzz with a ringing octave above; best on single high notes.", Clip::Octave,
         140, 900, 3, 18, 50, 0, 0.4f, 0, 1000, 0, 8000, 150, -6},
    };
    return models;
}

bool isDrivePedal(std::string_view type)
{
    return type == OverdriveBlock::typeName ||
           std::any_of(driveModels().begin(), driveModels().end(), [&](const auto& m) { return type == m.type; });
}

} // namespace openrig::gear
