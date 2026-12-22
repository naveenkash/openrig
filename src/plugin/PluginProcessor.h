#pragma once

#include "app/AppCore.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

namespace openrig {

// What makes the app a plug-in: buses, parameters, the saved state, and the
// audio callback. Everything else is in core().
class OpenRigProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    OpenRigProcessor();
    ~OpenRigProcessor() override;

    void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override; // defined in PluginEntry.cpp
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OpenRig"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return appCore.session().engine().tailSeconds(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

    // The app itself: the processor feeds it audio, MIDI and parameters.
    AppCore& core() noexcept { return appCore; }

    // Editor window size, saved with the plugin state.
    juce::Point<int> editorSize() const noexcept { return uiSize; }
    void setEditorSize(juce::Point<int> size) noexcept { uiSize = size; }

    // Something the plugin wrapper needs kept alive as long as the
    // processor (the standalone's MIDI input watcher).
    void attachWrapperHelper(std::unique_ptr<juce::Timer> helper) { wrapperHelper = std::move(helper); }

private:
    void timerCallback() override { appCore.service(); }

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* inputTrimDb = nullptr;
    std::atomic<float>* outputLevelDb = nullptr;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGain{1.0f};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain{1.0f};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tunerMuteGain{1.0f}; // 5 ms, as on a stage tuner

    AppCore appCore;
    std::unique_ptr<juce::Timer> wrapperHelper;
    juce::Point<int> uiSize{1280, 800};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenRigProcessor)
};

} // namespace openrig
