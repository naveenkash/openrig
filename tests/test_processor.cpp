#include "plugin/PluginProcessor.h"
#include "support/TestHost.h"

#include <atomic>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <chrono>
#include <cmath>
#include <thread>

using namespace openrig;

TEST_CASE("Pass-through at unity gain is bit-exact", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // empty rig: stereo straight through
    test::TestHost host(proc);
    host.prepare(48000.0, 512);

    host.fillNoise(512, 0.5f);
    juce::AudioBuffer<float> original;
    original.makeCopyOf(host.buffer);
    proc.processBlock(host.buffer, host.midi);

    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 512; ++i)
            REQUIRE(host.buffer.getSample(ch, i) == original.getSample(ch, i));
}

TEST_CASE("Mono input is copied to both outputs", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256, 1, 2);
    REQUIRE(proc.getTotalNumInputChannels() == 1);
    REQUIRE(proc.getTotalNumOutputChannels() == 2);

    for (int i = 0; i < 256; ++i)
    {
        host.buffer.setSample(0, i, 0.1f * static_cast<float>(i % 7));
        host.buffer.setSample(1, i, 9.0f); // garbage the host left in the unused channel
    }
    proc.processBlock(host.buffer, host.midi);
    for (int i = 0; i < 256; ++i)
        REQUIRE(host.buffer.getSample(1, i) == host.buffer.getSample(0, i));
}

TEST_CASE("Output level is applied after smoothing", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // pass-through, so only the output level acts
    auto* out = proc.getParameters().getParameter("global.outputLevel");
    out->setValueNotifyingHost(out->convertTo0to1(-6.0f));

    test::TestHost host(proc);
    host.prepare(48000.0, 4800);
    for (int ch = 0; ch < 2; ++ch)
        juce::FloatVectorOperations::fill(host.buffer.getWritePointer(ch), 1.0f, 4800);
    proc.processBlock(host.buffer, host.midi);

    const float expected = juce::Decibels::decibelsToGain(-6.0f);
    CHECK(host.buffer.getSample(0, 4799) == Catch::Approx(expected).margin(1e-4));
}

TEST_CASE("Every parameter at its extremes gives finite output", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);

    for (float value : {0.0f, 1.0f, 0.0f, 0.5f, 1.0f})
    {
        for (auto* p : proc.getParameters().processor.getParameters())
            p->setValueNotifyingHost(value);
        for (int b = 0; b < 8; ++b)
        {
            host.fillNoise(256, 1.0f);
            proc.processBlock(host.buffer, host.midi);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    REQUIRE(std::isfinite(host.buffer.getSample(ch, i)));
        }
    }
}

TEST_CASE("Unsupported bus layouts are rejected", "[processor]")
{
    OpenRigProcessor proc;
    juce::AudioProcessor::BusesLayout stereoToMono;
    stereoToMono.inputBuses.add(juce::AudioChannelSet::stereo());
    stereoToMono.outputBuses.add(juce::AudioChannelSet::mono());
    CHECK_FALSE(proc.checkBusesLayoutSupported(stereoToMono));

    juce::AudioProcessor::BusesLayout surround;
    surround.inputBuses.add(juce::AudioChannelSet::create5point1());
    surround.outputBuses.add(juce::AudioChannelSet::create5point1());
    CHECK_FALSE(proc.checkBusesLayoutSupported(surround));
}

TEST_CASE("State round-trips through the host", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor a;
    auto* trim = a.getParameters().getParameter("global.inputTrim");
    trim->setValueNotifyingHost(trim->convertTo0to1(7.5f));

    juce::MemoryBlock state;
    a.getStateInformation(state);

    OpenRigProcessor b;
    b.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(b.getParameters().getRawParameterValue("global.inputTrim")->load() == Catch::Approx(7.5f));
}

TEST_CASE("The rig and block settings survive a state round-trip", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor a;
    auto& session = a.core().session();
    REQUIRE(session.chain().size() == 2);
    session.chain()[1]->params().set("lowCut", 120.0f);
    session.chain()[0]->setBypassed(true);

    juce::MemoryBlock state;
    a.getStateInformation(state);

    OpenRigProcessor b;
    auto& bSession = b.core().session();
    bSession.setChain({});
    b.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(bSession.chain().size() == 2);
    CHECK(bSession.chain()[0]->typeId() == "amp.amberline");
    CHECK(bSession.chain()[0]->isBypassed());
    CHECK(bSession.chain()[1]->params().get(bSession.chain()[1]->params().indexOf("lowCut")) == Catch::Approx(120.0f));
}

