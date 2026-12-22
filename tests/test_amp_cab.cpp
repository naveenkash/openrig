// M1: NAM capture slot and IR cabinet (F4-F7).
#include "app/UiController.h"
#include "dsp/NamModel.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "support/AllocationGuard.h"
#include "support/Realtime.h"
#include "support/RigFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <thread>

using namespace openrig;
using namespace openrig::test;

namespace {

std::shared_ptr<gear::IrCabBlock> addCab(OpenRigProcessor& proc)
{
    auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(proc.core().session().createBlock("ircab"));
    proc.core().session().setChain({cab});
    return cab;
}

// Feeds an impulse and returns the first n output samples (channel ch).
std::vector<float> impulseResponse(OpenRigProcessor& proc, test::TestHost& host, int n, int ch = 0)
{
    std::vector<float> out;
    bool first = true;
    while (static_cast<int>(out.size()) < n)
    {
        host.buffer.clear();
        if (first)
            for (int c = 0; c < host.buffer.getNumChannels(); ++c)
                host.buffer.setSample(c, 0, 1.0f);
        first = false;
        proc.processBlock(host.buffer, host.midi);
        for (int i = 0; i < host.maxBlock; ++i)
            out.push_back(host.buffer.getSample(ch, i));
    }
    out.resize(static_cast<std::size_t>(n));
    return out;
}

} // namespace

TEST_CASE("A unit impulse IR passes the signal unchanged", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto cab = addCab(proc);
    cab->loadIr(test::writeWav("delta.wav", deltaIr(1024, 0), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 1024; });
    REQUIRE(cab->status() == gear::LoadStatus::Ready);

    const auto out = impulseResponse(proc, host, 512);
    CHECK(out[0] == Catch::Approx(1.0f).margin(1e-3));
    for (std::size_t i = 1; i < out.size(); ++i)
        REQUIRE(std::abs(out[i]) < 1e-3f);
}

TEST_CASE("Cab polarity, delay and volume", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto cab = addCab(proc);
    cab->loadIr(test::writeWav("delta3.wav", deltaIr(512, 3, 0.25f), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 512; });

    auto out = impulseResponse(proc, host, 1024);
    CHECK(out[3] == Catch::Approx(1.0f).margin(1e-3)); // a flat IR is unity gain

    cab->params().set("polarity", 1.0f);
    cab->params().set("delay", 10.0f); // 480 samples
    cab->params().set("volume", -6.0f);
    settle(proc, host, [] { return true; });
    out = impulseResponse(proc, host, 1024);
    CHECK(out[483] == Catch::Approx(-0.5012f).margin(2e-3));
    CHECK(std::abs(out[3]) < 1e-3f);
}

TEST_CASE("Cab low cut and high cut filter the signal", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto cab = addCab(proc);
    cab->loadIr(test::writeWav("delta-f.wav", deltaIr(256, 0), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 256; });

    CHECK(sineGainDb(proc, host, 1000.0) == Catch::Approx(0.0).margin(0.2));
    cab->params().set("lowCut", 300.0f);
    CHECK(sineGainDb(proc, host, 50.0) < -20.0f);
    CHECK(sineGainDb(proc, host, 3000.0) == Catch::Approx(0.0).margin(0.5));
    cab->params().set("lowCut", 20.0f);
    cab->params().set("highCut", 2000.0f);
    CHECK(sineGainDb(proc, host, 12000.0) < -20.0f);
    CHECK(sineGainDb(proc, host, 200.0) == Catch::Approx(0.0).margin(0.5));
    cab->params().set("highCut", 20000.0f);
    cab->params().set("tilt", 6.0f);
    CHECK(sineGainDb(proc, host, 8000.0) > 2.0f);
    CHECK(sineGainDb(proc, host, 60.0) < -2.0f);
}

TEST_CASE("Cab off is bit-exact dry", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256, 1, 2);
    auto cab = addCab(proc);
    cab->loadIr(test::writeWav("delta-off.wav", deltaIr(256, 5, 0.3f), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 256; });
    cab->params().set("on", 0.0f);
    settle(proc, host, [] { return true; });

    host.fillNoise(256, 0.5f);
    juce::AudioBuffer<float> original;
    original.makeCopyOf(host.buffer);
    proc.processBlock(host.buffer, host.midi);
    for (int i = 0; i < 256; ++i)
    {
        REQUIRE(host.buffer.getSample(0, i) == original.getSample(0, i));
        REQUIRE(host.buffer.getSample(1, i) == original.getSample(0, i));
    }
}

