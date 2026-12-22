#include "recorder/Session.h"

#include "app/AudioFiles.h"
#include "dsp/Util.h"
#include "plugin/PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <set>

namespace openrig::recorder {

using nlohmann::json;

namespace {
float gainOf(float db) noexcept { return dsp::dbToGain(db, -60.0f); }

// A playback of the project, as compiled for the audio thread.
std::unique_ptr<Playback> build(const Project& doc, const std::function<Audio(const Track&, const Clip&)>& audioFor)
{
    auto pb = std::make_unique<Playback>();
    for (int k = 0; k < numTracks; ++k)
    {
        const auto& t = doc.tracks[static_cast<std::size_t>(k)];
        auto& out = pb->tracks[static_cast<std::size_t>(k)];
        for (const auto& c : t.clips)
        {
            auto audio = audioFor(t, c);
            if (audio == nullptr || audio->getNumSamples() <= c.offset)
                continue;
            PlayClip p;
            p.left = audio->getReadPointer(0);
            p.right = audio->getNumChannels() > 1 ? audio->getReadPointer(1) : nullptr;
            p.start = c.start;
            p.offset = c.offset;
            p.length = std::min<std::int64_t>(c.length, audio->getNumSamples() - c.offset);
            p.gain = gainOf(c.gainDb);
            p.fadeIn = c.fadeIn;
            p.fadeOut = c.fadeOut;
            p.curve = c.curve;
            out.push_back(p);
            pb->keep.push_back(std::move(audio));
        }
    }
    return pb;
}
} // namespace

Session::Session(OpenRigProcessor& p, Recorder& e) : processor(p), engine(e) { newProject(); }

Session::~Session() { freezer.reset(); }

juce::File Session::defaultFolder()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("OpenRig")
        .getChildFile("Projects");
}

std::size_t Session::rigHash(const Track& t)
{
    if (!t.rig.is_object())
        return 0;
    return std::hash<std::string>{}(t.rig.value("rig", json()).dump());
}

bool Session::rateMatches() const noexcept
{
    const double rate = processor.getSampleRate();
    return rate <= 0.0 || std::abs(rate - doc.sampleRate) < 0.5;
}

// ---------------------------------------------------------------- engine

void Session::push()
{
    auto& s = engine.settings();
    s.tempo = doc.tempo;
    s.beatsPerBar = doc.beatsPerBar;
    s.metronome = doc.settings.metronome;
    s.metronomeVolume = doc.settings.metronomeVolume;
    s.countInBars = doc.settings.countInBars;
    s.speed = doc.settings.speed;
    s.pitch = doc.settings.pitch;
    s.master = gainOf(doc.settings.masterDb);
    s.returnToStart = doc.settings.returnToStart;
    s.loopStart = doc.loop.start;
    s.loopEnd = doc.loop.end;
    s.loopOn = doc.loop.on && doc.loop.valid();
    s.punchIn = doc.punch.start;
    s.punchOut = doc.punch.end;
    s.punchOn = doc.punch.on && doc.punch.valid();
    s.monitorDry = viewOpen && doc.tracks[static_cast<std::size_t>(doc.selected)].rigBypass;
    for (int k = 0; k < numTracks; ++k)
    {
        const auto& t = doc.tracks[static_cast<std::size_t>(k)];
        auto& m = engine.mix(k);
        m.gain = gainOf(t.volumeDb);
        m.pan = t.pan;
        for (std::size_t b = 0; b < 3; ++b)
            m.eq[b] = t.eq[b];
        m.mute = t.mute;
        m.solo = t.solo;
        m.arm = t.arm;
        m.input = static_cast<std::uint8_t>(t.input);
    }
    s.active = rateMatches();
}

const Session::Wet* Session::wetFor(const std::string& source, std::size_t rig) const
{
    if (const auto it = wet.find({source, rig}); it != wet.end())
        return &it->second;
    // Not rendered with this rig yet: the newest render stands in.
    const Wet* best = nullptr;
    for (auto it = wet.lower_bound({source, 0}); it != wet.end() && it->first.first == source; ++it)
        if (best == nullptr || it->second.made > best->made)
            best = &it->second;
    return best;
}

void Session::compile()
{
    engine.install(build(doc, [this](const Track& t, const Clip& c) -> Audio {
        const auto* s = doc.source(c.source);
        if (s == nullptr)
            return nullptr;
        if (!t.rigBypass)
            if (const auto* w = wetFor(c.source, rigHash(t)))
                return w->audio;
        return s->audio;
    }));
}

