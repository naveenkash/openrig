// The recorder (F22, M11): the clip model and its edits, recording through
// the processor (punch, loop, count-in), playback with the track strips, the
// frozen rigs, practice speed and pitch, files, import and bounce.
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "recorder/Project.h"
#include "recorder/Session.h"
#include "support/RecorderFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

using namespace openrig;
using Op = recorder::Recorder::Op;
using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;
using namespace openrig::test;

TEST_CASE("Recording an armed track makes a clip of exactly what was played", "[recorder][processor]")
{
    Studio s;
    s.doc().tracks[0].arm = true;
    s.session->changed();
    s.command(Op::Record);
    const auto start = s.t;
    s.run(40, ramp);
    CHECK(s.status().recording);
    s.command(Op::Stop);
    s.silence(2);
    CHECK_FALSE(s.status().recording);

    REQUIRE(s.doc().tracks[0].clips.size() == 1);
    const auto c = s.doc().tracks[0].clips[0];
    CHECK(c.start == 0);
    CHECK(c.length == 40 * Studio::block);
    for (int i = 0; i < c.length; ++i)
        REQUIRE(s.sourceAt(c, i) == ramp(start + i));
    // The take is a mono source, from input 1.
    CHECK(s.doc().source(c.source)->audio->getNumChannels() == 1);
    CHECK(s.doc().canUndo());

    // Play it back from the start with nothing coming in: the take, through
    // the (empty) rig, as recorded: left only, as the rig heard it.
    s.command(Op::Locate, 0);
    s.command(Op::Play);
    s.outL.clear();
    s.outR.clear();
    s.silence(40);
    // The track fades in over the first block; clip edges ramp over 96 samples.
    for (int i = Studio::block; i < 40 * Studio::block - 200; ++i)
    {
        REQUIRE(s.outL[static_cast<std::size_t>(i)] == Catch::Approx(ramp(start + i)).margin(1e-6));
        REQUIRE(s.outR[static_cast<std::size_t>(i)] == Catch::Approx(0.0f).margin(1e-6));
    }
    CHECK(s.status().position == 40 * Studio::block);
    CHECK(s.allocs == 0);
}

TEST_CASE("Punch records only between the markers; the loop keeps the last pass", "[recorder][processor]")
{
    Studio s;
    auto& t0 = s.doc().tracks[0];
    t0.arm = true;
    // An earlier take across the whole range.
    const auto old = s.doc().addSource("old", silence(20000));
    s.doc().place(0, clip(old, 0, 20000));
    s.doc().punch = {4000, 6000, true};
    s.session->changed();
    s.command(Op::Record);
    s.run(40, ramp); // 0 to 10240
    s.command(Op::Stop);
    s.silence(1);
    CHECK(spans(s.doc(), 0) == Spans{{0, 4000}, {4000, 6000}, {6000, 20000}});
    CHECK(s.doc().tracks[0].clips[1].source != old);

    // Loop 1000 to 3000 with recording: the clip holds the final pass.
    t0.clips.clear();
    s.doc().punch.on = false;
    s.doc().loop = {1000, 3000, true};
    s.session->changed();
    s.command(Op::Locate, 1000);
    s.command(Op::Record);
    const auto start = s.t;
    s.run(20, ramp); // 5120 samples: two passes and a bit
    s.command(Op::Stop);
    s.silence(1);
    // Passes: 1000-3000 (t 0-2000), again (2000-4000), then 1000-2120.
    // The newest covers the older ones where they overlap.
    REQUIRE(spans(s.doc(), 0) == Spans{{1000, 2120}, {2120, 3000}});
    const auto& last = s.doc().tracks[0].clips[0];
    CHECK(s.sourceAt(last, 0) == ramp(start + 4000));
    const auto& second = s.doc().tracks[0].clips[1];
    CHECK(s.sourceAt(second, 0) == ramp(start + 2000 + 1120));
    CHECK(s.allocs == 0);
}

TEST_CASE("The count-in clicks before recording starts", "[recorder][processor]")
{
    Studio s;
    s.doc().tracks[0].arm = true;
    s.doc().settings.countInBars = 1;
    s.doc().settings.metronomeVolume = 1.0f;
    s.doc().tempo = 120.0;
    s.proc.core().session().setTempo(120.0);
    s.session->changed();
    s.command(Op::Record);
    s.silence(2);
    CHECK(s.status().transport == recorder::Recorder::Transport::CountIn);
    CHECK(s.status().countIn == 4);
    CHECK(s.status().position == 0);
    // A bar of 4 beats at 120 BPM is 96000 samples.
    s.silence(96000 / Studio::block - 2);
    float loudest = 0.0f;
    for (const float v : s.outL)
        loudest = std::max(loudest, std::abs(v));
    CHECK(loudest > 0.2f);
    s.silence(1);
    CHECK(s.status().recording);
    CHECK(s.status().position > 0);
    CHECK(s.status().position <= Studio::block);
    s.command(Op::Stop);
    s.silence(1);
    REQUIRE(s.doc().tracks[0].clips.size() == 1);
    CHECK(s.doc().tracks[0].clips[0].start == 0);
}

