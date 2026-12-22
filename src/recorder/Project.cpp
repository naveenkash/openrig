#include "recorder/Project.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::recorder {

using nlohmann::json;

namespace {
constexpr std::int64_t minClipLength = 64;
constexpr std::size_t maxUndo = 100;

void clampFades(Clip& c) noexcept
{
    c.fadeIn = std::clamp<std::int64_t>(c.fadeIn, 0, c.length);
    c.fadeOut = std::clamp<std::int64_t>(c.fadeOut, 0, c.length);
    if (c.fadeIn + c.fadeOut > c.length)
    {
        // Share the clip between them in proportion.
        const double total = static_cast<double>(c.fadeIn + c.fadeOut);
        c.fadeIn = static_cast<std::int64_t>(static_cast<double>(c.length) * static_cast<double>(c.fadeIn) / total);
        c.fadeOut = c.length - c.fadeIn;
    }
}

json regionJson(const Region& r) { return {{"start", r.start}, {"end", r.end}, {"on", r.on}}; }
Region regionFrom(const json& j)
{
    Region r;
    if (!j.is_object())
        return r;
    r.start = std::max<std::int64_t>(0, j.value("start", std::int64_t{0}));
    r.end = std::max<std::int64_t>(r.start, j.value("end", std::int64_t{0}));
    r.on = j.value("on", false) && r.valid();
    return r;
}
} // namespace

const char* Project::inputName(Input i) noexcept
{
    return i == Input::Right ? "right" : i == Input::Stereo ? "stereo" : "left";
}
Input Project::inputFromName(const std::string& s) noexcept
{
    return s == "right" ? Input::Right : s == "stereo" ? Input::Stereo : Input::Left;
}

float fadeGain(FadeCurve curve, float x) noexcept
{
    x = std::clamp(x, 0.0f, 1.0f);
    switch (curve)
    {
    case FadeCurve::Linear:
        return x;
    case FadeCurve::Smooth:
        return 0.5f - 0.5f * std::cos(std::numbers::pi_v<float> * x);
    case FadeCurve::Fast:
        return std::sin(0.5f * std::numbers::pi_v<float> * x);
    case FadeCurve::Slow:
        return x * x;
    }
    return x;
}

Project::Project()
{
    for (int k = 0; k < numTracks; ++k)
        tracks[static_cast<std::size_t>(k)].name = "Track " + std::to_string(k + 1);
}

// ---------------------------------------------------------------- sources

const Source* Project::source(const std::string& id) const
{
    const auto it = pool.find(id);
    return it != pool.end() ? &it->second : nullptr;
}

std::string Project::addSource(std::string sourceName, Audio audio, Input input)
{
    Source s;
    s.input = input;
    s.id = "s" + std::to_string(nextSource++);
    s.name = std::move(sourceName);
    s.audio = std::move(audio);
    const auto id = s.id;
    pool[id] = std::move(s);
    return id;
}

void Project::markSaved(const std::string& id, const std::string& file)
{
    if (auto it = pool.find(id); it != pool.end())
        it->second.file = file;
}

std::vector<std::string> Project::usedSources() const
{
    std::vector<std::string> ids;
    for (const auto& t : tracks)
        for (const auto& c : t.clips)
            if (std::find(ids.begin(), ids.end(), c.source) == ids.end())
                ids.push_back(c.source);
    return ids;
}

void Project::attachAudio(const std::string& id, Audio audio)
{
    if (auto it = pool.find(id); it != pool.end())
        it->second.audio = std::move(audio);
}

std::vector<std::string> Project::pruneMissing()
{
    std::vector<std::string> missing;
    for (auto& t : tracks)
        t.clips.erase(std::remove_if(t.clips.begin(), t.clips.end(),
                                     [&](const Clip& c) {
                                         const auto* s = source(c.source);
                                         if (s != nullptr && s->audio != nullptr && c.offset + c.length <= s->length())
                                             return false;
                                         if (std::find(missing.begin(), missing.end(), c.source) == missing.end())
                                             missing.push_back(c.source);
                                         return true;
                                     }),
                      t.clips.end());
    return missing;
}

// ---------------------------------------------------------------- clips