TEST_CASE("Random state data is rejected without crashing", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    std::mt19937 rng(7);
    for (int round = 0; round < 50; ++round)
    {
        std::vector<char> junk(static_cast<std::size_t>(rng() % 4096));
        for (auto& c : junk)
            c = static_cast<char>(rng());
        proc.setStateInformation(junk.data(), static_cast<int>(junk.size()));
    }
    CHECK(proc.core().session().chain().size() == 2);
}

namespace {
// Notes how often it is prepared; otherwise passes the signal through.
struct PrepareCounter final : engine::Block
{
    PrepareCounter() : Block("test.counter", {}) {}
    void prepare(const engine::PrepareSpec& s) override
    {
        ++prepared;
        spec = s;
    }
    void reset() noexcept override {}
    void process(float* const*, int, int) noexcept override {}
    int prepared = 0;
    engine::PrepareSpec spec;
};
} // namespace

TEST_CASE("Changing the rig leaves the gear that is playing alone", "[processor][swap]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 128);

    // prepare() frees and rebuilds what process() is reading, so a block
    // the audio thread may be in must not be prepared again.
    auto kept = std::make_shared<PrepareCounter>();
    session.setChain({kept});
    CHECK(kept->prepared == 1);
    host.runNoise(128, 8);
    auto added = std::make_shared<PrepareCounter>();
    REQUIRE(session.rig().insert("pre", -1, added));
    session.rigChanged();
    CHECK(kept->prepared == 1);
    CHECK(added->prepared == 1);
    // Two changes before the audio thread takes either.
    session.rigChanged();
    session.rigChanged();
    CHECK(kept->prepared == 1);
    CHECK(added->prepared == 1);
    host.runNoise(128, 8);

    // A new rate or block size does prepare everything, new gear included.
    host.prepare(96000.0, 256);
    CHECK(kept->prepared == 2);
    CHECK(added->spec == engine::PrepareSpec{96000.0, 256});
    auto late = std::make_shared<PrepareCounter>();
    REQUIRE(session.rig().insert("pre", -1, late));
    session.rigChanged();
    CHECK(late->spec == engine::PrepareSpec{96000.0, 256});
    CHECK(kept->prepared == 2);
}

TEST_CASE("Gear can be added and removed while a rig plays", "[processor][swap][stress]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 128);
    std::string error;
    REQUIRE(session.loadPreset("factory/amber-crunch", error));
    REQUIRE_FALSE(session.rig().zone("b0.amp").empty());
    REQUIRE_FALSE(session.rig().zone("b0.cab").empty());

    std::atomic<bool> stop{false}, finite{true};
    std::atomic<float> loudest{0.0f};
    std::thread audio([&] {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        juce::Random random(7);
        while (!stop.load())
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 128; ++i)
                    buffer.setSample(ch, i, (random.nextFloat() - 0.5f) * 0.2f);
            test::processRealtime(proc, buffer, midi);
            const float peak = buffer.getMagnitude(0, 128);
            if (!std::isfinite(peak))
                finite = false;
            loudest = std::max(loudest.load(), peak);
        }
    });
    // The amp's and the cab's files load in the background, and the rig is
    // silent until they have.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    while (loudest.load() <= 0.001f && std::chrono::steady_clock::now() < deadline)
    {
        proc.core().service();
        juce::Thread::sleep(2);
    }
    const bool started = loudest.exchange(0.0f) > 0.001f;
    // The amp and the cab stay; a pedal comes and goes in front of them.
    for (int round = 0; round < 150; ++round)
    {
        auto pedal = std::make_shared<PrepareCounter>();
        const bool in = session.rig().insert("pre", -1, pedal);
        session.rigChanged();
        juce::Thread::sleep(2);
        if (in)
            session.rig().remove(pedal->nodeId);
        session.rigChanged();
        juce::Thread::sleep(2);
    }
    stop = true;
    audio.join();
    CHECK(finite.load());
    CHECK(started);
    CHECK(loudest.load() > 0.001f); // it went on playing through the changes
}
