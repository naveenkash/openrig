// The recorder's project: clips and their edits.
#include "recorder/Project.h"
#include "recorder/Session.h"
#include "support/RecorderFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace openrig;
using recorder::Project;
using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;
using namespace openrig::test;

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
