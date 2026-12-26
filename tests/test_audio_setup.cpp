// The standalone app's audio and MIDI settings (features doc §14.1).
#include "app/AudioSetup.h"
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <juce_audio_utils/juce_audio_utils.h>

#include <cmath>
#include <numbers>

using namespace openrig;
using json = nlohmann::json;

namespace {

// An audio interface that exists only here: four inputs and four outputs,
// with rates, buffer sizes and latencies of its own. pump() plays a block,
// as its driver would.
struct FakeDevice final : juce::AudioIODevice
{
    FakeDevice(const juce::String& outName, const juce::String& inName, int ins, int outs)
        : AudioIODevice(outName.isNotEmpty() ? outName : inName, "Fake"), inputs(inName.isNotEmpty() ? ins : 0),
          outputs(outName.isNotEmpty() ? outs : 0)
    {}
    ~FakeDevice() override { close(); }

    juce::StringArray getOutputChannelNames() override
    {
        juce::StringArray n;
        for (int i = 0; i < outputs; ++i)
            n.add("Line Out " + juce::String(i + 1));
        return n;
    }
    juce::StringArray getInputChannelNames() override
    {
        juce::StringArray n;
        for (int i = 0; i < inputs; ++i)
            n.add("Instrument " + juce::String(i + 1));
        return n;
    }
    juce::Array<double> getAvailableSampleRates() override { return {44100.0, 48000.0, 88200.0, 96000.0}; }
    juce::Array<int> getAvailableBufferSizes() override { return {32, 64, 128, 256, 512, 1024}; }
    int getDefaultBufferSize() override { return 256; }
    juce::String open(const juce::BigInteger& in, const juce::BigInteger& out, double sampleRate,
                      int bufferSize) override
    {
        close();
        if (!getAvailableSampleRates().contains(sampleRate))
            return "The device can't run at " + juce::String(sampleRate) + " Hz";
        activeIn = in;
        activeOut = out;
        activeIn.setRange(inputs, 64, false);
        activeOut.setRange(outputs, 64, false);
        rate = sampleRate;
        buffer = getAvailableBufferSizes().contains(bufferSize) ? bufferSize : getDefaultBufferSize();
        opened = true;
        return {};
    }
    void close() override
    {
        stop();
        opened = false;
    }
    bool isOpen() override { return opened; }
    void start(juce::AudioIODeviceCallback* c) override
    {
        if (c != nullptr && c != callback)
            c->audioDeviceAboutToStart(this);
        callback = c;
    }
    void stop() override
    {
        if (auto* c = std::exchange(callback, nullptr))
            c->audioDeviceStopped();
    }
    bool isPlaying() override { return callback != nullptr; }
    juce::String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return buffer; }
    double getCurrentSampleRate() override { return rate; }
    int getCurrentBitDepth() override { return 24; }
    juce::BigInteger getActiveOutputChannels() const override { return activeOut; }
    juce::BigInteger getActiveInputChannels() const override { return activeIn; }
    int getOutputLatencyInSamples() override { return 41; }
    int getInputLatencyInSamples() override { return 29; }

    // One block: `signal` on the device's first physical input, silence on
    // the others. Returns the peak of each active output.
    std::vector<float> pump(const std::vector<float>& signal)
    {
        const int numIn = activeIn.countNumberOfSetBits(), numOut = activeOut.countNumberOfSetBits();
        juce::AudioBuffer<float> in(std::max(1, numIn), buffer), out(std::max(1, numOut), buffer);
        in.clear();
        out.clear();
        if (activeIn[0])
            for (int i = 0; i < buffer; ++i)
                in.setSample(0, i, signal[static_cast<std::size_t>(i) % signal.size()]);
        if (callback != nullptr)
            callback->audioDeviceIOCallbackWithContext(
                in.getArrayOfReadPointers(), numIn, out.getArrayOfWritePointers(), numOut, buffer, {});
        std::vector<float> peaks;
        for (int ch = 0; ch < numOut; ++ch)
            peaks.push_back(out.getMagnitude(ch, 0, buffer));
        return peaks;
    }

    int inputs, outputs;
    juce::BigInteger activeIn, activeOut;
    double rate = 48000.0;
    int buffer = 256;
    bool opened = false;
    juce::AudioIODeviceCallback* callback = nullptr;
};

