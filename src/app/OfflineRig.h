#pragma once

#include "app/RigSession.h"
#include "recorder/Host.h"

#include <juce_events/juce_events.h>

namespace openrig {

// A rig of its own, with no window or device. A timer keeps servicing it on
// the message thread while a worker plays audio through it, as in a host.
class OfflineRig final : public recorder::OfflineRig, private juce::Timer
{
public:
    // inputs: 1 or 2.
    OfflineRig(double sampleRate, int inputs, int blockSize);
    ~OfflineRig() override { stopTimer(); }

    bool restore(const nlohmann::json& rig) override { return session.restoreRig(rig); }
    void waitForLoads() override { session.waitForLoads(); }
    bool isSettled() const override { return session.isRigSettled() && blocksSettled.load(); }
    int latencySamples() const override { return latency.load(); }
    void reset() override { session.engine().reset(); }
    void process(juce::AudioBuffer<float>& io) override;

private:
    void timerCallback() override;

    RigSession session;
    const int numInputs;
    std::atomic<int> latency{0};
    std::atomic<bool> blocksSettled{false}; // asked by the worker, answered on the message thread
};

} // namespace openrig
