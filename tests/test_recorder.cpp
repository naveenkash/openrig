// The recorder (F22, M11): the clip model and its edits, recording through
// the processor (punch, loop, count-in), playback with the track strips, the
// frozen rigs, practice speed and pitch, files, import and bounce.
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "recorder/AudioFiles.h"
#include "recorder/Project.h"
#include "recorder/Session.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <set>
#include <thread>

using namespace openrig;
using recorder::Clip;
using recorder::Project;
using Op = recorder::Recorder::Op;

namespace {

Clip clip(std::string source, std::int64_t start, std::int64_t length, std::int64_t offset = 0)
{
    Clip c;
    c.source = std::move(source);
    c.start = start;
    c.length = length;
    c.offset = offset;
    return c;
}

recorder::Audio silence(int length, int channels = 1)
{
    auto a = std::make_shared<juce::AudioBuffer<float>>(channels, length);
    a->clear();
    return a;
}

// Where each clip on a track starts and ends, for compact checks.
std::vector<std::pair<std::int64_t, std::int64_t>> spans(const Project& p, int track)
{
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const auto& c : p.tracks[static_cast<std::size_t>(track)].clips)
        out.emplace_back(c.start, c.end());
    return out;
}

using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;

} // namespace

TEST_CASE("Placing a clip carves away what it covers", "[recorder][clips]")
{
    Project p;
    const auto a = p.addSource("a", silence(10000));
    p.place(0, clip(a, 0, 1000));
    p.place(0, clip(a, 2000, 1000));
    // Over the end of the first and the start of the second.
    p.place(0, clip(a, 800, 1500));
    CHECK(spans(p, 0) == Spans{{0, 800}, {800, 2300}, {2300, 3000}});
    // The right part of a cut clip reads on from where it was.
    CHECK(p.tracks[0].clips[2].offset == 300);
    // Inside one: it splits around the new clip.
    p.place(0, clip(a, 100, 200));
    CHECK(spans(p, 0) == Spans{{0, 100}, {100, 300}, {300, 800}, {800, 2300}, {2300, 3000}});
    CHECK(p.tracks[0].clips[2].offset == 300);
    // Ids stay unique.
    std::set<std::uint32_t> ids;
    for (const auto& c : p.tracks[0].clips)
        ids.insert(c.id);
    CHECK(ids.size() == 5);
}

TEST_CASE("Clips move, trim, split, fade, copy and paste, with undo", "[recorder][clips]")
{
    Project p;
    const auto a = p.addSource("a", silence(48000));
    p.checkpoint("Place");
    const auto id = p.place(0, clip(a, 1000, 4000, 2000));

    // Trimming can't reach before the source's start or past its end.
    REQUIRE(p.trim(id, 0, std::nullopt));
    CHECK(p.findClip(id)->start == 0);
    CHECK(p.findClip(id)->offset == 1000);
    REQUIRE(p.trim(id, std::nullopt, 100000));
    CHECK(p.findClip(id)->end() == 47000);
    REQUIRE(p.trim(id, 500, 4500));
    CHECK(p.findClip(id)->offset == 1500);
    CHECK(p.findClip(id)->length == 4000);

    // Split: the right half reads on from the cut.
    std::uint32_t right = 0;
    REQUIRE(p.split(id, 2500, &right));
    CHECK(spans(p, 0) == Spans{{500, 2500}, {2500, 4500}});
    CHECK(p.findClip(right)->offset == 3500);
    CHECK_FALSE(p.split(id, 500)); // not inside

    // Move to another track, carving there.
    p.place(1, clip(a, 0, 10000));
    REQUIRE(p.move(right, 1, 3000));
    CHECK(spans(p, 0) == Spans{{500, 2500}});
    CHECK(spans(p, 1) == Spans{{0, 3000}, {3000, 5000}, {5000, 10000}});

    // Fades never overlap and never pass the clip.
    REQUIRE(p.setFades(id, 1500, 1500, recorder::FadeCurve::Linear));
    CHECK(p.findClip(id)->fadeIn + p.findClip(id)->fadeOut <= p.findClip(id)->length);
    REQUIRE(p.setGain(id, 40.0f));
    CHECK(p.findClip(id)->gainDb == 12.0f);

    // Copy two clips from two tracks; paste keeps their layout.
    REQUIRE(p.copy({id, right}));
    const auto pasted = p.paste(2, 20000);
    REQUIRE(pasted.size() == 2);
    CHECK(spans(p, 2) == Spans{{20000, 22000}});
    CHECK(spans(p, 3) == Spans{{22500, 24500}});
    const auto dup = p.duplicate(id);
    CHECK(p.findClip(dup)->start == 2500);

    // Undo goes back to the first checkpoint's state, redo forward.
    REQUIRE(p.undo());
    CHECK(p.tracks[0].clips.empty());
    REQUIRE(p.redo());
    CHECK(spans(p, 2) == Spans{{20000, 22000}});
    CHECK(p.length() == 24500);
}