struct FakeType final : juce::AudioIODeviceType
{
    explicit FakeType(const bool& interfaceConnected) : AudioIODeviceType("Fake"), connected(interfaceConnected) {}
    void scanForDevices() override {}
    juce::StringArray getDeviceNames(bool wantInputNames) const override
    {
        juce::StringArray names{wantInputNames ? "Laptop Microphone" : "Laptop Speakers"};
        if (connected)
            names.insert(0, "Interface");
        return names;
    }
    int getDefaultDeviceIndex(bool) const override { return 0; }
    int getIndexOfDevice(juce::AudioIODevice* d, bool asInput) const override
    {
        return d != nullptr ? getDeviceNames(asInput).indexOf(d->getName()) : -1;
    }
    bool hasSeparateInputsAndOutputs() const override { return true; }
    juce::AudioIODevice* createDevice(const juce::String& out, const juce::String& in) override
    {
        return new FakeDevice(out, in, in == "Interface" ? 4 : 1, out == "Interface" ? 4 : 2);
    }

    const bool& connected;
};

struct Bench
{
    explicit Bench(bool withInterface = true) : interfaceConnected(withInterface)
    {
        manager.addAudioDeviceType(std::make_unique<FakeType>(interfaceConnected));
        REQUIRE(manager.initialise(2, 2, nullptr, true).isEmpty());
    }
    FakeDevice& device() { return dynamic_cast<FakeDevice&>(*manager.getCurrentAudioDevice()); }
    std::string set(json change) { return audio.apply(change); }

    bool interfaceConnected;
    test::ScopedJuce juce;
    juce::AudioDeviceManager manager;
    juce::Value mute{true};
    int saves = 0;
    AudioSetup audio{manager, mute, [this] { ++saves; }};
};

std::vector<int> ints(const json& j) { return j.get<std::vector<int>>(); }

} // namespace

TEST_CASE("The audio settings report what the device is doing", "[audio]")
{
    Bench b;
    const auto s = b.audio.state();
    CHECK(s["types"] == json::array({"Fake"}));
    CHECK(s["type"] == "Fake");
    CHECK(s["inputs"] == json::array({"Interface", "Laptop Microphone"}));
    CHECK(s["outputs"] == json::array({"Interface", "Laptop Speakers"}));
    CHECK(s["input"] == "Interface");
    CHECK(s["output"] == "Interface");
    CHECK(s["running"] == true);
    CHECK(s["sampleRates"] == json::array({44100.0, 48000.0, 88200.0, 96000.0}));
    CHECK(s["bufferSizes"] == json::array({32, 64, 128, 256, 512, 1024}));
    CHECK(s["sampleRate"].get<double>() == b.device().getCurrentSampleRate());
    CHECK(s["bufferSize"].get<int>() == b.device().getCurrentBufferSizeSamples());
    CHECK(s["inputChannels"].size() == 4);
    CHECK(s["inputChannels"][1] == "Instrument 2");
    CHECK(s["outputChannels"][3] == "Line Out 4");
    CHECK(ints(s["inputActive"]) == std::vector<int>{0, 1});
    CHECK(ints(s["outputActive"]) == std::vector<int>{0, 1});
    // The driver's own figures, untouched.
    CHECK(s["inputLatency"] == 29);
    CHECK(s["outputLatency"] == 41);
    CHECK(s["bitDepth"] == 24);
    CHECK(s["muteInput"] == true);
    CHECK(s["error"] == "");
}

TEST_CASE("Every sample rate and buffer size the device offers can be chosen", "[audio]")
{
    Bench b;
    for (const double rate : b.device().getAvailableSampleRates())
        for (const int size : b.device().getAvailableBufferSizes())
        {
            REQUIRE(b.set({{"sampleRate", rate}}).empty());
            REQUIRE(b.set({{"bufferSize", size}}).empty());
            // The device itself, not what was asked for.
            CHECK(b.device().getCurrentSampleRate() == rate);
            CHECK(b.device().getCurrentBufferSizeSamples() == size);
            const auto s = b.audio.state();
            CHECK(s["sampleRate"].get<double>() == rate);
            CHECK(s["bufferSize"].get<int>() == size);
            CHECK(s["running"] == true);
        }
    CHECK(b.saves == 2 * 4 * 6);
}

