#pragma once

#include "dsp/CaptureStrip.h"
#include "dsp/NamModel.h"
#include "engine/Block.h"
#include "engine/LockFree.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <mutex>
#include <optional>

namespace openrig::gear {

enum class LoadStatus { Empty, Loading, Ready, Failed };

const char* statusName(LoadStatus s) noexcept;

// Neural Amp Modeler capture slot (F4-F6). Loads .nam files on the
// background loader and swaps them in with a 50 ms raised-cosine crossfade.
// With no model it passes the signal through. Around the model it carries a
// noise gate, a compressor, a tone EQ, a reverb and a dry/wet mix (F25).
class NamAmpBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "nam";
    static constexpr double crossfadeSeconds = 0.05;
    static constexpr double loudnessTargetDb = -18.0;

    explicit NamAmpBlock(engine::Services services, std::string type = typeName);
    ~NamAmpBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Mono; }
    int latencySamples() const noexcept override { return currentLatency.load(std::memory_order_relaxed); }
    double tailSeconds() const noexcept override;
    void saveExtra(nlohmann::json& j) const override;
    void loadExtra(const nlohmann::json& j) override;
    void describe(nlohmann::json& j) const override;

    // Message thread. Loading happens in the background; poll status().
    void loadModel(const juce::File& file, const std::string& expectedSha256 = {});
    void clearModel();

    LoadStatus status() const;
    std::string errorMessage() const;
    std::optional<dsp::NamModelInfo> modelInfo() const;
    juce::File modelFile() const;

    // True once the audio thread runs the newest model with no crossfade
    // left (tests and offline rendering).
    bool isSettled() const noexcept override;

    // A loaded model (or none). Exchanged whole between threads.
    struct Slot
    {
        std::unique_ptr<dsp::NamModel> model;
        float loudnessGain = 1.0f;
        // A capture that says what level reached its amp at full scale is fed at that level.
        float levelGain = 1.0f;
    };

private:
    struct Shared;

    void runSlot(Slot* slot, float* data, int n) noexcept;
    void tryRetire() noexcept;
    void runCompressor(float* data, int n) noexcept;
    void runEq(float* data, int n) noexcept;

    engine::Services services;
    std::shared_ptr<Shared> shared;

    // Audio-thread state.
    Slot* current = nullptr;
    Slot* incoming = nullptr;
    Slot* retiring = nullptr;
    int fadePos = 0;
    int fadeLength = 1;
    std::atomic<bool> busy{false};
    std::atomic<int> currentLatency{0};
    juce::AudioBuffer<float> scratch;
    juce::SmoothedValue<float> inputGain{1.0f}, outputGain{1.0f};
    double sampleRate = 48000.0;
    int maxBlock = 512;

    // Around the model.
    dsp::CaptureGate gate;
    dsp::CaptureCompressor compressor;
    dsp::CaptureEq eq;
    dsp::CaptureReverb reverb;
    dsp::DelayLine dryDelay; // lines the dry signal up with the model's latency
    dsp::Ramp mix, reverbMix;
    bool gateWasOn = false, compWasOn = false, eqWasOn = false;
    bool blendWasOn = false;
};

} // namespace openrig::gear
