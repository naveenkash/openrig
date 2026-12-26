#include "app/AudioSetup.h"

namespace openrig {

using json = nlohmann::json;

namespace {
json names(const juce::StringArray& list)
{
    auto out = json::array();
    for (const auto& s : list)
        out.push_back(s.toStdString());
    return out;
}

json bits(const juce::BigInteger& set)
{
    auto out = json::array();
    for (int i = set.findNextSetBit(0); i >= 0; i = set.findNextSetBit(i + 1))
        out.push_back(i);
    return out;
}

bool has(const juce::String& name, std::initializer_list<const char*> words)
{
    for (const auto* w : words)
        if (name.containsIgnoreCase(w))
            return true;
    return false;
}

// A computer's own, as far as its name tells.
bool isMicrophone(const juce::String& device)
{
    return has(device, {"microphone", "built-in", "internal", "webcam", "camera", "mic array"});
}

// One or two channels, from a list of indices.
bool channelsFrom(const json& list, int available, juce::BigInteger& set)
{
    if (!list.is_array() || list.empty() || list.size() > 2)
        return false;
    juce::BigInteger wanted;
    for (const auto& v : list)
    {
        if (!v.is_number_integer())
            return false;
        const int i = v.get<int>();
        if (i < 0 || i >= available)
            return false;
        wanted.setBit(i);
    }
    set = wanted;
    return true;
}
} // namespace

AudioSetup::AudioSetup(juce::AudioDeviceManager& m, juce::Value mute, std::function<void()> s)
    : manager(m), muteInput(std::move(mute)), save(std::move(s))
{}

bool AudioSetup::wouldFeedBack(const juce::String& inputDevice, const juce::String& outputDevice)
{
    return isMicrophone(inputDevice) && has(outputDevice, {"speaker", "built-in", "internal", "display"});
}

juce::String AudioSetup::unusedInterface() const
{
    auto* type = manager.getCurrentDeviceTypeObject();
    if (type == nullptr || !isMicrophone(manager.getAudioDeviceSetup().inputDeviceName))
        return {};
    const auto outputs = type->getDeviceNames(false);
    for (const auto& name : type->getDeviceNames(true))
        // An audio interface plays as well as listens. So do headsets, and what other programs install.
        if (outputs.contains(name) && !isMicrophone(name) &&
            !has(name, {"airpods", "buds", "headset", "headphone", "teams", "zoom", "blackhole", "loopback"}))
            return name;
    return {};
}

json AudioSetup::state() const
{
    json j;
    auto types = json::array();
    for (auto* t : manager.getAvailableDeviceTypes())
        types.push_back(t->getTypeName().toStdString());
    j["types"] = std::move(types);
    j["type"] = manager.getCurrentAudioDeviceType().toStdString();

    auto* type = manager.getCurrentDeviceTypeObject();
    j["inputs"] = type != nullptr ? names(type->getDeviceNames(true)) : json::array();
    j["outputs"] = type != nullptr ? names(type->getDeviceNames(false)) : json::array();

    const auto setup = manager.getAudioDeviceSetup();
    j["input"] = setup.inputDeviceName.toStdString();
    j["output"] = setup.outputDeviceName.toStdString();
    j["unusedInterface"] = unusedInterface().toStdString();
    j["muteInput"] = static_cast<bool>(muteInput.getValue());
    j["error"] = lastError;

    auto* device = manager.getCurrentAudioDevice();
    j["running"] = device != nullptr && device->isOpen();
    j["sampleRates"] = json::array();
    j["bufferSizes"] = json::array();
    j["inputChannels"] = json::array();
    j["outputChannels"] = json::array();
    j["inputActive"] = json::array();
    j["outputActive"] = json::array();
    if (device != nullptr)
    {
        for (const double r : device->getAvailableSampleRates())
            j["sampleRates"].push_back(r);
        for (const int b : device->getAvailableBufferSizes())
            j["bufferSizes"].push_back(b);
        j["sampleRate"] = device->getCurrentSampleRate();
        j["bufferSize"] = device->getCurrentBufferSizeSamples();
        j["inputChannels"] = names(device->getInputChannelNames());
        j["outputChannels"] = names(device->getOutputChannelNames());
        j["inputActive"] = bits(device->getActiveInputChannels());
        j["outputActive"] = bits(device->getActiveOutputChannels());
        // As the driver states them, in samples; they don't include the buffer.
        j["inputLatency"] = device->getInputLatencyInSamples();
        j["outputLatency"] = device->getOutputLatencyInSamples();
        j["bitDepth"] = device->getCurrentBitDepth();
        j["xruns"] = device->getXRunCount(); // -1: the driver doesn't count them
        j["cpu"] = manager.getCpuUsage();
        j["hasControlPanel"] = device->hasControlPanel();
    }

    auto midi = json::array();
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        midi.push_back({{"id", d.identifier.toStdString()},
                        {"name", d.name.toStdString()},
                        {"on", manager.isMidiInputDeviceEnabled(d.identifier)}});
    j["midiInputs"] = std::move(midi);
    return j;
}

std::string AudioSetup::apply(const json& change)
{
    lastError.clear();
    const auto fail = [this](std::string message) {
        lastError = std::move(message);
        return lastError;
    };
    if (!change.is_object())
        return fail("Not a change");

    if (change.contains("muteInput") && change["muteInput"].is_boolean())
    {
        muteInput.setValue(change["muteInput"].get<bool>());
    }
    else if (change.contains("midiInput") && change["midiInput"].is_object())
    {
        const auto& m = change["midiInput"];
        const juce::String id(m.value("id", std::string()));
        if (id.isEmpty())
            return fail("No such MIDI input");
        manager.setMidiInputDeviceEnabled(id, m.value("on", false));
    }
    else if (change.contains("testTone"))
    {
        manager.playTestSound();
        return {};
    }
    else if (change.contains("controlPanel"))
    {
        if (auto* device = manager.getCurrentAudioDevice(); device != nullptr && device->hasControlPanel())
            device->showControlPanel();
        return {};
    }
    else if (change.contains("type") && change["type"].is_string())
    {
        manager.setCurrentAudioDeviceType(juce::String(change["type"].get<std::string>()), true);
        listenToFirstInput();
    }
    else
    {
        auto setup = manager.getAudioDeviceSetup();
        auto* device = manager.getCurrentAudioDevice();
        // Drivers like ASIO have one device for both directions.
        auto* type = manager.getCurrentDeviceTypeObject();
        const bool oneDevice = type != nullptr && !type->hasSeparateInputsAndOutputs();
        const char* which = change.contains("input") ? "input" : change.contains("output") ? "output" : nullptr;
        if (oneDevice && which != nullptr && change[which].is_string())
        {
            setup.inputDeviceName = setup.outputDeviceName = juce::String(change[which].get<std::string>());
            setup.useDefaultOutputChannels = true;
            setup.useDefaultInputChannels = false;
            setup.inputChannels.clear();
            if (setup.inputDeviceName.isNotEmpty())
                setup.inputChannels.setBit(0);
        }
        else if (change.contains("input") && change["input"].is_string())
        {
            setup.inputDeviceName = juce::String(change["input"].get<std::string>());
            // A different device: its first input, alone.
            setup.useDefaultInputChannels = false;
            setup.inputChannels.clear();
            if (setup.inputDeviceName.isNotEmpty())
                setup.inputChannels.setBit(0);
        }
        else if (change.contains("output") && change["output"].is_string())
        {
            setup.outputDeviceName = juce::String(change["output"].get<std::string>());
            setup.useDefaultOutputChannels = true;
        }
        else if (change.contains("sampleRate") && change["sampleRate"].is_number())
        {
            setup.sampleRate = change["sampleRate"].get<double>();
        }
        else if (change.contains("bufferSize") && change["bufferSize"].is_number())
        {
            setup.bufferSize = change["bufferSize"].get<int>();
        }
        else if (change.contains("inputChannels"))
        {
            const int available = device != nullptr ? device->getInputChannelNames().size() : 0;
            if (!channelsFrom(change["inputChannels"], available, setup.inputChannels))
                return fail("Choose one or two of the device's inputs");
            setup.useDefaultInputChannels = false;
        }
        else if (change.contains("outputChannels"))
        {
            const int available = device != nullptr ? device->getOutputChannelNames().size() : 0;
            if (!channelsFrom(change["outputChannels"], available, setup.outputChannels))
                return fail("Choose one or two of the device's outputs");
            setup.useDefaultOutputChannels = false;
        }
        else
        {
            return fail("Unknown audio setting");
        }
        open(setup);
    }
    if (save)
        save();
    return lastError;
}

void AudioSetup::open(const juce::AudioDeviceManager::AudioDeviceSetup& setup)
{
    const auto before = manager.getAudioDeviceSetup();
    lastError = manager.setAudioDeviceSetup(setup, true).toStdString();
    // Muted only so as not to howl: a guitar in the new device is meant to be heard.
    if (lastError.empty() && wouldFeedBack(before.inputDeviceName, before.outputDeviceName) &&
        !wouldFeedBack(setup.inputDeviceName, setup.outputDeviceName))
        muteInput.setValue(false);
}

void AudioSetup::listenToFirstInput()
{
    auto setup = manager.getAudioDeviceSetup();
    auto* device = manager.getCurrentAudioDevice();
    if (device == nullptr || device->getActiveInputChannels().countNumberOfSetBits() <= 1)
        return;
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    setup.inputChannels.setBit(device->getActiveInputChannels().findNextSetBit(0));
    manager.setAudioDeviceSetup(setup, true);
}

void AudioSetup::applyFirstRunDefaults()
{
    if (const auto interface = unusedInterface(); interface.isNotEmpty())
        apply({{"input", interface.toStdString()}});
    listenToFirstInput();
    const auto setup = manager.getAudioDeviceSetup();
    muteInput.setValue(wouldFeedBack(setup.inputDeviceName, setup.outputDeviceName));
    if (save)
        save();
}

} // namespace openrig
