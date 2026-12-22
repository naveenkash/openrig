#pragma once

#include "dsp/Biquad.h"
#include "dsp/Smooth.h"
#include "dsp/ToneStack.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>

namespace openrig::gear {

// The circuit traits of one of OpenRig's own amps. All values are
// OpenRig's: the tone stack uses common textbook component values.
struct AmpModel
{
    const char* type;
    const char* name;
    const char* group;
    const char* description;
    const char* defaultCab;

    dsp::ToneStack::Components stack;
    int stages;                       // preamp triode stages, 1..3
    float gainMinDb, gainMaxDb;       // gain knob range before the first stage
    std::array<float, 3> stageGainDb; // fixed gain of each stage
    std::array<float, 3> stageBias;   // operating point: sets asymmetry
    float inputHighPassHz;            // tightens the lows into the preamp
    float couplingHz;                 // high-pass between stages
    float millerHz;                   // low-pass after each stage
    float brightDb;                   // bright switch boost (0 = the amp has no bright switch)
    float powerGainDb;                // drive into the power stage at master 10
    float sag;                        // supply sag, 0..1
    float presenceHz, depthHz;
    float outputDb;          // level trim so every amp sits at a similar level
    bool solidState = false; // transistors: the stages clip hard and evenly

    bool hasBright() const noexcept { return brightDb > 0.0f; }
};

const std::vector<AmpModel>& ampModels(); // all of them, in browser order
const std::vector<AmpModel>& leadAmps();
const std::vector<AmpModel>& bassAmps();

// A parametric amp: input filter and bright switch, 1-3 asymmetric triode
// stages (or hard, even transistor ones) with coupling and Miller filtering, the passive
// tone stack, presence/depth, and a push-pull power stage with sag. The
// non-linear part runs at 4x oversampling.
class AmpBlock final : public engine::Block
{
public:
    enum Param { Gain, Bass, Middle, Treble, Presence, Depth, Master, Bright }; // Bright last: not every amp has it

    explicit AmpBlock(const AmpModel& model);
    ~AmpBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }
    void describe(nlohmann::json& j) const override;

    const AmpModel& model() const noexcept { return amp; }

    static constexpr int oversamplingFactor = 4;

private:
    void updateFilters() noexcept;

    const AmpModel& amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sampleRate = 48000.0, osRate = 192000.0;
    int latency = 0;

    struct Channel
    {
        dsp::OnePole inputHighPass;
        dsp::Biquad bright;
        std::array<dsp::OnePole, 3> coupling, miller;
        dsp::ToneStack stack;
        dsp::Biquad presence, depth;
        dsp::OnePole outputDc;
        dsp::EnvelopeFollower sagEnvelope;
    };
    std::array<Channel, 2> channels;
    std::array<float, 3> stageOffset{};
    dsp::Ramp preGain, powerGain, outputGain;
    float stackRecovery = 1.0f;
    std::array<float, 8> lastKnobs{};
};

} // namespace openrig::gear
