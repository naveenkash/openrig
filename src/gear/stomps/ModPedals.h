#pragma once

// Modulation pedals: tremolo, the phasers, and the pedals built on a short
// moving delay (flanger, vibrato, analog chorus).

#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <array>
#include <vector>

namespace openrig::gear {

// Tremolo, free or in time with the tempo.
class TremoloPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "tremolo";
    enum Param { Rate, Depth, Shape, Sync, Level };

    TremoloPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& context) noexcept override { bpm = context.bpm; }

private:
    double sampleRate = 48000.0, phase = 0.0, bpm = 120.0;
    float gain = 1.0f;
    dsp::Ramp level;
};

// A phaser's traits: how many stages it has, where each sits, and how it sweeps.
inline constexpr std::size_t maxPhaserStages = 10;
struct PhaserModel
{
    const char* type;
    const char* name;
    const char* description;
    std::size_t stages;                        // two make one notch
    std::array<float, maxPhaserStages> spread; // each stage's frequency against the sweep's
    float lowHz, highHz;                       // the sweep's ends at full depth
    float lean;                                // 1 = an even sweep; higher spends longer low, like a lamp and photocell
    float feedback;                            // at most; 0 = no Colour knob
    bool triangle = false;                     // a straight-sided sweep instead of a round one
    float fixedHz = 0.0f;                      // where the stages with a spread of 0 stand still
};
const std::vector<PhaserModel>& phaserModels();

class PhaserPedal final : public engine::Block
{
public:
    enum Param { Speed, Depth, Mode, Feedback }; // Feedback last: not every phaser has it

    explicit PhaserPedal(const PhaserModel& model);
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    const PhaserModel& pedal;
    double sampleRate = 48000.0, phase = 0.0;
    std::array<std::array<float, maxPhaserStages>, 2> state{};
    std::array<float, 2> fed{};
    dsp::Ramp dry;
};

// A pedal whose sound is a short delay that moves.
struct SweptDelayModel
{
    const char* type;
    const char* name;
    const char* description;
    float baseMs, sweepMs;      // the delay at rest and how far Depth moves it
    float rateDefault, rateMax; // Hz
    float dry;                  // dry signal beside the delayed one
    float feedback;             // the Regen knob's most; 0 = no such knob
    float topHz;                // a bucket-brigade line's lost highs
    bool triangle = false;      // a straight-sided sweep instead of a round one
    bool inverted = false;      // the delayed copy, and what is fed back, upside down
};
const std::vector<SweptDelayModel>& sweptDelayModels();

class SweptDelayPedal final : public engine::Block
{
public:
    enum Param { Rate, Depth, Regen };

    explicit SweptDelayPedal(const SweptDelayModel& model);
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    double tailSeconds() const noexcept override { return pedal.feedback > 0.0f ? 0.2 : 0.03; }

private:
    const SweptDelayModel& pedal;
    double sampleRate = 48000.0, phase = 0.0;
    std::array<dsp::DelayLine, 2> lines;
    std::array<dsp::OnePole, 2> top;
    std::array<float, 2> fed{};
    dsp::Ramp depth;
};

} // namespace openrig::gear