TEST_CASE("Stereo IRs give a stereo cab", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto cab = addCab(proc);
    juce::AudioBuffer<float> ir(2, 256);
    ir.clear();
    ir.setSample(0, 0, 1.0f);
    ir.setSample(1, 10, 1.0f);
    cab->loadIr(test::writeWav("stereo.wav", ir, 48000.0));
    // A stereo IR runs in two convolvers that each take it in their own time. The length alone is read from the
    // left one, so it can be right while the right channel is still on its way: wait for the block to say both are.
    settle(proc, host, [&] { return cab->isSettled() && cab->activeIrLength() == 256 && cab->isStereoIr(); });
    INFO("status " << static_cast<int>(cab->status()) << ", settled " << cab->isSettled() << ", active length "
                   << cab->activeIrLength() << ", loaded length " << cab->loadedIrLength());
    REQUIRE(cab->isStereoIr());
    REQUIRE(cab->isSettled());

    const auto left = impulseResponse(proc, host, 64, 0);
    settle(proc, host, [] { return true; });
    const auto right = impulseResponse(proc, host, 64, 1);
    CHECK(left[0] == Catch::Approx(1.0f).margin(1e-3));
    CHECK(right[10] == Catch::Approx(1.0f).margin(1e-3));
    CHECK(std::abs(right[0]) < 1e-3f);
}

// A load can outlive its block (a preset change while a cab is loading).
// It must only touch what it keeps alive; ASan builds catch the rest.
TEST_CASE("A cab removed while its IR loads is safe", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    juce::AudioBuffer<float> ir(2, 24000);
    for (int i = 0; i < ir.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            ir.setSample(ch, i,
                         std::exp(-static_cast<float>(i) / 3000.0f) * std::sin(static_cast<float>(i * (ch + 1))));
    {
        std::vector<std::shared_ptr<gear::IrCabBlock>> cabs;
        for (int i = 0; i < 6; ++i)
        {
            cabs.push_back(std::dynamic_pointer_cast<gear::IrCabBlock>(proc.core().session().createBlock("ircab")));
            cabs.back()->loadIr(ir, 48000.0, "doomed");
        }
    } // destroyed with their loads still queued behind the first
    proc.core().session().waitForLoads();
    proc.core().service();

    auto cab = addCab(proc);
    cab->loadIr(ir, 48000.0, "kept");
    settle(proc, host, [&] { return cab->activeIrLength() == 24000; });
    CHECK(cab->isStereoIr());
    CHECK(host.runNoise(256, 20) == 0);
}

TEST_CASE("IRs are resampled to the host rate and trimmed to 500 ms", "[cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(96000.0, 512);
    auto cab = addCab(proc);
    juce::AudioBuffer<float> longIr(1, 44100); // 1 s at 44.1 kHz
    longIr.clear();
    for (int i = 0; i < 44100; ++i)
        longIr.setSample(0, i, std::exp(-static_cast<float>(i) / 2000.0f) * ((i % 2) != 0 ? 0.5f : -0.5f));
    cab->loadIr(test::writeWav("long.wav", longIr, 44100.0));
    proc.core().session().waitForLoads();
    CHECK(cab->loadedIrLength() == 22050);
    settle(proc, host, [&] { return cab->activeIrLength() == 48000; });
    CHECK(cab->activeIrLength() == 48000); // 500 ms at 96 kHz
    CHECK(host.runNoise(512, 20) == 0);
}

TEST_CASE("Cab size stretches the IR off the audio thread", "[cab]")
{
    juce::AudioBuffer<float> ir(1, 1000);
    for (int i = 0; i < 1000; ++i)
        ir.setSample(0, i, std::sin(static_cast<float>(i) * 0.3f) * std::exp(-static_cast<float>(i) / 200.0f));
    auto bigger = gear::IrCabBlock::stretch(ir, 1.5, 48000.0);
    CHECK(bigger.getNumSamples() == 1500);

    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto cab = addCab(proc);
    cab->loadIr(ir, 48000.0, "test");
    settle(proc, host, [&] { return cab->activeIrLength() == 1000; });
    cab->params().set("size", 150.0f);
    proc.core().service();
    CHECK(host.runNoise(256, 50) == 0);
    settle(proc, host, [&] { return cab->activeIrLength() == 1500; });
    CHECK(cab->activeIrLength() == 1500);
}

TEST_CASE("Amp into cab runs at every supported rate and block size", "[nam][cab][realtime]")
{
    test::ScopedJuce juce;
    for (double sr : {44100.0, 48000.0, 96000.0})
        for (int block : {16, 128, 1024})
        {
            OpenRigProcessor proc;
            auto& session = proc.core().session();
            auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(session.createBlock("nam"));
            auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(session.createBlock("ircab"));
            session.setChain({amp, cab});
            test::TestHost host(proc);
            host.prepare(sr, block);
            amp->loadModel(test::exampleModel("wavenet.nam"));
            juce::AudioBuffer<float> ir(1, 2048);
            for (int i = 0; i < 2048; ++i)
                ir.setSample(0, i, std::exp(-static_cast<float>(i) / 300.0f) * std::cos(static_cast<float>(i) * 0.2f));
            cab->loadIr(ir, 48000.0, "test");
            settle(proc, host, [&] { return amp->isSettled() && cab->activeIrLength() > 1000; });
            CHECK(host.runNoise(block, 30) == 0);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < block; ++i)
                    REQUIRE(std::isfinite(host.buffer.getSample(ch, i)));
            CHECK(proc.getLatencySamples() == amp->latencySamples());
        }
}