TEST_CASE("Devices, and one or two of their channels, can be chosen", "[audio]")
{
    Bench b;
    // Inputs: any one, or a pair.
    REQUIRE(b.set({{"inputChannels", {2}}}).empty());
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{2});
    CHECK(b.device().getActiveInputChannels().toInteger() == 0b100);
    REQUIRE(b.set({{"inputChannels", {1, 3}}}).empty());
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{1, 3});
    // Outputs.
    REQUIRE(b.set({{"outputChannels", {2, 3}}}).empty());
    CHECK(ints(b.audio.state()["outputActive"]) == std::vector<int>{2, 3});
    CHECK(b.device().getActiveOutputChannels().toInteger() == 0b1100);
    // The other settings are kept.
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{1, 3});

    // Nonsense is refused and changes nothing.
    CHECK_FALSE(b.set({{"inputChannels", json::array()}}).empty());
    CHECK_FALSE(b.set({{"inputChannels", {0, 1, 2}}}).empty());
    CHECK_FALSE(b.set({{"inputChannels", {7}}}).empty());
    CHECK_FALSE(b.set({{"outputChannels", {-1}}}).empty());
    CHECK_FALSE(b.set({{"volume", 11}}).empty());
    CHECK(b.audio.state()["error"] != "");
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{1, 3});
    CHECK(ints(b.audio.state()["outputActive"]) == std::vector<int>{2, 3});

    // Another output device: its own channels.
    REQUIRE(b.set({{"output", "Laptop Speakers"}}).empty());
    auto s = b.audio.state();
    CHECK(s["output"] == "Laptop Speakers");
    CHECK(s["input"] == "Interface");
    CHECK(s["outputChannels"].size() == 2);
    CHECK(ints(s["outputActive"]) == std::vector<int>{0, 1});
    CHECK(s["error"] == "");

    // Another input device: its first input.
    REQUIRE(b.set({{"input", "Laptop Microphone"}}).empty());
    s = b.audio.state();
    CHECK(s["input"] == "Laptop Microphone");
    CHECK(s["inputChannels"].size() == 1);
    CHECK(ints(s["inputActive"]) == std::vector<int>{0});

    // No input at all, and back.
    REQUIRE(b.set({{"input", ""}}).empty());
    s = b.audio.state();
    CHECK(s["input"] == "");
    CHECK(s["inputActive"].empty());
    CHECK(s["running"] == true);
    REQUIRE(b.set({{"input", "Interface"}}).empty());
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{0});
    REQUIRE(b.set({{"output", "Interface"}}).empty());
    CHECK(b.audio.state()["outputChannels"].size() == 4);
}

TEST_CASE("Muting the input and the first run's defaults", "[audio]")
{
    Bench b;
    REQUIRE(b.set({{"muteInput", false}}).empty());
    CHECK(static_cast<bool>(b.mute.getValue()) == false);
    CHECK(b.audio.state()["muteInput"] == false);
    REQUIRE(b.set({{"muteInput", true}}).empty());
    CHECK(static_cast<bool>(b.mute.getValue()) == true);
    CHECK(b.saves == 2);

    // An interface: the first input alone, and it's live.
    b.audio.applyFirstRunDefaults();
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{0});
    CHECK(b.audio.state()["muteInput"] == false);

    // A laptop's microphone into its speakers would howl: that stays muted.
    Bench laptop(false);
    laptop.audio.applyFirstRunDefaults();
    CHECK(laptop.audio.state()["muteInput"] == true);

    // An interface plugged in later is pointed out, and heard once it's chosen.
    laptop.interfaceConnected = true;
    CHECK(laptop.audio.state()["unusedInterface"] == "Interface");
    REQUIRE(laptop.set({{"input", "Interface"}}).empty());
    CHECK(laptop.audio.state()["unusedInterface"] == "");
    CHECK(laptop.audio.state()["muteInput"] == false);
    // A mute the player chose stays.
    REQUIRE(laptop.set({{"muteInput", true}}).empty());
    REQUIRE(laptop.set({{"bufferSize", 128}}).empty());
    CHECK(laptop.audio.state()["muteInput"] == true);

    // With the microphone as the computer's default, a first run still finds the interface.
    Bench both;
    REQUIRE(both.set({{"input", "Laptop Microphone"}}).empty());
    REQUIRE(both.set({{"output", "Laptop Speakers"}}).empty());
    both.audio.applyFirstRunDefaults();
    CHECK(both.audio.state()["input"] == "Interface");
    CHECK(both.audio.state()["muteInput"] == false);

    CHECK(AudioSetup::wouldFeedBack("MacBook Pro Microphone", "MacBook Pro Speakers"));
    CHECK(AudioSetup::wouldFeedBack("Built-in Microphone", "Built-in Output"));
    CHECK_FALSE(AudioSetup::wouldFeedBack("USB Audio Interface", "USB Audio Interface"));
    CHECK_FALSE(AudioSetup::wouldFeedBack("USB Audio Interface", "MacBook Pro Speakers"));
    CHECK_FALSE(AudioSetup::wouldFeedBack("MacBook Pro Microphone", "External Headphones"));
}

