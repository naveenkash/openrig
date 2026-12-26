#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_data_structures/juce_data_structures.h>
#include <nlohmann/json.hpp>

#include <functional>
#include <string>

namespace openrig {

// The standalone app's audio and MIDI settings (features doc §14.1): which
// driver, devices, channels, sample rate and buffer size, which MIDI inputs,
// and whether the input is muted. A thin layer over the app's
// AudioDeviceManager that speaks the UI's JSON. Message thread.
//
// Every number it reports is the device's own: the rate and buffer it is
// running at, and the latencies its driver states.
class AudioSetup
{
public:
    // muteInput is the app's "mute the input" value (JUCE's standalone holder
    // has one); save is called after every change so it survives a restart.
    AudioSetup(juce::AudioDeviceManager& manager, juce::Value muteInput, std::function<void()> save);

    nlohmann::json state() const;

    // One change at a time, as the dialog makes them:
    //   {"type": name}                  driver (CoreAudio, ASIO, ...)
    //   {"input": name} {"output": name}   device; "" for none
    //   {"sampleRate": hz} {"bufferSize": samples}
    //   {"inputChannels": [index...]}   one or two of the device's inputs
    //   {"outputChannels": [index...]}  one or two of its outputs
    //   {"muteInput": bool}
    //   {"midiInput": {"id": identifier, "on": bool}}
    //   {"testTone": true}
    //   {"controlPanel": true}          the driver's own panel, if it has one
    // Returns an empty string, or what the driver said went wrong.
    std::string apply(const nlohmann::json& change);

    // For a first run: use an audio interface if one is connected, listen to
    // the first input alone (a guitar is one channel; two would halve it into
    // a mono rig), and unmute the input
    // unless it is a computer's own microphone playing into its own
    // speakers, which would howl.
    void applyFirstRunDefaults();
    // An audio interface that is connected while the app listens to the
    // computer's own microphone; empty if there is none.
    juce::String unusedInterface() const;
    static bool wouldFeedBack(const juce::String& inputDevice, const juce::String& outputDevice);

private:
    void open(const juce::AudioDeviceManager::AudioDeviceSetup& setup);
    // JUCE opens a device's first two inputs; a guitar is on one.
    void listenToFirstInput();

    juce::AudioDeviceManager& manager;
    juce::Value muteInput;
    std::function<void()> save;
    std::string lastError;
};

} // namespace openrig