TEST_CASE("A cab room reports a level for each mic and the room", "[cab][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    auto cab = proc.core().session().rig().zone("b0.cab").front();
    const auto key = std::to_string(cab->nodeId);
    const auto room = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(cab);
    REQUIRE(room != nullptr);
    const auto levels = [&] {
        // Until the cab plays what was just asked for and the meters measure
        // it. A count of blocks isn't that: on a slow machine the convolvers
        // were still on the response before, and the old levels were read.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        bool ready = false;
        while (!ready && std::chrono::steady_clock::now() < deadline)
        {
            proc.core().service();
            proc.core().session().waitForLoads();
            host.runNoise(256, 8);
            ui.poll(); // keeps the meters measuring
            ready = room->metersSettled();
        }
        REQUIRE(ready);
        host.runNoise(256, 60); // the new response's fade-in, and the meters' own
        ui.poll();              // clear what was held
        host.runNoise(256, 20);
        const auto events = ui.poll();
        for (const auto& e : events)
            if (e.name == "meters")
                return e.payload["cabs"][key].get<std::array<float, 3>>();
        return std::array<float, 3>{-1.0f, -1.0f, -1.0f};
    };

    // By default only mic 1 is up: it carries the cab's whole output.
    auto l = levels();
    CHECK(l[0] > 0.01f);
    CHECK(l[1] == 0.0f);
    CHECK(l[2] == 0.0f);

    // Mic 2 and the room come up beside it, each with a level of its own.
    cab->params().set("mic2.mute", 0.0f);
    cab->params().set("mic2.level", cab->params().get(cab->params().indexOf("mic1.level")));
    cab->params().set("room.mute", 0.0f);
    l = levels();
    CHECK(l[0] > 0.01f);
    CHECK(l[1] > 0.01f);
    CHECK(l[2] > 0.0f);
    CHECK(l[2] < l[0]);

    // Solo and mute show.
    cab->params().set("room.solo", 1.0f);
    l = levels();
    CHECK(l[0] == 0.0f);
    CHECK(l[2] > 0.01f);
    cab->params().set("room.solo", 0.0f);
    cab->params().set("mic1.mute", 1.0f);
    l = levels();
    CHECK(l[0] == 0.0f);
    CHECK(l[1] > 0.01f);

    // A bypassed cab is dark, and metering never allocates.
    cab->setBypassed(true);
    l = levels();
    CHECK(l[1] == 0.0f);
    cab->setBypassed(false);
    CHECK(host.runNoise(256, 20) == 0);
}