Clip* Project::findClip(std::uint32_t id, int* track)
{
    for (int k = 0; k < numTracks; ++k)
        for (auto& c : tracks[static_cast<std::size_t>(k)].clips)
            if (c.id == id)
            {
                if (track != nullptr)
                    *track = k;
                return &c;
            }
    return nullptr;
}

void Project::sortTrack(int track)
{
    auto& clips = tracks[static_cast<std::size_t>(track)].clips;
    std::sort(clips.begin(), clips.end(), [](const Clip& a, const Clip& b) { return a.start < b.start; });
}

void Project::carve(int track, std::int64_t from, std::int64_t to)
{
    if (track < 0 || track >= numTracks || to <= from)
        return;
    auto& clips = tracks[static_cast<std::size_t>(track)].clips;
    std::vector<Clip> out;
    out.reserve(clips.size() + 1);
    for (auto c : clips)
    {
        if (c.end() <= from || c.start >= to)
        {
            out.push_back(c);
            continue;
        }
        if (c.start < from)
        {
            Clip left = c;
            left.length = from - c.start;
            clampFades(left);
            if (left.length >= 1)
                out.push_back(left);
        }
        if (c.end() > to)
        {
            Clip right = c;
            const auto cut = to - c.start;
            right.start = to;
            right.offset += cut;
            right.length = c.length - cut;
            if (c.start < from)
            {
                right.id = nextClip++; // the left part keeps the id
                right.fadeIn = 0;
            }
            clampFades(right);
            if (right.length >= 1)
                out.push_back(right);
        }
    }
    clips = std::move(out);
    sortTrack(track);
}

std::uint32_t Project::place(int track, Clip clip)
{
    if (track < 0 || track >= numTracks || clip.length <= 0)
        return 0;
    clip.start = clampStart(clip.start);
    if (clip.id == 0)
        clip.id = nextClip++;
    clampFades(clip);
    carve(track, clip.start, clip.end());
    tracks[static_cast<std::size_t>(track)].clips.push_back(clip);
    sortTrack(track);
    return clip.id;
}

bool Project::remove(std::uint32_t id)
{
    for (auto& t : tracks)
    {
        const auto it = std::find_if(t.clips.begin(), t.clips.end(), [id](const Clip& c) { return c.id == id; });
        if (it != t.clips.end())
        {
            t.clips.erase(it);
            return true;
        }
    }
    return false;
}

bool Project::move(std::uint32_t id, int toTrack, std::int64_t start)
{
    if (toTrack < 0 || toTrack >= numTracks)
        return false;
    auto* found = findClip(id);
    if (found == nullptr)
        return false;
    Clip c = *found;
    remove(id);
    c.start = clampStart(start);
    place(toTrack, c);
    return true;
}

bool Project::trim(std::uint32_t id, std::optional<std::int64_t> start, std::optional<std::int64_t> end)
{
    int track = 0;
    auto* found = findClip(id, &track);
    if (found == nullptr)
        return false;
    Clip c = *found;
    const auto* src = source(c.source);
    const auto sourceLength = src != nullptr ? src->length() : c.offset + c.length;
    if (start)
    {
        // Back as far as the source goes, forward to near the end.
        const auto earliest = std::max<std::int64_t>(c.start - c.offset, 0);
        const auto s = std::clamp(*start, earliest, c.end() - minClipLength);
        c.offset += s - c.start;
        c.length -= s - c.start;
        c.start = s;
    }
    if (end)
    {
        const auto latest = c.start + (sourceLength - c.offset);
        const auto e = std::clamp(*end, c.start + minClipLength, latest);
        c.length = e - c.start;
    }
    if (c == *found)
        return true;
    remove(id);
    place(track, c);
    return true;
}

bool Project::split(std::uint32_t id, std::int64_t at, std::uint32_t* rightId)
{
    int track = 0;
    auto* found = findClip(id, &track);
    if (found == nullptr || at <= found->start || at >= found->end())
        return false;
    Clip left = *found;
    Clip right = *found;
    left.length = at - left.start;
    left.fadeOut = 0;
    clampFades(left);
    right.id = nextClip++;
    right.start = at;
    right.offset += left.length;
    right.length = found->length - left.length;
    right.fadeIn = 0;
    clampFades(right);
    *found = left;
    auto& clips = tracks[static_cast<std::size_t>(track)].clips;
    clips.push_back(right);
    sortTrack(track);
    if (rightId != nullptr)
        *rightId = right.id;
    return true;
}