void Session::changed(bool edit)
{
    compile();
    push();
    ++rev;
    if (edit)
        dirty = true;
}

void Session::rateChanged()
{
    push();
    ++rev;
}

void Session::setViewOpen(bool open)
{
    viewOpen = open;
    push();
}

// ---------------------------------------------------------------- service

void Session::service()
{
    ++ticks;
    collectTakes();
    if (processor.appTempo() != doc.tempo)
    {
        doc.tempo = processor.appTempo();
        push();
        ++rev;
        dirty = true;
    }
    if (ticks % 10 == 0)
        followLiveRig();
    runFreezer();
}

void Session::followLiveRig()
{
    auto dump = processor.captureRig().dump();
    if (dump == liveRigDump)
        return;
    liveRigDump = std::move(dump);
    doc.tracks[static_cast<std::size_t>(doc.selected)].rig = processor.captureTrackRig();
    liveRigChangedAt = juce::Time::getMillisecondCounterHiRes();
    dirty = true;
    ++rev;
}

void Session::selectTrack(int track)
{
    track = std::clamp(track, 0, numTracks - 1);
    if (track == doc.selected)
        return;
    followLiveRig(); // keep the outgoing track's last tweaks
    doc.selected = track;
    auto& t = doc.tracks[static_cast<std::size_t>(track)];
    if (!t.rig.is_object() || !processor.restoreTrackRig(t.rig))
        t.rig = processor.captureTrackRig();
    liveRigDump = processor.captureRig().dump();
    push();
    ++rev;
}

void Session::collectTakes()
{
    events.clear();
    engine.service(events);
    for (const auto& e : events)
    {
        switch (e.type)
        {
        case Recorder::EventType::TakeStart:
            take = {};
            take.open = true;
            take.armed = e.armed;
            take.inputs = e.inputs;
            take.rig = rigHash(doc.tracks[static_cast<std::size_t>(doc.selected)]);
            break;
        case Recorder::EventType::SegmentStart:
            take.segments.push_back({e.timeline, e.frame, -1});
            break;
        case Recorder::EventType::SegmentEnd:
            if (!take.segments.empty() && take.segments.back().to < 0)
                take.segments.back().to = e.frame;
            break;
        case Recorder::EventType::Chunk:
        case Recorder::EventType::Lost:
        {
            if (take.open && e.stream < Recorder::numStreams)
            {
                auto& stream = take.streams[e.stream];
                const bool stereo = e.stream == Recorder::wetStream ||
                                    static_cast<Input>((take.inputs >> (2 * e.stream)) & 3u) == Input::Stereo;
                for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
                {
                    auto& v = stream[static_cast<std::size_t>(ch)];
                    if (e.chunk != nullptr)
                        v.insert(v.end(), e.chunk->data[static_cast<std::size_t>(ch)].begin(),
                                 e.chunk->data[static_cast<std::size_t>(ch)].begin() + e.frames);
                    else
                        v.insert(v.end(), static_cast<std::size_t>(e.frames), 0.0f);
                }
            }
            if (e.type == Recorder::EventType::Lost)
                message = "The recording lost some audio: the computer couldn't keep up";
            engine.recycle(e.chunk);
            break;
        }
        case Recorder::EventType::TakeEnd:
            if (take.open)
                finishTake(e.frame);
            take = {};
            break;
        }
    }
}