TEST_CASE("Projects round-trip through JSON", "[recorder][clips]")
{
    Project p;
    const auto a = p.addSource("Take 1", silence(9000, 2), recorder::Input::Stereo);
    auto c = clip(a, 100, 5000, 50);
    c.gainDb = -3.0f;
    c.fadeIn = 200;
    c.curve = recorder::FadeCurve::Fast;
    p.place(4, c);
    p.tracks[4].pan = -0.5f;
    p.tracks[4].eq = {3.0f, -2.0f, 1.0f};
    p.tracks[4].input = recorder::Input::Stereo;
    p.loop = {48000, 96000, true};
    p.punch = {1000, 2000, false};
    p.tempo = 96.0;
    p.beatsPerBar = 3;
    p.settings.speed = 0.75f;
    p.markSaved(a, "audio/s1.wav");
    std::string error;
    auto q = Project::fromJson(p.toJson(), error);
    REQUIRE(q);
    CHECK(q->tracks[4].clips == p.tracks[4].clips);
    CHECK(q->tracks[4].eq == p.tracks[4].eq);
    CHECK(q->loop == p.loop);
    CHECK(q->tempo == 96.0);
    CHECK(q->beatsPerBar == 3);
    CHECK(q->settings.speed == 0.75f);
    CHECK(q->source(a)->file == "audio/s1.wav");
    CHECK(q->source(a)->input == recorder::Input::Stereo);
    // New ids carry on after the loaded ones.
    CHECK(q->addSource("next", silence(10)) != a);
    CHECK_FALSE(Project::fromJson(nlohmann::json{{"format", "something"}}, error));
}

namespace {

// The processor in the standalone app's place, with the recorder on and a
// signal of absolute sample time on the left input (the right silent, as
// with a guitar in input 1).
struct Studio
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    recorder::Session* session = nullptr;
    std::int64_t t = 0;
    std::vector<float> outL, outR;
    std::size_t allocs = 0;
    static constexpr int block = 256;

    explicit Studio(std::vector<std::shared_ptr<engine::Block>> chain = {})
    {
        proc.setChain(std::move(chain));
        host.prepare(48000.0, block);
        session = &proc.enableRecorder();
        session->setFreezeDelay(0.0);
        silence(4);
        outL.clear();
        outR.clear();
    }

    template <typename Signal> void run(int blocks, Signal signal)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                host.buffer.setSample(0, i, signal(t + i));
                host.buffer.setSample(1, i, 0.0f);
            }
            {
                test::AllocationGuard guard;
                test::processRealtime(proc, host.buffer, host.midi);
                allocs += guard.allocations();
            }
            for (int i = 0; i < block; ++i)
            {
                outL.push_back(host.buffer.getSample(0, i));
                outR.push_back(host.buffer.getSample(1, i));
            }
            t += block;
            proc.serviceMessageThread();
        }
    }
    void silence(int blocks)
    {
        run(blocks, [](std::int64_t) { return 0.0f; });
    }
    void command(Op op, std::int64_t position = 0) { REQUIRE(proc.recorderEngine().post({op, position})); }
    Project& doc() { return session->project(); }
    recorder::Recorder::Status status() { return proc.recorderEngine().status(); }
    // The audio a clip plays from its source (left channel).
    float sourceAt(const Clip& c, std::int64_t i)
    {
        return doc().source(c.source)->audio->getSample(0, static_cast<int>(c.offset + i));
    }
    // Waits (servicing) until the freezer has caught up on every track.
    bool waitFrozen()
    {
        for (int i = 0; i < 1000; ++i)
        {
            proc.serviceMessageThread();
            bool all = true;
            for (int k = 0; k < recorder::numTracks; ++k)
                all = all && session->frozen(k) >= 1.0f;
            if (all)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    }
};

