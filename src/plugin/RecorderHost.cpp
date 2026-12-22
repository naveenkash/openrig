#include "plugin/RecorderHost.h"

#include "plugin/PluginProcessor.h"

namespace openrig {

namespace {

// A second processor. Its own timer keeps servicing it on the message thread
// while the worker plays audio through it, as in a host.
class OfflineProcessor final : public recorder::OfflineRig
{
public:
    OfflineProcessor(double sampleRate, int inputs, int blockSize)
    {
        if (inputs == 1)
        {
            auto layout = processor.getBusesLayout();
            layout.inputBuses.getReference(0) = juce::AudioChannelSet::mono();
            processor.setBusesLayout(layout);
        }
        processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
        processor.prepareToPlay(sampleRate, blockSize);
    }

    bool restore(const nlohmann::json& rig) override { return processor.restoreRig(rig); }
    void waitForLoads() override { processor.waitForLoads(); }
    bool isSettled() const override { return processor.isRigSettled(); }
    int latencySamples() const override { return processor.getLatencySamples(); }
    void process(juce::AudioBuffer<float>& io) override { processor.processBlock(io, midi); }

private:
    OpenRigProcessor processor;
    juce::MidiBuffer midi;
};

} // namespace

double RecorderHost::sampleRate() const { return processor.getSampleRate(); }
int RecorderHost::inputChannels() const { return processor.getTotalNumInputChannels(); }
int RecorderHost::latencySamples() const { return processor.getLatencySamples(); }
double RecorderHost::tempo() const { return processor.appTempo(); }
void RecorderHost::setTempo(double bpm) { processor.setAppTempo(bpm); }
nlohmann::json RecorderHost::captureRig() const { return processor.captureRig(); }
nlohmann::json RecorderHost::captureTrackRig() const { return processor.captureTrackRig(); }
bool RecorderHost::restoreTrackRig(const nlohmann::json& trackRig) { return processor.restoreTrackRig(trackRig); }

std::unique_ptr<recorder::OfflineRig> RecorderHost::makeOfflineRig(double sampleRate, int inputs, int blockSize) const
{
    return std::make_unique<OfflineProcessor>(sampleRate, inputs, blockSize);
}

} // namespace openrig