bool Project::setGain(std::uint32_t id, float db)
{
    auto* c = findClip(id);
    if (c == nullptr)
        return false;
    c->gainDb = std::clamp(db, -60.0f, 12.0f);
    return true;
}

bool Project::setFades(std::uint32_t id, std::optional<std::int64_t> in, std::optional<std::int64_t> out,
                       std::optional<FadeCurve> curve)
{
    auto* c = findClip(id);
    if (c == nullptr)
        return false;
    if (in)
        c->fadeIn = std::clamp<std::int64_t>(*in, 0, c->length - c->fadeOut);
    if (out)
        c->fadeOut = std::clamp<std::int64_t>(*out, 0, c->length - c->fadeIn);
    if (curve)
        c->curve = *curve;
    clampFades(*c);
    return true;
}

std::uint32_t Project::duplicate(std::uint32_t id)
{
    int track = 0;
    const auto* found = findClip(id, &track);
    if (found == nullptr)
        return 0;
    Clip copyOf = *found;
    copyOf.id = 0;
    copyOf.start = found->end();
    return place(track, copyOf);
}

bool Project::copy(const std::vector<std::uint32_t>& ids)
{
    std::vector<std::pair<int, Clip>> picked;
    for (const auto id : ids)
    {
        int track = 0;
        if (const auto* c = findClip(id, &track))
            picked.emplace_back(track, *c);
    }
    if (picked.empty())
        return false;
    std::int64_t first = picked.front().second.start;
    int topTrack = picked.front().first;
    for (const auto& [track, c] : picked)
    {
        first = std::min(first, c.start);
        topTrack = std::min(topTrack, track);
    }
    clipboard.clear();
    for (auto [track, c] : picked)
    {
        c.start -= first;
        c.id = static_cast<std::uint32_t>(track - topTrack); // the track, relative to the top one
        clipboard.push_back(c);
    }
    return true;
}

bool Project::cut(const std::vector<std::uint32_t>& ids)
{
    if (!copy(ids))
        return false;
    for (const auto id : ids)
        remove(id);
    return true;
}

std::vector<std::uint32_t> Project::paste(int track, std::int64_t at)
{
    std::vector<std::uint32_t> ids;
    for (auto c : clipboard)
    {
        const int to = std::min(numTracks - 1, track + static_cast<int>(c.id));
        c.id = 0;
        c.start += at;
        if (source(c.source) != nullptr)
            ids.push_back(place(to, c));
    }
    return ids;
}

std::int64_t Project::length() const noexcept
{
    std::int64_t end = 0;
    for (const auto& t : tracks)
        if (!t.clips.empty())
            end = std::max(end, t.clips.back().end());
    return end;
}

std::int64_t Project::snapToGrid(std::int64_t t) const noexcept
{
    const auto beat = beatLength();
    if (!settings.snap || beat <= 0)
        return t;
    return (t + beat / 2) / beat * beat;
}

// ---------------------------------------------------------------- undo

Project::Snapshot Project::snapshot() const
{
    Snapshot s;
    for (int k = 0; k < numTracks; ++k)
        s.clips[static_cast<std::size_t>(k)] = tracks[static_cast<std::size_t>(k)].clips;
    s.nextClip = nextClip;
    return s;
}

void Project::restore(const Snapshot& s)
{
    for (int k = 0; k < numTracks; ++k)
        tracks[static_cast<std::size_t>(k)].clips = s.clips[static_cast<std::size_t>(k)];
    nextClip = std::max(nextClip, s.nextClip);
}

void Project::checkpoint(const std::string& label)
{
    undoStack.emplace_back(snapshot(), label);
    if (undoStack.size() > maxUndo)
        undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void Project::discardCheckpoint()
{
    if (!undoStack.empty())
        undoStack.pop_back();
}

bool Project::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.emplace_back(snapshot(), undoStack.back().second);
    restore(undoStack.back().first);
    undoStack.pop_back();
    return true;
}