float ramp(std::int64_t t) { return static_cast<float>((t % 113) + 1) * 0.002f; }

} // namespace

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
    s.proc.setAppTempo(120.0);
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
            auto block = p.createBlock("volume");
            block->params().set(block->params().indexOf("taper"), 1.0f);
            block->params().set(block->params().indexOf("position"), position);
            return block;
        };
    };
    Studio s;
    s.proc.setChain({volume(50.0f)(s.proc)});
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
    auto pedal = s.proc.rig().zone("pre").front();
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
    s.proc.setChain({s.proc.createBlock("overdrive")});
    s.silence(12); // track 1 takes the overdrive
    s.session->selectTrack(1);
    // Track 2 began with the rig from when the project was made (empty).
    CHECK(s.proc.rig().zone("pre").empty());
    s.proc.setChain({s.proc.createBlock("chorus")});
    s.silence(12);
    s.session->selectTrack(0);
    REQUIRE(s.proc.rig().zone("pre").size() == 1);
    CHECK(s.proc.rig().zone("pre").front()->typeId() == "overdrive");
    s.session->selectTrack(1);
    CHECK(s.proc.rig().zone("pre").front()->typeId() == "chorus");
}

TEST_CASE("Projects save and open with their audio; files import; the mix bounces", "[recorder][files]")
{
    const auto dir = juce::File::createTempFile("openrig-project");
    dir.createDirectory();
    {
        Studio s;
        s.doc().tracks[2].arm = true;
        s.doc().tracks[2].input = recorder::Input::Stereo;
        s.session->changed();
        s.command(Op::Record);
        s.run(20, ramp);
        s.command(Op::Stop);
        s.silence(1);

        // A 44.1 kHz stereo file into the 48 kHz project.
        juce::AudioBuffer<float> backing(2, 44100);
        for (int i = 0; i < 44100; ++i)
        {
            backing.setSample(0, i, 0.1f);
            backing.setSample(1, i, -0.1f);
        }
        std::string error;
        const auto wav = dir.getChildFile("backing.wav");
        REQUIRE(writeAudioFile(wav, backing, 44100.0, 24, error));
        REQUIRE(s.session->import(wav, 5, 1000, error));
        const auto& t5 = s.doc().tracks[5];
        REQUIRE(t5.clips.size() == 1);
        CHECK(t5.rigBypass);
        CHECK(t5.name == "backing");
        CHECK(std::abs(t5.clips[0].length - 48000) <= 2);
        CHECK_FALSE(s.session->import(dir.getChildFile("missing.wav"), 5, 0, error));

        // Bounce: the stereo take and the backing, as the tracks play them.
        s.doc().tracks[5].volumeDb = -6.0f;
        s.session->changed();
        auto mix = s.session->bounce(error);
        INFO(error);
        REQUIRE(mix.getNumSamples() == 49000);
        CHECK(mix.getSample(0, 30000) == Catch::Approx(0.1f * 0.5012f).margin(1e-3));
        CHECK(mix.getSample(1, 30000) == Catch::Approx(-0.1f * 0.5012f).margin(1e-3));
        CHECK(mix.getSample(0, 2000) == Catch::Approx(ramp(2000 + 4 * Studio::block) + 0.1f * 0.5012f).margin(1e-3));

        REQUIRE(s.session->save(dir.getChildFile("Song"), error));
        CHECK_FALSE(s.session->modified());
        CHECK(dir.getChildFile("Song/project.json").existsAsFile());
    }
    {
        Studio s;
        std::string error;
        REQUIRE(s.session->open(dir.getChildFile("Song/project.json"), error));
        CHECK(s.doc().name == "Song");
        REQUIRE(s.doc().tracks[2].clips.size() == 1);
        const auto c = s.doc().tracks[2].clips[0];
        CHECK(s.doc().source(c.source)->audio->getNumChannels() == 2);
        CHECK(s.sourceAt(c, 100) == Catch::Approx(ramp(100 + 4 * Studio::block)));
        CHECK(s.doc().tracks[5].name == "backing");
        CHECK(s.session->takeMessage().empty());
        // With a file missing, its clips are left out and the user told.
        dir.getChildFile("Song/" + s.doc().source(c.source)->file).deleteFile();
        REQUIRE(s.session->open(dir.getChildFile("Song/project.json"), error));
        CHECK(s.doc().tracks[2].clips.empty());
        CHECK_FALSE(s.session->takeMessage().empty());
    }
    dir.deleteRecursively();
}

