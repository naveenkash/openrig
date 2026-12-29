// NAM captures (F4, F5): loading, resampling, swapping.
#include "dsp/NamModel.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "support/AllocationGuard.h"
#include "support/RigFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using namespace openrig;
using namespace openrig::test;

namespace {

std::shared_ptr<gear::NamAmpBlock> addAmp(OpenRigProcessor& proc)
{
    auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(proc.core().session().createBlock("nam"));
    proc.core().session().setChain({amp});
    return amp;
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
    proc.core().session().waitForLoads();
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

TEST_CASE("A capture that says what level it was made at is fed at that level", "[nam]")
{
    // One capture twice: saying nothing of its level, and saying that full scale was 18 dBu at its
    // amp's input, 6 dB above a rig's 12.
    auto capture = nlohmann::json::parse(test::exampleModel("wavenet.nam").loadFileAsString().toStdString());
    const auto temp = juce::File::getSpecialLocation(juce::File::tempDirectory);
    const auto silent = temp.getChildFile("openrig-no-level.nam"), described = temp.getChildFile("openrig-level.nam");
    capture["metadata"].erase("input_level_dbu");
    silent.replaceWithText(capture.dump());
    capture["metadata"]["input_level_dbu"] = 18.0;
    described.replaceWithText(capture.dump());

    test::ScopedJuce juce;
    const auto heard = [](const juce::File& file, float inputGainDb) {
        OpenRigProcessor proc;
        test::TestHost host(proc);
        host.prepare(48000.0, 4800);
        auto amp = addAmp(proc);
        amp->params().set("normalise", 0.0f);
        amp->params().set("inputGain", inputGainDb);
        amp->loadModel(file);
        settle(proc, host, [&] { return amp->isSettled(); });
        std::vector<float> out;
        double phase = 0.0;
        for (int block = 0; block < 3; ++block)
        {
            test::fillSine(host.buffer, 4800, 220.0, 48000.0, 0.2f, phase);
            proc.processBlock(host.buffer, host.midi);
            out.assign(host.buffer.getReadPointer(0), host.buffer.getReadPointer(0) + 4800);
        }
        return out;
    };
    const auto atItsLevel = heard(described, 0.0f);
    const auto byHand = heard(silent, -6.0f); // the block's own Input knob, which sits at the capture too
    const auto asItComes = heard(silent, 0.0f);
    REQUIRE(test::rms(byHand.data(), 4800) > 1.0e-4f);
    float furthest = 0.0f;
    for (std::size_t i = 0; i < atItsLevel.size(); ++i)
        furthest = std::max(furthest, std::abs(atItsLevel[i] - byHand[i]));
    CHECK(furthest < 1.0e-5f);
    CHECK(test::rms(asItComes.data(), 4800) > 1.5f * test::rms(byHand.data(), 4800));
    silent.deleteFile();
    described.deleteFile();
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
    proc.core().session().waitForLoads();
    CHECK(amp->status() == gear::LoadStatus::Failed);
    CHECK_FALSE(amp->errorMessage().empty());
    CHECK(host.runNoise(256, 10) == 0);
}