bool Project::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.emplace_back(snapshot(), redoStack.back().second);
    restore(redoStack.back().first);
    redoStack.pop_back();
    return true;
}

// ---------------------------------------------------------------- JSON

const char* Project::curveName(FadeCurve c) noexcept
{
    switch (c)
    {
    case FadeCurve::Linear:
        return "linear";
    case FadeCurve::Smooth:
        return "smooth";
    case FadeCurve::Fast:
        return "fast";
    case FadeCurve::Slow:
        return "slow";
    }
    return "smooth";
}

FadeCurve Project::curveFromName(const std::string& s) noexcept
{
    return s == "linear" ? FadeCurve::Linear
           : s == "fast" ? FadeCurve::Fast
           : s == "slow" ? FadeCurve::Slow
                         : FadeCurve::Smooth;
}

json Project::clipJson(const Clip& c)
{
    return {{"id", c.id},         {"source", c.source},   {"start", c.start},
            {"offset", c.offset}, {"length", c.length},   {"gainDb", c.gainDb},
            {"fadeIn", c.fadeIn}, {"fadeOut", c.fadeOut}, {"curve", curveName(c.curve)}};
}

json Project::toJson() const
{
    json j;
    j["format"] = "openrig-project";
    j["version"] = 1;
    j["name"] = name;
    j["sampleRate"] = sampleRate;
    j["tempo"] = tempo;
    j["beatsPerBar"] = beatsPerBar;
    j["selected"] = selected;
    j["loop"] = regionJson(loop);
    j["punch"] = regionJson(punch);
    j["settings"] = {{"metronome", settings.metronome},
                     {"metronomeVolume", settings.metronomeVolume},
                     {"countInBars", settings.countInBars},
                     {"speed", settings.speed},
                     {"pitch", settings.pitch},
                     {"masterDb", settings.masterDb},
                     {"returnToStart", settings.returnToStart},
                     {"snap", settings.snap}};
    auto& ts = j["tracks"] = json::array();
    for (const auto& t : tracks)
    {
        auto clips = json::array();
        for (const auto& c : t.clips)
            clips.push_back(clipJson(c));
        ts.push_back({{"name", t.name},
                      {"volumeDb", t.volumeDb},
                      {"pan", t.pan},
                      {"mute", t.mute},
                      {"solo", t.solo},
                      {"arm", t.arm},
                      {"input", inputName(t.input)},
                      {"eq", t.eq},
                      {"rigBypass", t.rigBypass},
                      {"rig", t.rig},
                      {"clips", std::move(clips)}});
    }
    auto& ss = j["sources"] = json::array();
    for (const auto& id : usedSources())
        if (const auto* s = source(id))
            ss.push_back({{"id", s->id}, {"name", s->name}, {"file", s->file}, {"input", inputName(s->input)}});
    j["nextClip"] = nextClip;
    j["nextSource"] = nextSource;
    return j;
}