TEST_CASE("MIDI footswitches run the recorder's transport", "[recorder][midi]")
{
    Studio s;
    auto setup = s.proc.midiSetup();
    engine::MidiBinding play;
    play.target = engine::MidiTarget::Command;
    play.id = "recorder.playStop";
    play.cc = 70;
    auto rec = play;
    rec.id = "recorder.record";
    rec.cc = 71;
    auto rewind = play;
    rewind.id = "recorder.rewind";
    rewind.cc = 72;
    setup.global = {play, rec, rewind};
    s.proc.setMidiSetup(setup);
    s.silence(1);
    const auto press = [&](int cc) {
        s.host.midi.addEvent(juce::MidiMessage::controllerEvent(1, cc, 127), 0);
        s.silence(1);
        s.host.midi.clear();
    };
    s.doc().tracks[0].arm = true;
    s.session->changed();
    press(71);
    CHECK(s.status().recording);
    s.silence(10);
    press(70); // stop
    CHECK(s.status().transport == recorder::Recorder::Transport::Stopped);
    CHECK(s.doc().tracks[0].clips.size() == 1);
    press(72);
    CHECK(s.status().position == 0);
    press(70);
    CHECK(s.status().transport == recorder::Recorder::Transport::Playing);
    CHECK(s.allocs == 0);
}

