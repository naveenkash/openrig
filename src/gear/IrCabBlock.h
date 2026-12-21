#pragma once

#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "engine/Block.h"
#include "gear/NamAmpBlock.h"

#include <juce_dsp/juce_dsp.h>

#include <functional>

namespace openrig::gear {

// Custom IR cabinet (F7): mono or stereo .wav IRs up to 500 ms, resampled to
// the host rate, with low/high cut, tilt, size, volume, polarity, delay and
// an on/off switch. IR changes crossfade over 50 ms.
class IrCabBlock : public engine::Block
{
public:
    static constexpr const char* typeName = "ircab";
    static constexpr double maxIrSeconds = 0.5;
    static constexpr float maxDelayMs = 25.0f;

    explicit IrCabBlock(engine::Services services);
    ~IrCabBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::MonoToStereo; }
    double tailSeconds() const noexcept override { return maxIrSeconds; }
    void serviceMessageThread() override;
    void saveExtra(nlohmann::json& j) const override;
    void loadExtra(const nlohmann::json& j) override;
    void describe(nlohmann::json& j) const override;

    // Message thread.
    void loadIr(const juce::File& file, const std::string& expectedSha256 = {});
    // Message thread: use an IR that is already in memory (built-in cabinets).
    void loadIr(juce::AudioBuffer<float> ir, double irSampleRate, juce::String displayName);
    void clearIr();

    LoadStatus status() const;
    // Number of parameters IrCabBlock itself defines; subclasses append theirs.
    static constexpr int baseParamCount = 8;
    std::string errorMessage() const;
    juce::File irFile() const;
    juce::String irName() const;
    bool isStereoIr() const noexcept;
    int loadedIrLength() const;
    // Length of the IR the convolution engine is running right now (it
    // switches on the audio thread once the background build finishes).
    int activeIrLength() const;
    bool isSettled() const noexcept override;

    // Loads an IR file the way loadIr() does: trimmed to 500 ms and
    // level-normalised (see normaliseLevel). Throws std::runtime_error.
    static juce::AudioBuffer<float> readIrFile(const juce::File& file, double& sampleRate);
    // Scales an IR to unity average gain over 100 Hz-4 kHz, so cabs play at
    // the same level as each other and as bypass. Throws if it's silent.
    static void normaliseLevel(juce::AudioBuffer<float>& ir, double sampleRate);
    // The highest channel's average power gain over 100 Hz-4 kHz.
    static double bandPower(const juce::AudioBuffer<float>& ir, double sampleRate);
    // Stretches an IR in time by factor (>1 = bigger cabinet, lower
    // resonances), keeping its level.
    static juce::AudioBuffer<float> stretch(const juce::AudioBuffer<float>& ir, double factor, double sampleRate);
    // The two halves of stretch(): the resampling alone, which is linear
    // (parts of an IR stretched one by one sum to the stretched whole), and
    // the gain stretch() then applies to keep the level.
    static juce::AudioBuffer<float> stretchShape(const juce::AudioBuffer<float>& ir, double factor);
    static double stretchGain(const juce::AudioBuffer<float>& ir, double factor, double sampleRate);

    // The convolver takes a new response on a thread of its own and gives
    // no sign when it has; all it reports is the length it is running. So
    // every response handed to one ends in a little silence whose length is
    // different each time (a "stamp"): when the convolver reports that
    // length, it is playing that response, even if the one before was just
    // as long (a mic moved). Stamp advances the count and returns the
    // response with its padding; runs() says whether a convolver has it.
    struct Stamp
    {
        int count = 0;
        int padded = 0; // the last response's length with its padding, at its own rate
        double rate = 48000.0;
        juce::AudioBuffer<float> apply(const juce::AudioBuffer<float>& mono, double sourceRate);
        int padding() const noexcept; // in samples at the response's own rate
        // The length a convolver running at processRate reports for it.
        int lengthAt(double processRate) const noexcept;
        bool runs(const juce::dsp::Convolution& c, double processRate) const noexcept;
    };

protected:
    // For subclasses (built-in cabinets) that add parameters of their own.
    IrCabBlock(engine::Services services, std::string type, std::vector<engine::ParamSpec> extraParams);
    bool canLoad() const noexcept { return services.loader != nullptr; }
    // Message thread: build an IR on the loader thread and use it as is (no
    // normalising; the maker sets the level). make must not refer to the
    // block: the block can be gone by the time it runs.
    void loadGenerated(std::function<juce::AudioBuffer<float>()> make, double irSampleRate);
    void postToLoader(std::function<void()> job);
    float sizePercent() const noexcept;

    // For a subclass that measures a part of the cab's sound on its own:
    // the cab's cut and tilt filters with state of their own, and the gain
    // the cab's output has (volume, the on/off fade, the first IR's fade-in).
    // Audio thread, after process().
    struct Tone
    {
        std::array<dsp::Biquad, 4> filters;
        int version = -1;
        void reset() noexcept
        {
            for (auto& f : filters)
                f.reset();
        }
    };
    void applyTone(Tone& tone, float* data, int numSamples) const noexcept;
    float outputGain() const noexcept;

private:
    struct Shared;
    void postLoad(float size);
    void updateFilters() noexcept;

    engine::Services services;
    std::shared_ptr<Shared> shared;
    float loadedSize = 100.0f;

    // Audio-thread state.
    std::array<dsp::Biquad, 2> hpf, lpf, lowShelf, highShelf;
    dsp::DelayLine delay;
    juce::SmoothedValue<float> volume{1.0f};
    juce::AudioBuffer<float> dryCopy;
    float lastHpf = -1, lastLpf = -1, lastTilt = -100;
    bool hpfActive = false, lpfActive = false, tiltActive = false;
    int toneVersion = 0;
    double sampleRate = 48000.0;
    int maxBlock = 512;
    float onMix = 1.0f;

public:
    float activeAmount() const noexcept override { return onMix; }

private:
    float arrival = 1.0f; // fade-in of the first IR, from silence
};

} // namespace openrig::gear