std::optional<Project> Project::fromJson(const json& j, std::string& error)
{
    if (!j.is_object() || j.value("format", std::string()) != "openrig-project")
    {
        error = "This isn't an OpenRig project";
        return std::nullopt;
    }
    if (j.value("version", 0) > 1)
    {
        error = "This project was saved by a newer OpenRig";
        return std::nullopt;
    }
    Project p;
    p.name = j.value("name", std::string("Untitled"));
    p.sampleRate = std::clamp(j.value("sampleRate", 48000.0), 8000.0, 384000.0);
    p.tempo = std::clamp(j.value("tempo", 120.0), 40.0, 300.0);
    p.beatsPerBar = std::clamp(j.value("beatsPerBar", 4), 1, 12);
    p.selected = std::clamp(j.value("selected", 0), 0, numTracks - 1);
    p.loop = regionFrom(j.value("loop", json::object()));
    p.punch = regionFrom(j.value("punch", json::object()));
    if (const auto s = j.find("settings"); s != j.end() && s->is_object())
    {
        p.settings.metronome = s->value("metronome", false);
        p.settings.metronomeVolume = std::clamp(s->value("metronomeVolume", 0.5f), 0.0f, 1.0f);
        p.settings.countInBars = std::clamp(s->value("countInBars", 0), 0, 2);
        p.settings.speed = std::clamp(s->value("speed", 1.0f), 0.5f, 2.0f);
        p.settings.pitch = std::clamp(s->value("pitch", 0.0f), -12.0f, 12.0f);
        p.settings.masterDb = std::clamp(s->value("masterDb", 0.0f), -60.0f, 6.0f);
        p.settings.returnToStart = s->value("returnToStart", false);
        p.settings.snap = s->value("snap", true);
    }
    if (const auto ss = j.find("sources"); ss != j.end() && ss->is_array())
        for (const auto& s : *ss)
            if (s.is_object() && s.contains("id"))
            {
                Source src;
                src.id = s.value("id", std::string());
                src.name = s.value("name", src.id);
                src.file = s.value("file", std::string());
                src.input = inputFromName(s.value("input", std::string("left")));
                if (!src.id.empty())
                    p.pool[src.id] = std::move(src);
            }
    if (const auto ts = j.find("tracks"); ts != j.end() && ts->is_array())
        for (std::size_t k = 0; k < std::min<std::size_t>(ts->size(), numTracks); ++k)
        {
            const auto& tj = (*ts)[k];
            if (!tj.is_object())
                continue;
            auto& t = p.tracks[k];
            t.name = tj.value("name", t.name);
            t.volumeDb = std::clamp(tj.value("volumeDb", 0.0f), -60.0f, 6.0f);
            t.pan = std::clamp(tj.value("pan", 0.0f), -1.0f, 1.0f);
            t.mute = tj.value("mute", false);
            t.solo = tj.value("solo", false);
            t.arm = tj.value("arm", false);
            t.input = inputFromName(tj.value("input", std::string("left")));
            if (const auto eq = tj.find("eq"); eq != tj.end() && eq->is_array())
                for (std::size_t b = 0; b < std::min<std::size_t>(3, eq->size()); ++b)
                    if ((*eq)[b].is_number())
                        t.eq[b] = std::clamp((*eq)[b].get<float>(), -15.0f, 15.0f);
            t.rigBypass = tj.value("rigBypass", false);
            t.rig = tj.value("rig", json());
            if (const auto cs = tj.find("clips"); cs != tj.end() && cs->is_array())
                for (const auto& cj : *cs)
                {
                    if (!cj.is_object())
                        continue;
                    Clip c;
                    c.id = cj.value("id", 0u);
                    c.source = cj.value("source", std::string());
                    c.start = std::max<std::int64_t>(0, cj.value("start", std::int64_t{0}));
                    c.offset = std::max<std::int64_t>(0, cj.value("offset", std::int64_t{0}));
                    c.length = cj.value("length", std::int64_t{0});
                    c.gainDb = std::clamp(cj.value("gainDb", 0.0f), -60.0f, 12.0f);
                    c.fadeIn = cj.value("fadeIn", std::int64_t{0});
                    c.fadeOut = cj.value("fadeOut", std::int64_t{0});
                    c.curve = curveFromName(cj.value("curve", std::string("smooth")));
                    if (c.length <= 0 || p.pool.find(c.source) == p.pool.end())
                        continue;
                    clampFades(c);
                    t.clips.push_back(c);
                }
            p.sortTrack(static_cast<int>(k));
        }
    // Ids carry on from where they were.
    std::uint32_t maxClip = 0;
    for (const auto& t : p.tracks)
        for (const auto& c : t.clips)
            maxClip = std::max(maxClip, c.id);
    p.nextClip = std::max(j.value("nextClip", 1u), maxClip + 1);
    std::uint32_t maxSource = 0;
    for (const auto& [id, s] : p.pool)
        if (id.size() > 1 && id[0] == 's')
            maxSource = std::max(maxSource, static_cast<std::uint32_t>(std::strtoul(id.c_str() + 1, nullptr, 10)));
    p.nextSource = std::max(j.value("nextSource", 1u), maxSource + 1);
    // Clips with a zero id get one.
    for (auto& t : p.tracks)
        for (auto& c : t.clips)
            if (c.id == 0)
                c.id = p.nextClip++;
    return p;
}

} // namespace openrig::recorder