void Session::finishTake(std::int64_t frames)
{
    if (frames <= 0 || take.armed == 0)
        return;
    for (auto& s : take.segments)
        if (s.to < 0)
            s.to = frames;
    const int length = static_cast<int>(frames);
    const auto copyInto = [length](juce::AudioBuffer<float>& b, int ch, const std::vector<float>& v, int skip) {
        const int n = std::clamp(static_cast<int>(v.size()) - skip, 0, length);
        if (n > 0)
            b.copyFrom(ch, 0, v.data() + skip, n);
    };

    // The rig's output, moved earlier by the rig's latency so it lines up.
    const int latency = std::max(0, processor.getLatencySamples());
    auto wetAudio = std::make_shared<juce::AudioBuffer<float>>(2, length);
    wetAudio->clear();
    for (int ch = 0; ch < 2; ++ch)
        copyInto(*wetAudio, ch, take.streams[Recorder::wetStream][static_cast<std::size_t>(ch)], latency);

    ++takeCount;
    int armedCount = 0;
    for (int k = 0; k < numTracks; ++k)
        armedCount += (take.armed >> k) & 1;
    doc.checkpoint("Record");
    for (int k = 0; k < numTracks; ++k)
    {
        if (((take.armed >> k) & 1u) == 0)
            continue;
        const auto input = static_cast<Input>((take.inputs >> (2 * k)) & 3u);
        const int channels = input == Input::Stereo ? 2 : 1;
        auto dry = std::make_shared<juce::AudioBuffer<float>>(channels, length);
        dry->clear();
        for (int ch = 0; ch < channels; ++ch)
            copyInto(*dry, ch, take.streams[static_cast<std::size_t>(k)][static_cast<std::size_t>(ch)], 0);
        auto name = "Take " + std::to_string(takeCount);
        if (armedCount > 1)
            name += " (" + doc.tracks[static_cast<std::size_t>(k)].name + ")";
        const auto id = doc.addSource(name, std::move(dry), input);
        wet[{id, take.rig}] = {wetAudio, ++wetCounter};
        for (const auto& s : take.segments)
            if (s.to > s.from)
            {
                Clip c;
                c.source = id;
                c.start = s.timeline;
                c.offset = s.from;
                c.length = s.to - s.from;
                doc.place(k, c);
            }
    }
    changed(true);
}

// ---------------------------------------------------------------- freezing

float Session::frozen(int track) const
{
    const auto& t = doc.tracks[static_cast<std::size_t>(track)];
    if (t.rigBypass || t.clips.empty())
        return 1.0f;
    const auto h = rigHash(t);
    std::set<std::string> sources;
    for (const auto& c : t.clips)
        sources.insert(c.source);
    float ready = 0.0f;
    for (const auto& s : sources)
        if (wet.count({s, h}) > 0)
            ready += 1.0f;
        else if (freezer != nullptr && freezer->busy() && freezer->currentRig() == h && freezer->currentSource() == s)
            ready += std::min(0.99f, freezer->progress()); // done when it's collected
    return ready / static_cast<float>(sources.size());
}

void Session::runFreezer()
{
    if (!rateMatches())
        return;
    if (freezer != nullptr)
    {
        if (auto r = freezer->take(); r && r->wet != nullptr)
        {
            wet[{r->source, r->rig}] = {std::move(r->wet), ++wetCounter};
            pruneWet();
            changed(false);
        }
        if (freezer->busy())
        {
            // Nobody wants it any more (the rig changed again): stop.
            bool wanted = false;
            for (const auto& t : doc.tracks)
                if (!t.rigBypass && rigHash(t) == freezer->currentRig())
                    for (const auto& c : t.clips)
                        wanted = wanted || c.source == freezer->currentSource();
            if (!wanted)
                freezer->cancel();
            return;
        }
    }
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int pass = 0; pass < numTracks; ++pass)
    {
        // The selected track last: its rig is the one being played with.
        const int k = (doc.selected + 1 + pass) % numTracks;
        const auto& t = doc.tracks[static_cast<std::size_t>(k)];
        if (t.rigBypass || t.clips.empty() || !t.rig.is_object())
            continue;
        if (k == doc.selected && now - liveRigChangedAt < freezeDelayMs)
            continue; // still being turned
        const auto h = rigHash(t);
        for (const auto& c : t.clips)
        {
            if (wet.count({c.source, h}) > 0)
                continue;
            const auto* s = doc.source(c.source);
            if (s == nullptr || s->audio == nullptr)
                continue;
            if (freezer == nullptr || freezer->sampleRate() != doc.sampleRate)
            {
                freezer.reset();
                freezer = std::make_unique<Freezer>(doc.sampleRate, std::max(1, processor.getTotalNumInputChannels()));
            }
            freezer->start(t.rig, {c.source, h, s->audio, s->input});
            return;
        }
    }
}

void Session::pruneWet()
{
    std::set<std::pair<std::string, std::size_t>> wanted;
    for (const auto& t : doc.tracks)
        if (!t.rigBypass)
            for (const auto& c : t.clips)
                wanted.insert({c.source, rigHash(t)});
    std::map<std::string, std::uint64_t> newest;
    for (const auto& [key, w] : wet)
        newest[key.first] = std::max(newest[key.first], w.made);
    for (auto it = wet.begin(); it != wet.end();)
        if (wanted.count(it->first) == 0 && it->second.made != newest[it->first.first])
            it = wet.erase(it);
        else
            ++it;
}

