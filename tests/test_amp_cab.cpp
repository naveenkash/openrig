// M1: NAM capture slot and IR cabinet (F4-F7).
#include "app/UiController.h"
#include "dsp/NamModel.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "support/AllocationGuard.h"
#include "support/Realtime.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <thread>

using namespace openrig;

namespace {

// Processes silence until the background work is done and every crossfade
// has finished, so a test can measure the steady state.
template <typename Ready> void settle(OpenRigProcessor& proc, test::TestHost& host, Ready&& ready)
{
    for (int attempt = 0; attempt < 400; ++attempt)
    {
        proc.waitForLoads();
        host.buffer.clear();
        proc.processBlock(host.buffer, host.midi);
        proc.serviceMessageThread();
        if (ready())
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    // Run out any crossfade (50 ms) still in progress.
    const int blocks = static_cast<int>(0.2 * proc.getSampleRate() / host.maxBlock) + 1;
    for (int b = 0; b < blocks; ++b)
    {
        host.buffer.clear();
        proc.processBlock(host.buffer, host.midi);
    }
}

std::shared_ptr<gear::NamAmpBlock> addAmp(OpenRigProcessor& proc)
{
    auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(proc.createBlock("nam"));
    proc.setChain({amp});
    return amp;
}

std::shared_ptr<gear::IrCabBlock> addCab(OpenRigProcessor& proc)
{
    auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(proc.createBlock("ircab"));
    proc.setChain({cab});
    return cab;
}

juce::AudioBuffer<float> deltaIr(int length, int at, float value = 1.0f)
{
    juce::AudioBuffer<float> ir(1, length);
    ir.clear();
    ir.setSample(0, at, value);
    return ir;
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

float sineGainDb(OpenRigProcessor& proc, test::TestHost& host, double freq)
{
    double phase = 0.0;
    const double sr = proc.getSampleRate();
    // Warm up for 100 ms, then measure 100 ms.
    const int blocks = static_cast<int>(0.1 * sr / host.maxBlock) + 1;
    for (int b = 0; b < blocks; ++b)
    {
        test::fillSine(host.buffer, host.maxBlock, freq, sr, 0.5f, phase);
        proc.processBlock(host.buffer, host.midi);
    }
    double sum = 0.0;
    int count = 0;
    for (int b = 0; b < blocks; ++b)
    {
        test::fillSine(host.buffer, host.maxBlock, freq, sr, 0.5f, phase);
        proc.processBlock(host.buffer, host.midi);
        for (int i = 0; i < host.maxBlock; ++i)
        {
            const double v = host.buffer.getSample(0, i);
            sum += v * v;
            ++count;
        }
    }
    const double outRms = std::sqrt(sum / count);
    return static_cast<float>(20.0 * std::log10(outRms / (0.5 / std::sqrt(2.0))));
}

} // namespace

TEST_CASE("NAM captures load with their metadata", "[nam]")
{
    auto model = dsp::NamModel::load(test::exampleModel("wavenet.nam").getFullPathName().toStdString());
    REQUIRE(model != nullptr);
    CHECK(model->info().name == "Test Model");
    CHECK(model->info().architecture == "WaveNet");
    CHECK(model->info().expectedSampleRate == 48000.0);
    CHECK(model->info().hasLoudness);

    model->prepare(48000.0, 256);
    CHECK_FALSE(model->isResampling());
    CHECK(model->latencySamples() == 0);

    std::vector<float> buf(256);
    for (int i = 0; i < 256; ++i)
        buf[static_cast<std::size_t>(i)] = 0.3f * std::sin(static_cast<float>(i) * 0.05f);
    test::AllocationGuard guard;
    model->process(buf.data(), buf.data(), 256);
    CHECK(guard.allocations() == 0);
    for (float v : buf)
        REQUIRE(std::isfinite(v));
    CHECK(test::rms(buf.data(), 256) > 1.0e-4f);
}

TEST_CASE("Invalid capture files fail with a message", "[nam]")
{
    CHECK_THROWS(dsp::NamModel::load("/nonexistent/file.nam"));
    auto junk = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("openrig-junk.nam");
    junk.replaceWithText("not a model");
    CHECK_THROWS(dsp::NamModel::load(junk.getFullPathName().toStdString()));
}

TEST_CASE("NAM captures run at other sample rates through the resampler", "[nam]")
{
    for (double sr : {44100.0, 88200.0, 96000.0, 192000.0})
    {
        auto model = dsp::NamModel::load(test::exampleModel("wavenet.nam").getFullPathName().toStdString());
        model->prepare(sr, 512);
        REQUIRE(model->isResampling());
        CHECK(model->latencySamples() > 0);
        double phase = 0.0;
        juce::AudioBuffer<float> b(1, 512);
        float energy = 0.0f;
        for (int block = 0; block < 20; ++block)
        {
            test::fillSine(b, 512, 220.0, sr, 0.3f, phase);
            test::AllocationGuard guard;
            model->process(b.getReadPointer(0), b.getWritePointer(0), 512);
            REQUIRE(guard.allocations() == 0);
            for (int i = 0; i < 512; ++i)
                REQUIRE(std::isfinite(b.getSample(0, i)));
            energy += test::rms(b.getReadPointer(0), 512);
        }
        CHECK(energy > 1.0e-3f);
    }
}

TEST_CASE("Amp block loads in the background and runs without allocating", "[nam][realtime]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 128);
    auto amp = addAmp(proc);

    amp->loadModel(test::exampleModel("wavenet.nam"));
    // The audio thread keeps running while the model loads and crossfades.
    CHECK(host.runNoise(128, 200) == 0);
    settle(proc, host, [&] { return amp->isSettled(); });
    REQUIRE(amp->status() == gear::LoadStatus::Ready);
    REQUIRE(amp->modelInfo().has_value());
    CHECK(amp->modelInfo()->name == "Test Model");
    CHECK(host.runNoise(128, 50) == 0);

    // Swapping to another capture also stays allocation-free on the audio thread.
    amp->loadModel(test::exampleModel("lstm.nam"));
    CHECK(host.runNoise(128, 200) == 0);
    settle(proc, host, [&] { return amp->isSettled(); });
    CHECK(amp->modelInfo()->name == "Test LSTM");
}

TEST_CASE("Model swaps crossfade without clicks", "[nam]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 64);
    auto amp = addAmp(proc);
    amp->params().set("normalise", 0.0f);
    amp->loadModel(test::exampleModel("wavenet.nam"));
    settle(proc, host, [&] { return amp->isSettled(); });

    // The largest sample-to-sample step on a steady low sine, before and
    // during a swap. A click shows up as a step far above the steady one.
    double phase = 0.0;
    float last = 0.0f;
    auto maxStep = [&](int blocks) {
        float m = 0.0f;
        for (int b = 0; b < blocks; ++b)
        {
            test::fillSine(host.buffer, 64, 110.0, 48000.0, 0.3f, phase);
            proc.processBlock(host.buffer, host.midi);
            for (int i = 0; i < 64; ++i)
            {
                const float v = host.buffer.getSample(0, i);
                m = std::max(m, std::abs(v - last));
                last = v;
            }
        }
        return m;
    };
    maxStep(200);
    const float steady = maxStep(200);
    REQUIRE(steady > 0.0f);

    amp->loadModel(test::exampleModel("wavenet.nam"));
    proc.waitForLoads();
    const float during = maxStep(200);
    CHECK(during <= steady * 1.5f + 1.0e-4f);

    amp->clearModel(); // fades to the dry signal
    const float toDry = maxStep(200);
    CHECK(toDry <=
          std::max(steady, 2.0f * static_cast<float>(std::numbers::pi) * 110.0f / 48000.0f * 0.3f) * 2.0f + 1.0e-3f);
}

TEST_CASE("Loudness normalisation brings captures to the target level", "[nam]")
{
    auto model = dsp::NamModel::load(test::exampleModel("wavenet.nam").getFullPathName().toStdString());
    REQUIRE(model->info().hasLoudness);
    const float expected = static_cast<float>(gear::NamAmpBlock::loudnessTargetDb - model->info().loudnessDb);

    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto amp = addAmp(proc);
    amp->loadModel(test::exampleModel("wavenet.nam"));
    settle(proc, host, [&] { return amp->isSettled(); });

    amp->params().set("normalise", 0.0f);
    const float raw = sineGainDb(proc, host, 440.0);
    amp->params().set("normalise", 1.0f);
    const float normalised = sineGainDb(proc, host, 440.0);
    CHECK(normalised - raw == Catch::Approx(expected).margin(0.1));
}

TEST_CASE("Failed loads report an error and keep the current model", "[nam]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    auto amp = addAmp(proc);
    amp->loadModel(test::exampleModel("wavenet.nam"));
    settle(proc, host, [&] { return amp->isSettled(); });

    amp->loadModel(juce::File("/nonexistent/missing.nam"));
    proc.waitForLoads();
    CHECK(amp->status() == gear::LoadStatus::Failed);
    CHECK_FALSE(amp->errorMessage().empty());
    CHECK(host.runNoise(256, 10) == 0);
}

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
            cabs.push_back(std::dynamic_pointer_cast<gear::IrCabBlock>(proc.createBlock("ircab")));
            cabs.back()->loadIr(ir, 48000.0, "doomed");
        }
    } // destroyed with their loads still queued behind the first
    proc.waitForLoads();
    proc.serviceMessageThread();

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
    proc.waitForLoads();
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
    proc.serviceMessageThread();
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
            auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(proc.createBlock("nam"));
            auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(proc.createBlock("ircab"));
            proc.setChain({amp, cab});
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