TEST_CASE("The UI drives the recorder through the bridge", "[recorder][ui]")
{
    Studio s;
    UiController ui(s.proc);
    ui.handle("getState", nlohmann::json::object());
    const auto project = [&] {
        nlohmann::json p;
        for (auto& e : ui.poll())
            if (e.name == "recorder")
                p = e.payload;
        return p;
    };
    REQUIRE(ui.handle("recorderEnable", nlohmann::json::object())["ok"] == true);
    REQUIRE(ui.handle("recorderTrack", {{"track", 3}, {"arm", true}, {"name", "  Lead  "}, {"eq", {2, 0, -2}}})["ok"] ==
            true);
    auto p = project();
    REQUIRE(p.is_object());
    CHECK(p["tracks"][3]["name"] == "Lead");
    CHECK(p["tracks"][3]["arm"] == true);
    CHECK(p["rateOk"] == true);

    REQUIRE(ui.handle("recorder", {{"op", "record"}})["ok"] == true);
    s.run(30, ramp);
    ui.handle("recorder", {{"op", "stop"}});
    s.silence(1);
    p = project();
    REQUIRE(p["tracks"][3]["clips"].size() == 1);
    const auto clipId = p["tracks"][3]["clips"][0]["id"].get<std::uint32_t>();
    const auto source = p["tracks"][3]["clips"][0]["source"].get<std::string>();
    CHECK(p["sources"][source]["length"] == 30 * Studio::block);

    // The meters event carries the transport.
    nlohmann::json status;
    for (auto& e : ui.poll())
        if (e.name == "meters")
            status = e.payload["recorder"];
    CHECK(status["transport"] == "stopped");
    CHECK(status["frozen"][3] == 1.0);

    // Waveform overview: one byte per 256 samples.
    const auto peaks = ui.handle("recorderPeaks", {{"source", source}});
    REQUIRE(peaks["ok"] == true);
    juce::MemoryOutputStream decoded;
    REQUIRE(juce::Base64::convertFromBase64(decoded, juce::String(peaks["peaks"].get<std::string>())));
    CHECK(decoded.getDataSize() == 30);

    // Edits, undo, and an edit that can't happen leaving no undo step.
    REQUIRE(ui.handle("recorderEdit", {{"op", "split"}, {"clip", clipId}, {"at", 1000}})["ok"] == true);
    p = project();
    CHECK(p["tracks"][3]["clips"].size() == 2);
    CHECK(p["undoLabel"] == "Split Clip");
    CHECK(ui.handle("recorderEdit", {{"op", "split"}, {"clip", 999}, {"at", 1}})["ok"] == false);
    CHECK(project().is_null()); // nothing changed
    REQUIRE(ui.handle("recorderUndo", nlohmann::json::object())["ok"] == true);
    CHECK(project()["tracks"][3]["clips"].size() == 1);
    REQUIRE(ui.handle("recorderEdit", {{"op", "copy"}, {"clips", {clipId}}})["ok"] == true);
    const auto pasted = ui.handle("recorderEdit", {{"op", "paste"}, {"track", 6}, {"at", 48000}});
    REQUIRE(pasted["ok"] == true);
    CHECK(project()["tracks"][6]["clips"][0]["start"] == 48000);

    REQUIRE(ui.handle("recorderSet", {{"loop", {{"start", 100}, {"end", 5000}, {"on", true}}}, {"speed", 9.0}})["ok"] ==
            true);
    p = project();
    CHECK(p["loop"]["on"] == true);
    CHECK(p["settings"]["speed"] == 2.0);
    CHECK(p["modified"] == true);

    // A dropped file arrives in pieces and lands on the track.
    juce::AudioBuffer<float> audio(1, 4800);
    audio.clear();
    const auto temp = juce::File::createTempFile(".wav");
    std::string error;
    REQUIRE(writeAudioFile(temp, audio, 48000.0, 16, error));
    juce::MemoryBlock bytes;
    temp.loadFileAsData(bytes);
    const auto token = ui.handle("recorderUploadBegin", {{"name", "drums.wav"}})["token"].get<std::string>();
    const auto half = bytes.getSize() / 2;
    REQUIRE(ui.handle("recorderUploadChunk",
                      {{"token", token},
                       {"data", juce::Base64::toBase64(bytes.getData(), half).toStdString()}})["ok"] == true);
    REQUIRE(ui.handle("recorderUploadChunk",
                      {{"token", token},
                       {"data",
                        juce::Base64::toBase64(static_cast<const char*>(bytes.getData()) + half, bytes.getSize() - half)
                            .toStdString()}})["ok"] == true);
    REQUIRE(ui.handle("recorderUploadEnd", {{"token", token}, {"track", 7}, {"at", 0}})["ok"] == true);
    p = project();
    CHECK(p["tracks"][7]["name"] == "1-drums");
    CHECK(p["tracks"][7]["rigBypass"] == true);
    temp.deleteFile();

    // Bounce through the save dialog.
    ui.handle("recorderSet", {{"loop", {{"on", false}}}});
    const auto out = juce::File::createTempFile(".wav");
    ui.setFileChooser([&](const std::string&, const std::string&, const std::string&, auto done) {
        done(out.getFullPathName().toStdString());
    });
    REQUIRE(ui.handle("recorderBounce", {{"format", "wav"}, {"bits", 24}})["ok"] == true);
    const auto mix = readAudioFile(out, 48000.0, error);
    CHECK(mix.getNumSamples() == 48000 + 30 * Studio::block);
    out.deleteFile();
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
    auto& engine = s.proc.recorderEngine();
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
