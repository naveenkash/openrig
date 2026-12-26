// "Keep that!": the last minutes of the guitar, and making a take of them.
#include "app/UiController.h"
#include "support/PresetFixtures.h"
#include "support/RecorderFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <limits>
#include <thread>

using namespace openrig;
using namespace openrig::test;
using recorder::Input;
using recorder::takeFrom;
using recorder::TakeMemory;

namespace {

// Counts samples, so a copy shows which ones it holds.
void count(TakeMemory& memory, int from, int samples, bool right = false)
{
    std::vector<float> block(512), other(512, 0.5f);
    for (int done = 0; done < samples; done += 512)
    {
        const int n = std::min(512, samples - done);
        for (int i = 0; i < n; ++i)
            block[static_cast<std::size_t>(i)] = static_cast<float>(from + done + i);
        memory.push(block.data(), right ? other.data() : nullptr, n);
    }
}

constexpr double rate = 8000.0; // quick: nothing here depends on the rate

struct Note
{
    double at, seconds;
    float level = 0.3f;
};
juce::AudioBuffer<float> played(double seconds, const std::vector<Note>& notes, float hum = 0.0f, int channel = 0,
                                int channels = 1)
{
    juce::AudioBuffer<float> x(channels, static_cast<int>(seconds * rate));
    x.clear();
    for (int i = 0; i < x.getNumSamples(); ++i)
    {
        const double t = i / rate;
        double v = hum * std::sin(2.0 * 3.14159265 * 50.0 * t);
        for (const auto& n : notes)
            if (t >= n.at && t < n.at + n.seconds)
                v += n.level * std::sin(2.0 * 3.14159265 * 220.0 * t);
        x.setSample(channel, i, static_cast<float>(v));
    }
    return x;
}

} // namespace

TEST_CASE("The take memory holds the last three minutes, and only what is new", "[recorder][keep]")
{
    TakeMemory memory;
    CHECK(memory.recall().getNumSamples() == 0); // before there is a device
    count(memory, 0, 100);
    memory.prepare(rate, 1);
    CHECK(memory.recall().getNumSamples() == 0);
    count(memory, 0, 1000);
    auto heard = memory.recall();
    REQUIRE(heard.getNumSamples() == 1000);
    CHECK(heard.getNumChannels() == 1);
    CHECK(heard.getSample(0, 0) == 0.0f);
    CHECK(heard.getSample(0, 999) == 999.0f);

    memory.prepare(rate, 1); // the device restarted: nothing is lost
    CHECK(memory.recall().getNumSamples() == 1000);
    memory.markKept();
    CHECK(memory.recallNew().getNumSamples() == 0);
    CHECK(memory.recall().getNumSamples() == 1000); // kept, but still what was played last
    count(memory, 1000, 300);
    CHECK(memory.recallNew().getNumSamples() == 300);
    CHECK(memory.recallNew().getSample(0, 0) == 1000.0f);

    // Five minutes in: the last three.
    const int total = static_cast<int>(300 * rate), kept = static_cast<int>(TakeMemory::seconds * rate);
    count(memory, 1300, total);
    heard = memory.recall();
    REQUIRE(heard.getNumSamples() == kept);
    CHECK(heard.getSample(0, 0) == static_cast<float>(1300 + total - kept));
    CHECK(heard.getSample(0, kept - 1) == static_cast<float>(1300 + total - 1));

    memory.prepare(2 * rate, 2); // another device
    CHECK(memory.recall().getNumSamples() == 0);
    count(memory, 0, 600, true);
    heard = memory.recall();
    REQUIRE(heard.getNumChannels() == 2);
    CHECK(heard.getSample(1, 599) == 0.5f);

    std::vector<float> bad(8, std::numeric_limits<float>::quiet_NaN());
    memory.push(bad.data(), nullptr, 8);
    CHECK(memory.recall().getSample(0, 605) == 0.0f);
}