TEST_CASE("DI auto-align measures how far the amp path lags", "[di][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc);
    ui.handle("getState", nlohmann::json::object());

    // An amp path that is nothing but a known delay: no amp and a cab IR
    // that is one sample, 96 samples (2 ms) late.
    REQUIRE(ui.handle("removeGear", {{"node", proc.rig().zone("b0.amp").front()->nodeId}})["ok"] == true);
    const int cabId = proc.rig().zone("b0.cab").front()->nodeId;
    const int irId = ui.handle("replaceGear", {{"node", cabId}, {"type", "ircab"}})["node"].get<int>();
    auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(proc.rig().find(irId));
    REQUIRE(cab != nullptr);
    cab->loadIr(test::writeWav("late96.wav", deltaIr(512, 96), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 512; });

    auto& mixer = proc.rig().mixer()->params();
    REQUIRE(mixer.get(mixer.indexOf("di.delay")) == 0.0f);
    const auto result = ui.handle("diAutoAlign", nlohmann::json::object());
    REQUIRE(result["ok"] == true);
    CHECK(result["delay"].get<double>() == Catch::Approx(2.0).margin(0.02));
    CHECK(mixer.get(mixer.indexOf("di.delay")) == Catch::Approx(2.0f).margin(0.02f));
    // The player's own mixer settings are as they were, and it's one undo.
    CHECK(mixer.get(mixer.indexOf("di.mute")) == 1.0f);
    REQUIRE(proc.undo());
    CHECK(proc.rig().mixer()->params().get(mixer.indexOf("di.delay")) == 0.0f);

    // With the real amp and cab models there's still an answer in range.
    REQUIRE(ui.handle("addGear", {{"zone", "b0.amp"}, {"type", "amp.amberline"}})["ok"] == true);
    REQUIRE(proc.rig().zone("b0.cab").front()->typeId() == "ircab"); // cab link leaves the IR
    REQUIRE(ui.handle("replaceGear", {{"node", irId}, {"type", "cab.vintage412"}})["ok"] == true);
    const double ms = proc.measureDiAlignment();
    CHECK(ms >= 0.0);
    CHECK(ms < 5.0);
}