// ---------------------------------------------------------------- files

void Session::resetAudioState()
{
    wet.clear();
    wetCounter = 0;
    peakCache.clear();
    take = {};
    if (freezer != nullptr)
        freezer->cancel();
    engine.post({Recorder::Op::Stop, 0});
    engine.post({Recorder::Op::Locate, 0});
}

void Session::newProject()
{
    doc = Project{};
    const double rate = processor.getSampleRate();
    doc.sampleRate = rate > 0.0 ? rate : 48000.0;
    doc.tempo = processor.appTempo();
    const auto live = processor.captureTrackRig();
    for (auto& t : doc.tracks)
        t.rig = live;
    liveRigDump = processor.captureRig().dump();
    projectFolder = juce::File();
    takeCount = 0;
    resetAudioState();
    changed(false);
    dirty = false;
}

bool Session::save(const juce::File& folder, std::string& error)
{
    if (!folder.createDirectory())
    {
        error = "Can't create " + folder.getFullPathName().toStdString();
        return false;
    }
    followLiveRig();
    const bool elsewhere = folder != projectFolder;
    for (const auto& id : doc.usedSources())
    {
        const auto* s = doc.source(id);
        if (s == nullptr || s->audio == nullptr)
            continue;
        if (!elsewhere && !s->file.empty() && folder.getChildFile(s->file).existsAsFile())
            continue; // audio never changes once saved
        const std::string rel = "audio/" + id + ".wav";
        if (!writeAudioFile(folder.getChildFile(rel), *s->audio, doc.sampleRate, 32, error))
            return false;
        doc.markSaved(id, rel);
    }
    doc.name = folder.getFileName().toStdString();
    const auto file = folder.getChildFile("project.json");
    juce::TemporaryFile temp(file);
    if (!temp.getFile().replaceWithText(doc.toJson().dump(2)) || !temp.overwriteTargetFileWithTemporary())
    {
        error = "Can't write " + file.getFullPathName().toStdString();
        return false;
    }
    projectFolder = folder;
    dirty = false;
    ++rev;
    return true;
}

bool Session::open(const juce::File& projectFile, std::string& error)
{
    const auto j = json::parse(projectFile.loadFileAsString().toStdString(), nullptr, false);
    auto loaded = Project::fromJson(j, error);
    if (!loaded)
        return false;
    const auto folder = projectFile.getParentDirectory();
    std::vector<std::string> ids;
    for (const auto& [id, s] : loaded->sources())
        ids.push_back(id);
    for (const auto& id : ids)
    {
        const auto* s = loaded->source(id);
        std::string ignored;
        auto audio = readAudioFile(folder.getChildFile(s->file), loaded->sampleRate, ignored);
        if (audio.getNumSamples() > 0)
            loaded->attachAudio(id, std::make_shared<const juce::AudioBuffer<float>>(std::move(audio)));
    }
    const auto missing = loaded->pruneMissing();
    if (!missing.empty())
        message = std::to_string(missing.size()) + (missing.size() == 1 ? " audio file is" : " audio files are") +
                  " missing from the project, so its clips were left out";

    doc = std::move(*loaded);
    projectFolder = folder;
    takeCount = static_cast<int>(doc.sources().size());
    resetAudioState();
    auto& sel = doc.tracks[static_cast<std::size_t>(doc.selected)];
    if (!sel.rig.is_object() || !processor.restoreTrackRig(sel.rig))
        sel.rig = processor.captureTrackRig();
    const auto live = processor.captureTrackRig();
    for (auto& t : doc.tracks)
        if (!t.rig.is_object())
            t.rig = live;
    liveRigDump = processor.captureRig().dump();
    processor.setAppTempo(doc.tempo);
    doc.tempo = processor.appTempo();
    changed(false);
    dirty = false;
    return true;
}