TEST_CASE("What is recalled while the guitar plays on has no holes", "[recorder][keep]")
{
    TakeMemory memory;
    memory.prepare(rate, 1);
    std::atomic<bool> stop{false};
    std::atomic<int> at{0};
    std::thread audio([&] {
        // Far faster than playing, so it runs over what is being read; float counts exactly this far.
        while (!stop.load() && at.load() < (1 << 24) - 512)
        {
            count(memory, at.load(), 512);
            at += 512;
        }
    });
    int holes = 0;
    while (at.load() < (1 << 24) - 512)
    {
        const auto heard = memory.recall();
        for (int i = 1; i < heard.getNumSamples(); ++i)
            holes += heard.getSample(0, i) - heard.getSample(0, i - 1) != 1.0f ? 1 : 0;
    }
    stop = true;
    audio.join();
    CHECK(holes == 0);
}

TEST_CASE("A take is what was played since the last long rest, with the rest before it", "[recorder][keep]")
{
    const auto at = [](double s) { return Catch::Approx(s * rate).margin(0.11 * rate); };
    CHECK_FALSE(takeFrom({}, rate));
    CHECK_FALSE(takeFrom(played(10, {}), rate));
    CHECK_FALSE(takeFrom(played(10, {}, 0.002f), rate)); // hum alone

    SECTION("an earlier riff is there to drag out")
    {
        const auto take = takeFrom(played(40, {{5, 3}, {20, 2}, {24, 3}}, 0.002f), rate);
        REQUIRE(take);
        CHECK(take->from == at(20 - 5));
        CHECK(take->to == at(27 - 5 + 1.5 + 0.1));
        CHECK(take->audio.getNumSamples() == take->to);
        CHECK(take->audio.getMagnitude(0, static_cast<int>(0.09 * rate)) < 0.01f); // begins just before the first note
    }
    SECTION("a knock on the way to the mouse doesn't hide the riff")
    {
        const auto take = takeFrom(played(40, {{10, 5}, {21, 0.2}}), rate);
        REQUIRE(take);
        CHECK(take->from == 0);
        CHECK(take->to == at(21.2 - 10 + 1.5 + 0.1));
    }
    SECTION("still playing, from the start")
    {
        const auto take = takeFrom(played(6, {{0, 6}}), rate);
        REQUIRE(take);
        CHECK(take->from == 0);
        CHECK(take->to == static_cast<int>(6 * rate));
    }
    SECTION("the input the guitar is in")
    {
        const auto right = takeFrom(played(6, {{1, 3}}, 0.0f, 1, 2), rate);
        REQUIRE(right);
        CHECK(right->input == Input::Right);
        CHECK(right->audio.getNumChannels() == 1);
        CHECK(right->audio.getMagnitude(0, right->to) > 0.29f);
        auto both = played(6, {{1, 3}}, 0.0f, 1, 2);
        both.copyFrom(0, 0, both, 1, 0, both.getNumSamples());
        const auto stereo = takeFrom(both, rate);
        REQUIRE(stereo);
        CHECK(stereo->input == Input::Stereo);
        CHECK(stereo->audio.getNumChannels() == 2);
    }
}