TEST_CASE("MIDI inputs can be switched on and off", "[audio]")
{
    Bench b;
    for (const auto& d : juce::MidiInput::getAvailableDevices())
    {
        const auto id = d.identifier.toStdString();
        const auto isOn = [&] {
            for (const auto& m : b.audio.state()["midiInputs"])
                if (m["id"] == id)
                    return m["on"].get<bool>();
            return false;
        };
        REQUIRE(b.set({{"midiInput", {{"id", id}, {"on", true}}}}).empty());
        CHECK(isOn());
        CHECK(b.manager.isMidiInputDeviceEnabled(d.identifier));
        REQUIRE(b.set({{"midiInput", {{"id", id}, {"on", false}}}}).empty());
        CHECK_FALSE(isOn());
    }
    CHECK_FALSE(b.set({{"midiInput", {{"on", true}}}}).empty());
}

TEST_CASE("The rig plays through whatever the settings choose", "[audio]")
{
    // The whole path the app uses: device, player, processor. A guitar is on
    // the interface's first input.
    Bench b;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // nothing in the way: what goes in comes out
    juce::AudioProcessorPlayer player;
    player.setProcessor(&proc);
    b.manager.addAudioCallback(&player);

    const auto play = [&] {
        auto& device = b.device();
        std::vector<float> tone(static_cast<std::size_t>(device.getCurrentBufferSizeSamples()));
        double phase = 0.0;
        std::vector<float> peaks;
        for (int block = 0; block < 400; ++block)
        {
            for (auto& x : tone)
            {
                x = 0.5f * static_cast<float>(std::sin(phase));
                phase += 2.0 * std::numbers::pi * 440.0 / device.getCurrentSampleRate();
            }
            // The level over the last blocks: a small buffer is less than a cycle.
            const auto now = device.pump(tone);
            if (block < 300)
                continue;
            peaks.resize(now.size(), 0.0f);
            for (std::size_t ch = 0; ch < now.size(); ++ch)
                peaks[ch] = std::max(peaks[ch], now[ch]);
        }
        return peaks;
    };

    // One input: the guitar at full level on both sides.
    REQUIRE(b.set({{"inputChannels", {0}}}).empty());
    auto out = play();
    REQUIRE(out.size() == 2);
    CHECK(out[0] == Catch::Approx(0.5f).epsilon(0.01));
    CHECK(out[1] == Catch::Approx(0.5f).epsilon(0.01));
    CHECK(proc.getTotalNumInputChannels() == 1);

    // At every rate and buffer size the processor follows the device.
    for (const double rate : {44100.0, 96000.0})
        for (const int size : {32, 1024})
        {
            REQUIRE(b.set({{"sampleRate", rate}}).empty());
            REQUIRE(b.set({{"bufferSize", size}}).empty());
            out = play();
            CHECK(proc.getSampleRate() == rate);
            CHECK(proc.getBlockSize() == size);
            CHECK(out[0] == Catch::Approx(0.5f).epsilon(0.01));
            CHECK(out[1] == Catch::Approx(0.5f).epsilon(0.01));
        }

    // The other input has nothing plugged in.
    REQUIRE(b.set({{"inputChannels", {1}}}).empty());
    out = play();
    CHECK(out[0] == 0.0f);
    CHECK(out[1] == 0.0f);

    // A pair is a stereo source: the guitar stays on its own side.
    REQUIRE(b.set({{"inputChannels", {0, 1}}}).empty());
    out = play();
    CHECK(proc.getTotalNumInputChannels() == 2);
    CHECK(out[0] > 0.2f);

    // Other outputs, and a single one.
    REQUIRE(b.set({{"inputChannels", {0}}}).empty());
    REQUIRE(b.set({{"outputChannels", {2, 3}}}).empty());
    out = play();
    REQUIRE(out.size() == 2);
    CHECK(out[0] == Catch::Approx(0.5f).epsilon(0.01));
    REQUIRE(b.set({{"outputChannels", {1}}}).empty());
    out = play();
    REQUIRE(out.size() == 1);
    CHECK(out[0] == Catch::Approx(0.5f).epsilon(0.01));

    b.manager.removeAudioCallback(&player);
    player.setProcessor(nullptr);
}