bool Session::import(const juce::File& file, int track, std::int64_t at, std::string& error)
{
    if (track < 0 || track >= numTracks)
    {
        error = "No such track";
        return false;
    }
    auto audio = readAudioFile(file, doc.sampleRate, error);
    if (audio.getNumSamples() == 0)
        return false;
    const auto input = audio.getNumChannels() > 1 ? Input::Stereo : Input::Left;
    const auto length = audio.getNumSamples();
    const auto id = doc.addSource(file.getFileNameWithoutExtension().toStdString(),
                                  std::make_shared<const juce::AudioBuffer<float>>(std::move(audio)), input);
    doc.checkpoint("Import");
    auto& t = doc.tracks[static_cast<std::size_t>(track)];
    if (t.clips.empty())
    {
        // A backing track: played as it is, and named after the file.
        t.rigBypass = true;
        if (t.name == "Track " + std::to_string(track + 1))
            t.name = file.getFileNameWithoutExtension().toStdString();
    }
    Clip c;
    c.source = id;
    c.start = std::max<std::int64_t>(0, at);
    c.length = length;
    doc.place(track, c);
    changed(true);
    return true;
}

juce::AudioBuffer<float> Session::bounce(std::string& error)
{
    for (int k = 0; k < numTracks; ++k)
        if (frozen(k) < 1.0f)
        {
            error = doc.tracks[static_cast<std::size_t>(k)].name +
                    " is still being rendered with its rig. Try again in a moment.";
            return {};
        }
    std::int64_t from = 0, to = doc.length();
    if (doc.loop.on && doc.loop.valid())
    {
        from = doc.loop.start;
        to = doc.loop.end;
    }
    if (to <= from)
    {
        error = "There's nothing to bounce";
        return {};
    }
    if (to - from > static_cast<std::int64_t>(doc.sampleRate * 60.0 * 60.0))
    {
        error = "The project is over an hour long";
        return {};
    }
    const auto pb = build(doc, [this](const Track& t, const Clip& c) -> Audio {
        const auto* s = doc.source(c.source);
        if (s == nullptr)
            return nullptr;
        if (!t.rigBypass)
            if (const auto* w = wetFor(c.source, rigHash(t)))
                return w->audio;
        return s->audio;
    });
    const int length = static_cast<int>(to - from);
    juce::AudioBuffer<float> out(2, length);
    out.clear();
    std::array<TrackStrip, numTracks> strips;
    bool solo = false;
    for (const auto& t : doc.tracks)
        solo = solo || t.solo;
    constexpr int block = 4096;
    std::vector<float> l(block), r(block);
    for (int k = 0; k < numTracks; ++k)
    {
        const auto& t = doc.tracks[static_cast<std::size_t>(k)];
        const bool audible = !t.mute && (!solo || t.solo);
        if (!audible || pb->tracks[static_cast<std::size_t>(k)].empty())
            continue;
        auto& strip = strips[static_cast<std::size_t>(k)];
        strip.prepare(doc.sampleRate);
        float zero[2] = {0.0f, 0.0f};
        strip.process(zero, zero + 1, 1, engine.mix(k), true); // start at the level, not from silence
        for (int at = 0; at < length; at += block)
        {
            const int n = std::min(block, length - at);
            std::fill(l.begin(), l.begin() + n, 0.0f);
            std::fill(r.begin(), r.begin() + n, 0.0f);
            renderClips(pb->tracks[static_cast<std::size_t>(k)], from + at, n, l.data(), r.data());
            strip.process(l.data(), r.data(), n, engine.mix(k), true);
            out.addFrom(0, at, l.data(), n);
            out.addFrom(1, at, r.data(), n);
        }
    }
    out.applyGain(gainOf(doc.settings.masterDb));
    return out;
}

// ---------------------------------------------------------------- UI

const std::vector<std::uint8_t>* Session::peaks(const std::string& id)
{
    if (const auto it = peakCache.find(id); it != peakCache.end())
        return &it->second;
    const auto* s = doc.source(id);
    if (s == nullptr || s->audio == nullptr)
        return nullptr;
    const auto& a = *s->audio;
    const int n = a.getNumSamples();
    std::vector<std::uint8_t> out(static_cast<std::size_t>((n + peakStep - 1) / peakStep));
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const int from = static_cast<int>(i) * peakStep;
        const int count = std::min(peakStep, n - from);
        float peak = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            peak = std::max(peak, a.getMagnitude(ch, from, count));
        // The square root, so quiet playing still shows.
        out[i] = static_cast<std::uint8_t>(std::clamp(std::sqrt(peak) * 255.0f, 0.0f, 255.0f));
    }
    return &(peakCache[id] = std::move(out));
}

std::string Session::takeMessage()
{
    auto m = std::move(message);
    message.clear();
    return m;
}

} // namespace openrig::recorder