TEST_CASE("A cab room reports a level for each mic and the room", "[cab][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc);
    ui.handle("getState", nlohmann::json::object());
    auto cab = proc.rig().zone("b0.cab").front();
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
            proc.serviceMessageThread();
            proc.waitForLoads();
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
    auto cab = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(proc.createBlock("cab.vintage412"));
    REQUIRE(cab != nullptr);
    proc.setChain({cab});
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
            proc.serviceMessageThread();
            proc.waitForLoads();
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

TEST_CASE("DI auto-align answers at every sample rate, and promptly", "[di]")
{
    // It waits for the cab's response to be playing, which the convolver
    // resamples: the wait must end at rates other than the one it was made at.
    for (const double rate : {44100.0, 48000.0, 96000.0})
    {
        test::ScopedJuce juce;
        OpenRigProcessor proc;
        test::TestHost host(proc);
        host.prepare(rate, 256);
        const auto started = juce::Time::getMillisecondCounter();
        const double ms = proc.measureDiAlignment();
        INFO(rate);
        CHECK(ms >= 0.0);
        CHECK(ms < 5.0);
        CHECK(juce::Time::getMillisecondCounter() - started < 4000);
    }
}

TEST_CASE("A block whose latency changes later gets a bypass line to match", "[routing]")
{
    // A capture reports its latency once it has loaded, after the rig was
    // compiled; the engine must notice even on a chain with no parallel paths.
    struct Growing final : engine::Block
    {
        Growing() : Block("test.growing", {}) {}
        void prepare(const engine::PrepareSpec&) override {}
        void reset() noexcept override {}
        engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Mono; }
        int latencySamples() const noexcept override { return late; }
        void process(float* const*, int, int) noexcept override {}
        int late = 0;
    };
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto block = std::make_shared<Growing>();
    proc.setChain({block});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    host.runNoise(256, 4);
    CHECK_FALSE(proc.getEngine().alignmentStale());
    block->late = 5;
    CHECK(proc.getEngine().alignmentStale());
}