TEST_CASE("The UI reaches the audio settings only in the standalone app", "[audio][ui]")
{
    Bench b;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    // A plugin: the host owns them.
    CHECK(ui.handle("getAudio", json::object())["ok"] == false);

    proc.core().attachAudioSetup(std::make_unique<AudioSetup>(b.manager, b.mute, [] {}));
    auto r = ui.handle("getAudio", json::object());
    REQUIRE(r["ok"] == true);
    CHECK(r["audio"]["output"] == "Interface");
    CHECK(r["audio"]["rigLatency"] == proc.getLatencySamples());

    r = ui.handle("setAudio", {{"bufferSize", 64}});
    REQUIRE(r["ok"] == true);
    CHECK(r["audio"]["bufferSize"] == 64);
    CHECK(b.device().getCurrentBufferSizeSamples() == 64);

    r = ui.handle("setAudio", {{"sampleRate", 12345.0}});
    // The device runs at a rate it has, and says which.
    CHECK(r["audio"]["sampleRate"].get<double>() == b.device().getCurrentSampleRate());
    CHECK(b.device().getAvailableSampleRates().contains(b.device().getCurrentSampleRate()));

    r = ui.handle("setAudio", {{"inputChannels", {9}}});
    CHECK(r["ok"] == false);
    CHECK(r["error"] != "");
    proc.core().attachAudioSetup(nullptr);
}

TEST_CASE("This machine's own output device takes each rate and buffer size", "[audio][hardware]")
{
    // The real driver, outputs only (no microphone is opened). Skipped where
    // there is no sound device, as on a build server.
    test::ScopedJuce juce;
    juce::AudioDeviceManager manager;
    if (manager.initialise(0, 2, nullptr, true).isNotEmpty() || manager.getCurrentAudioDevice() == nullptr)
        SKIP("No audio output device");
    juce::Value mute{false};
    AudioSetup audio(manager, mute, [] {});
    const auto before = audio.state();
    INFO(before.dump());
    REQUIRE(before["running"] == true);
    REQUIRE(before["sampleRates"].size() > 0);
    REQUIRE(before["bufferSizes"].size() > 0);
    CHECK(before["output"] != "");

    for (const auto& size : before["bufferSizes"])
    {
        REQUIRE(audio.apply({{"bufferSize", size}}).empty());
        CHECK(manager.getCurrentAudioDevice()->getCurrentBufferSizeSamples() == size.get<int>());
        CHECK(audio.state()["bufferSize"] == size);
    }
    for (const auto& rate : before["sampleRates"])
    {
        REQUIRE(audio.apply({{"sampleRate", rate}}).empty());
        CHECK(manager.getCurrentAudioDevice()->getCurrentSampleRate() == rate.get<double>());
        CHECK(audio.state()["sampleRate"] == rate);
    }
    // Every output device opens.
    for (const auto& name : before["outputs"])
    {
        const auto error = audio.apply({{"output", name}});
        INFO(name.get<std::string>() << ": " << error);
        CHECK(error.empty());
        CHECK(audio.state()["output"] == name);
        CHECK(audio.state()["running"] == true);
    }
    // As it was found.
    audio.apply({{"output", before["output"]}});
    audio.apply({{"sampleRate", before["sampleRate"]}});
    audio.apply({{"bufferSize", before["bufferSize"]}});
    CHECK(audio.state()["sampleRate"] == before["sampleRate"]);
}

TEST_CASE("A new driver also starts on its first input alone", "[audio]")
{
    // Switching driver reopens the device with JUCE's defaults (two inputs),
    // which would put a guitar on one of them 6 dB down again.
    Bench b;
    REQUIRE(ints(b.audio.state()["inputActive"]) == std::vector<int>{0, 1});
    REQUIRE(b.set({{"type", "Fake"}}).empty());
    CHECK(ints(b.audio.state()["inputActive"]) == std::vector<int>{0});
    CHECK(b.audio.state()["running"] == true);
}
