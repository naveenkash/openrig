// Freezing: a take played offline through its track's rig.
#include "app/RecorderHost.h"
#include "plugin/PluginProcessor.h"
#include "recorder/Freezer.h"
#include "support/TestHost.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <random>

using namespace openrig;

namespace {

recorder::Audio noise(int length)
{
    auto a = std::make_shared<juce::AudioBuffer<float>>(1, length);
    std::mt19937 rng(3);
    std::uniform_real_distribution<float> level(-0.2f, 0.2f);
    for (int i = 0; i < length; ++i)
        a->setSample(0, i, level(rng));
    return a;
}

recorder::Audio freeze(recorder::Freezer& freezer, const nlohmann::json& rig, const recorder::Audio& dry)
{
    recorder::Freezer::Job job;
    job.source = "take";
    job.rig = 1;
    job.dry = dry;
    if (!freezer.start(rig, std::move(job)))
        return nullptr;
    for (int i = 0; i < 4000; ++i)
    {
        juce::Timer::callPendingTimersSynchronously(); // no message loop runs here
        if (auto result = freezer.take())
            return result->wet;
        juce::Thread::sleep(5);
    }
    return nullptr;
}

} // namespace

TEST_CASE("The first freeze of a take has the cab's sound from its first sample", "[recorder][freeze][cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.prepareToPlay(48000.0, 256);
    const RecorderHost host(proc.core());
    auto& session = proc.core().session();
    auto cab = session.createBlock("cab.vintage412");
    cab->params().set("room.mute", 0.0f); // the longest response there is to load
    session.setChain({cab});
    const auto rig = session.captureTrackRig();
    const auto dry = noise(24000);
    // The load races the render, so more than one try.
    for (int attempt = 0; attempt < 5; ++attempt)
    {
        recorder::Freezer freezer(host, 48000.0, 2);
        const auto first = freeze(freezer, rig, dry);
        const auto again = freeze(freezer, rig, dry); // everything is long loaded
        REQUIRE(first != nullptr);
        REQUIRE(again != nullptr);
        CHECK(again->getRMSLevel(0, 0, dry->getNumSamples()) > 0.005f);
        float worst = 0.0f;
        for (int i = 0; i < dry->getNumSamples(); ++i)
            worst = std::max(worst, std::abs(first->getSample(0, i) - again->getSample(0, i)));
        CHECK(worst < 1.0e-3f);
    }
}

TEST_CASE("A frozen take starts without the echoes of the one before", "[recorder][freeze]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.prepareToPlay(48000.0, 256);
    const RecorderHost host(proc.core());
    auto& session = proc.core().session();
    auto echo = session.createBlock("delay");
    echo->params().set("feedback", 90.0f);
    session.setChain({echo});
    const auto rig = session.captureTrackRig();
    recorder::Freezer freezer(host, 48000.0, 2);
    REQUIRE(freeze(freezer, rig, noise(48000)) != nullptr);
    const auto silence = std::make_shared<juce::AudioBuffer<float>>(1, 48000);
    silence->clear();
    const auto next = freeze(freezer, rig, silence);
    REQUIRE(next != nullptr);
    CHECK(next->getMagnitude(0, 48000) < 1.0e-4f);
}