TEST_CASE("Track strips: volume, pan, mute, solo and EQ", "[recorder][processor]")
{
    Studio s;
    auto& d = s.doc();
    auto dc = std::make_shared<juce::AudioBuffer<float>>(1, 48000);
    for (int i = 0; i < 48000; ++i)
        dc->setSample(0, i, 0.5f);
    const auto a = d.addSource("dc", dc);
    d.place(0, clip(a, 0, 48000));
    d.place(1, clip(a, 0, 48000));
    d.tracks[0].rigBypass = d.tracks[1].rigBypass = true;
    d.tracks[0].volumeDb = -6.0f;
    d.tracks[1].pan = 1.0f; // hard right
    s.session->changed();
    s.command(Op::Play);
    s.silence(20);
    const auto at = [&](std::size_t i) { return std::pair{s.outL[i], s.outR[i]}; };
    auto [l, r] = at(s.outL.size() - 1);
    CHECK(l == Catch::Approx(0.5f * 0.5012f).margin(1e-3));
    CHECK(r == Catch::Approx(0.5f * 0.5012f + 0.5f).margin(1e-3));

    d.tracks[1].solo = true;
    s.session->changed();
    s.silence(4);
    std::tie(l, r) = at(s.outL.size() - 1);
    CHECK(l == Catch::Approx(0.0f).margin(1e-6));
    CHECK(r == Catch::Approx(0.5f).margin(1e-3));
    d.tracks[1].mute = true;
    s.session->changed();
    s.silence(4);
    std::tie(l, r) = at(s.outL.size() - 1);
    CHECK(r == Catch::Approx(0.0f).margin(1e-6));

    // A low cut on DC: the low shelf at -15 dB takes it down by 15 dB.
    d.tracks[1].mute = false;
    d.tracks[1].eq = {-15.0f, 0.0f, 0.0f};
    s.session->changed();
    s.silence(40);
    std::tie(l, r) = at(s.outL.size() - 1);
    CHECK(r == Catch::Approx(0.5f * std::pow(10.0f, -15.0f / 20.0f)).margin(2e-3));
    CHECK(s.allocs == 0);
}

TEST_CASE("Playback loops sample-accurately, and practice speed and pitch keep going", "[recorder][processor]")
{
    Studio s;
    auto& d = s.doc();
    auto tone = std::make_shared<juce::AudioBuffer<float>>(1, 96000);
    for (int i = 0; i < 96000; ++i)
        tone->setSample(0, i, ramp(i));
    const auto a = d.addSource("tone", tone);
    d.place(0, clip(a, 0, 96000));
    d.tracks[0].rigBypass = true;
    d.loop = {10000, 11000, true};
    s.session->changed();
    s.command(Op::Locate, 10000);
    s.command(Op::Play);
    s.silence(20);
    // Away from the clip edges, every output sample is the loop's.
    for (std::size_t i = 300; i < s.outL.size(); ++i)
    {
        const auto at = 10000 + static_cast<std::int64_t>(i - 0) % 1000;
        REQUIRE(s.outL[i] == Catch::Approx(ramp(at)).margin(1e-6));
    }
    s.command(Op::Stop);
    d.loop.on = false;

    // Double speed: the playhead moves twice as fast; recording is off.
    d.settings.speed = 2.0f;
    d.settings.pitch = -3.0f;
    d.tracks[1].arm = true;
    s.session->changed();
    s.command(Op::Locate, 0);
    s.command(Op::Play);
    s.outL.clear();
    s.silence(80);
    CHECK(s.status().practice);
    CHECK(s.status().position == Catch::Approx(2 * 80 * Studio::block).margin(2));
    float loudest = 0.0f;
    for (std::size_t i = s.outL.size() / 2; i < s.outL.size(); ++i)
        loudest = std::max(loudest, std::abs(s.outL[i]));
    CHECK(loudest > 0.05f); // stretched, but there
    s.command(Op::Record);
    s.silence(2);
    CHECK_FALSE(s.status().recording);
    CHECK(s.allocs == 0);
}