TEST_CASE("Keep that! puts what was just played on an empty track with the rig it was played through",
          "[recorder][keep][ui]")
{
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    Studio s({});
    auto& core = s.proc.core();
    UiController ui(core);
    const auto keep = [&] { return ui.handle("recorderKeep", nlohmann::json::object()); };
    CHECK(keep()["ok"] == false); // it isn't listening
    core.takeMemory().prepare(48000.0, 2);
    s.silence(20);
    CHECK(keep()["ok"] == false);

    core.session().setChain({core.session().createBlock("overdrive")});
    s.silence(12);
    const auto start = s.t;
    s.run(400, ramp);
    auto r = keep();
    REQUIRE(r["ok"] == true);
    CHECK(s.allocs == 0);
    const auto& first = s.doc().tracks[0];
    REQUIRE(first.clips.size() == 1);
    CHECK(first.clips[0].id == r["clip"]);
    CHECK(first.clips[0].start == 0);
    // A moment's lead-in, then exactly what was played.
    int lead = 0;
    while (s.sourceAt(first.clips[0], lead) == 0.0f)
        ++lead;
    CHECK(lead < 0.2 * 48000);
    for (const int i : {0, 1, 5000, 400 * Studio::block - 1})
        CHECK(s.sourceAt(first.clips[0], lead + i) == ramp(start + i));
    CHECK(keep()["ok"] == false); // kept already
    // The tone match can still hear it.
    CHECK(recorder::takeFrom(core.takeMemory().recall(), 48000.0).has_value());

    // It plays back as the rig sounds, and the rig can be changed afterwards.
    REQUIRE(s.waitFrozen());
    s.command(Op::Play);
    s.outL.clear();
    s.silence(60);
    float loudest = 0.0f;
    for (const float v : s.outL)
        loudest = std::max(loudest, std::abs(v));
    CHECK(loudest > 0.05f);

    // Another goes to the next empty track, after the first, with its own rig; the first keeps its own.
    core.session().setChain({core.session().createBlock("chorus")});
    s.run(400, ramp);
    REQUIRE(keep()["ok"] == true);
    s.silence(1);
    CHECK(s.doc().selected == 1);
    REQUIRE(s.doc().tracks[1].clips.size() == 1);
    CHECK(s.doc().tracks[1].clips[0].start == s.doc().tracks[0].clips[0].end());
    CHECK(s.status().position == s.doc().tracks[1].clips[0].start);
    CHECK(s.status().transport == recorder::Recorder::Transport::Stopped);
    CHECK(core.session().rig().zone("pre").front()->typeId() == "chorus");

    // With every track in use it goes at the end of the selected one, covering nothing.
    for (int k = 2; k < recorder::numTracks; ++k)
        s.doc().place(k, clip(s.doc().tracks[0].clips[0].source, 0, 1000));
    s.run(400, ramp);
    const auto end = s.doc().length();
    REQUIRE(keep()["ok"] == true);
    REQUIRE(s.doc().tracks[1].clips.size() == 2);
    CHECK(s.doc().tracks[1].clips[1].start == end);

    // Not in the middle of a take.
    s.doc().tracks[0].arm = true;
    s.session->changed();
    s.command(Op::Record);
    s.run(400, ramp);
    CHECK(keep()["ok"] == false);
}

TEST_CASE("Keep that! first thing, with an old project to reopen, keeps the rig that is playing",
          "[recorder][keep][ui]")
{
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    const auto dir = juce::File::createTempFile("openrig-keep");
    dir.createDirectory();
    {
        Studio s({});
        s.proc.core().session().setChain({s.proc.core().session().createBlock("chorus")});
        s.silence(12);
        s.doc().sampleRate = 44100.0; // made with another device
        s.doc().place(0, clip(s.doc().addSource("Old", silence(44100)), 0, 44100));
        std::string error;
        REQUIRE(s.session->save(dir.getChildFile("Old"), error));
    }
    ScopedJuce juce;
    OpenRigProcessor proc;
    TestHost host{proc};
    auto& core = proc.core();
    core.session().setChain({core.session().createBlock("overdrive")});
    host.prepare(48000.0, 512);
    core.takeMemory().prepare(48000.0, 2);
    UiController ui(core);
    ui.handle("setSetting",
              {{"key", "recorder.lastProject"}, {"value", dir.getChildFile("Old").getFullPathName().toStdString()}});
    host.runNoise(512, 200);
    REQUIRE(ui.handle("recorderKeep", nlohmann::json::object())["ok"] == true);
    const auto& doc = core.recorderSession()->project();
    CHECK(doc.name == "Old");
    CHECK(doc.tracks[0].clips.size() == 1);
    REQUIRE(doc.tracks[1].clips.size() == 1);
    CHECK(doc.tracks[1].clips[0].start == 44100);
    // As long as it was played, at the project's rate.
    CHECK(static_cast<double>(doc.tracks[1].clips[0].length) / 44100.0 ==
          Catch::Approx(200 * 512 / 48000.0).margin(0.01));
    CHECK(core.session().rig().zone("pre").front()->typeId() == "overdrive");
    dir.deleteRecursively();
}