TEST_CASE("The cab room's meters measure each channel's own signal", "[cab][cabroom]")
{
    // The cab plays its two mics and the room as one impulse response. Each
    // meter must still read that channel alone: what the cab's output
    // would be with the other two muted.
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    auto cab = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(session.createBlock("cab.vintage412"));
    REQUIRE(cab != nullptr);
    session.setChain({cab});
    test::TestHost host(proc);
    constexpr int block = 256;
    host.prepare(48000.0, block);
    auto& p = cab->params();
    const auto set = [&](const char* id, float v) { REQUIRE(p.set(id, v)); };
    std::size_t allocs = 0;
    float heard = 0.0f;

    const auto silence = [&](int blocks) {
        for (int b = 0; b < blocks; ++b)
        {
            host.buffer.clear();
            proc.processBlock(host.buffer, host.midi);
            cab->takeChannelPeaks(); // an open editor keeps reading them
        }
    };
    // The same second of noise every time, from silence, once the cab
    // plays what it was last set to.
    const auto measure = [&] {
        for (int i = 0; i < 60; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            proc.core().service();
            session.waitForLoads();
            silence(4);
        }
        for (int i = 0; i < 2000 && !cab->isSettled(); ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
            silence(4);
        }
        REQUIRE(cab->isSettled());
        std::this_thread::sleep_for(std::chrono::milliseconds(100)); // the meters' own convolvers
        silence(800);                                                // crossfades, and the longest room's tail
        cab->takeChannelPeaks();
        juce::Random random(1234);
        heard = 0.0f;
        for (int b = 0; b < 190; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                const float x = random.nextFloat() * 0.5f - 0.25f;
                host.buffer.setSample(0, i, x);
                host.buffer.setSample(1, i, x);
            }
            test::AllocationGuard guard;
            test::processRealtime(proc, host.buffer, host.midi);
            allocs += guard.allocations();
            heard = std::max(heard, host.buffer.getMagnitude(0, block));
        }
        return cab->takeChannelPeaks();
    };

    // Everything that shapes the cab's output is in play.
    set("highCut", 5000.0f);
    set("lowCut", 120.0f);
    set("tilt", 3.0f);
    set("volume", -6.0f);
    set("mic1.pan", -50.0f);
    set("mic2.mute", 0.0f);
    set("mic2.invert", 1.0f);
    set("mic2.level", -4.0f);
    set("mic2.pan", 30.0f);
    set("room.mute", 0.0f);
    set("room.level", -3.0f);
    set("room.width", 150.0f);
    set("room.predelay", 10.0f);
    const auto all = measure();
    REQUIRE(all[0] > 0.01f);
    REQUIRE(all[1] > 0.01f);
    REQUIRE(all[2] > 0.01f);
    // Three different signals, not one split three ways.
    CHECK(std::abs(all[0] / all[1] - std::pow(10.0f, 4.0f / 20.0f)) > 0.02f);

    set("mic2.mute", 1.0f);
    set("room.mute", 1.0f);
    const auto mic1 = measure();
    CHECK(mic1[0] == Catch::Approx(all[0]).epsilon(0.002));
    CHECK(mic1[1] == 0.0f);
    CHECK(mic1[2] == 0.0f);

    set("mic1.mute", 1.0f);
    set("mic2.mute", 0.0f);
    const auto mic2 = measure();
    CHECK(mic2[1] == Catch::Approx(all[1]).epsilon(0.002));

    set("mic2.mute", 1.0f);
    set("room.mute", 0.0f);
    const auto room = measure();
    CHECK(room[2] == Catch::Approx(all[2]).epsilon(0.002));
    CHECK(room[0] == 0.0f);

    // With Size off its centre the cab's response is stretched, and the
    // channels with it. Two mics in the same spot are each half the output.
    set("room.mute", 1.0f);
    set("size", 125.0f);
    for (const char* id : {"model", "cone", "x", "y", "distance", "level", "pan"})
        set((std::string("mic2.") + id).c_str(), p.get(p.indexOf(std::string("mic1.") + id)));
    set("mic1.pan", 0.0f);
    set("mic2.pan", 0.0f);
    set("mic2.invert", 0.0f);
    set("mic1.mute", 0.0f);
    set("mic2.mute", 0.0f);
    const auto twins = measure();
    const float both = heard;
    CHECK(twins[0] == Catch::Approx(twins[1]).epsilon(0.0005));
    set("mic2.mute", 1.0f);
    const auto one = measure();
    CHECK(one[0] == Catch::Approx(heard).epsilon(0.0005)); // one channel on: the meter is the output
    // (The pair as a whole is levelled again after stretching, so half of
    // the pair's output, not this mic alone at this size.)
    CHECK(twins[0] == Catch::Approx(both * 0.5f).epsilon(0.002));

    CHECK(allocs == 0);
}