TEST_CASE("A track's take is frozen with its own rig, and follows rig changes", "[recorder][processor][freeze]")
{
    auto volume = [](float position) {
        return [position](OpenRigProcessor& p) {
            auto block = p.core().session().createBlock("volume");
            block->params().set(block->params().indexOf("taper"), 1.0f);
            block->params().set(block->params().indexOf("position"), position);
            return block;
        };
    };
    Studio s;
    s.proc.core().session().setChain({volume(50.0f)(s.proc)});
    s.silence(20); // the pedal's gain settles, and track 1's rig takes it
    s.doc().tracks[0].arm = true;
    s.session->changed();
    s.command(Op::Record);
    const auto start = s.t;
    s.run(40, ramp);
    s.command(Op::Stop);
    s.silence(1);
    REQUIRE(s.doc().tracks[0].clips.size() == 1);
    const auto c = s.doc().tracks[0].clips[0];

    // Playback straight away is the rig's output recorded with the take.
    s.command(Op::Locate, 0);
    s.command(Op::Play);
    s.outL.clear();
    s.silence(40);
    CHECK(s.outL[5000] == Catch::Approx(0.5f * ramp(start + 5000)).margin(1e-4));
    s.command(Op::Stop);
    CHECK(s.session->frozen(0) == 1.0f); // already frozen with this rig

    // Turn the pedal down: the track's rig follows, and is frozen again.
    auto pedal = s.proc.core().session().rig().zone("pre").front();
    pedal->params().set(pedal->params().indexOf("position"), 25.0f);
    s.silence(12); // the session notices
    CHECK(s.session->frozen(0) < 1.0f);
    REQUIRE(s.waitFrozen());
    s.command(Op::Locate, 0);
    s.command(Op::Play);
    s.outL.clear();
    s.silence(40);
    for (int i = 500; i < 40 * Studio::block - 200; i += 97)
        REQUIRE(s.outL[static_cast<std::size_t>(i)] == Catch::Approx(0.25f * s.sourceAt(c, i)).margin(2e-4));

    // Turning the rig off plays the take as recorded.
    s.doc().tracks[0].rigBypass = true;
    s.session->changed();
    s.outL.clear();
    s.command(Op::Locate, 0);
    s.silence(20);
    CHECK(s.outL[3000] == Catch::Approx(ramp(start + 3000)).margin(1e-5));
    CHECK(s.allocs == 0);
}

TEST_CASE("Selecting a track loads its rig into the live rig", "[recorder][processor]")
{
    Studio s;
    s.proc.core().session().setChain({s.proc.core().session().createBlock("overdrive")});
    s.silence(12); // track 1 takes the overdrive
    s.session->selectTrack(1);
    // Track 2 began with the rig from when the project was made (empty).
    CHECK(s.proc.core().session().rig().zone("pre").empty());
    s.proc.core().session().setChain({s.proc.core().session().createBlock("chorus")});
    s.silence(12);
    s.session->selectTrack(0);
    REQUIRE(s.proc.core().session().rig().zone("pre").size() == 1);
    CHECK(s.proc.core().session().rig().zone("pre").front()->typeId() == "overdrive");
    s.session->selectTrack(1);
    CHECK(s.proc.core().session().rig().zone("pre").front()->typeId() == "chorus");
}

TEST_CASE("A track's meter reads that track's own sound, after its fader", "[recorder][processor][meters]")
{
    Studio s;
    auto& d = s.doc();
    auto dc = std::make_shared<juce::AudioBuffer<float>>(1, 48000);
    for (int i = 0; i < 48000; ++i)
        dc->setSample(0, i, 0.5f);
    d.place(0, clip(d.addSource("dc", dc), 0, 48000));
    d.tracks[0].rigBypass = true;
    d.tracks[0].volumeDb = -6.0f;
    s.session->changed();
    s.command(Op::Play);
    s.silence(20);
    auto& engine = s.proc.core().recorder();
    engine.takePeak(0); // what was held while it started
    s.outL.clear();
    s.silence(10);
    // Track 1 alone is playing, so its meter is the output's peak.
    float heard = 0.0f;
    for (const float v : s.outL)
        heard = std::max(heard, std::abs(v));
    CHECK(heard == Catch::Approx(0.5f * 0.5012f).margin(1e-3));
    CHECK(engine.takePeak(0) == Catch::Approx(heard).margin(1e-3));
    CHECK(engine.takePeak(0) == 0.0f); // reading clears it
    CHECK(engine.takePeak(1) == 0.0f); // an empty track reads nothing

    // Muted, it falls to nothing.
    d.tracks[0].mute = true;
    s.session->changed();
    s.silence(20);
    engine.takePeak(0);
    s.silence(10);
    CHECK(engine.takePeak(0) == 0.0f);
}
