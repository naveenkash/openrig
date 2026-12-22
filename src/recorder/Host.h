#pragma once

// What the recorder needs from the app it runs in. The app implements these
// (plugin/RecorderHost), so the recorder knows nothing of the processor.

#include <juce_audio_basics/juce_audio_basics.h>
#include <nlohmann/json.hpp>

#include <memory>

namespace openrig::recorder {

// A rig of its own that audio is played through faster than real time.
// restore() is for the message thread; the rest is for one worker.
class OfflineRig
{
public:
    virtual ~OfflineRig() = default;

    virtual bool restore(const nlohmann::json& rig) = 0;
    virtual void waitForLoads() = 0;
    virtual bool isSettled() const = 0;
    virtual int latencySamples() const = 0;
    // Forgets what was played before: echoes, reverb, a compressor's grip.
    virtual void reset() = 0;
    virtual void process(juce::AudioBuffer<float>& io) = 0;
};

// The live rig and the device it plays through. Message thread.
class Host
{
public:
    virtual ~Host() = default;

    virtual double sampleRate() const = 0;
    virtual int inputChannels() const = 0;
    virtual int latencySamples() const = 0;
    virtual double tempo() const = 0;
    virtual void setTempo(double bpm) = 0;

    virtual nlohmann::json captureRig() const = 0;
    // The rig with the preset it came from, as a track stores it.
    virtual nlohmann::json captureTrackRig() const = 0;
    virtual bool restoreTrackRig(const nlohmann::json& trackRig) = 0;

    // inputs: 1 or 2.
    virtual std::unique_ptr<OfflineRig> makeOfflineRig(double sampleRate, int inputs, int blockSize) const = 0;
};

} // namespace openrig::recorder
