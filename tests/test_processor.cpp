#include "plugin/PluginProcessor.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;

TEST_CASE("Pass-through at unity gain is bit-exact", "[processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.setChain({}); // empty rig: stereo straight through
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
    proc.setChain({}); // pass-through, so only the output level acts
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
    REQUIRE(a.chain().size() == 2);
    a.chain()[1]->params().set("lowCut", 120.0f);
    a.chain()[0]->setBypassed(true);

    juce::MemoryBlock state;
    a.getStateInformation(state);

    OpenRigProcessor b;
    b.setChain({});
    b.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    REQUIRE(b.chain().size() == 2);
    CHECK(b.chain()[0]->typeId() == "amp.amberline");
    CHECK(b.chain()[0]->isBypassed());
    CHECK(b.chain()[1]->params().get(b.chain()[1]->params().indexOf("lowCut")) == Catch::Approx(120.0f));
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
    CHECK(proc.chain().size() == 2);
}
