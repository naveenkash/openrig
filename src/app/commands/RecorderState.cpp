// What the recorder's commands and events report: the project and the transport.
#include "app/commands/RecorderCommands.h"

#include "plugin/PluginProcessor.h"
#include "recorder/Session.h"

#include <cmath>
#include <set>

namespace openrig {

using nlohmann::json;

json RecorderCommands::project() const
{
    auto& session = *processor.recorderSession();
    const auto& doc = session.project();
    const auto region = [](const recorder::Region& r) {
        return json{{"start", r.start}, {"end", r.end}, {"on", r.on}};
    };
    auto tracks = json::array();
    std::set<std::string> used;
    for (const auto& t : doc.tracks)
    {
        auto clips = json::array();
        for (const auto& c : t.clips)
        {
            clips.push_back(recorder::Project::clipJson(c));
            used.insert(c.source);
        }
        const auto rigName =
            t.rig.is_object()
                ? t.rig.value("preset", json::object()).value("info", json::object()).value("name", std::string())
                : std::string();
        tracks.push_back(
            {{"name", t.name},
             {"volumeDb", t.volumeDb},
             {"pan", t.pan},
             {"mute", t.mute},
             {"solo", t.solo},
             {"arm", t.arm},
             {"input", recorder::Project::inputName(t.input)},
             {"eq", t.eq},
             {"rigBypass", t.rigBypass},
             {"rigName", rigName.empty() ? "Untitled Rig" : rigName},
             {"clips", std::move(clips)}});
    }
    auto sources = json::object();
    for (const auto& id : used)
        if (const auto* s = doc.source(id))
            sources[id] = {{"name", s->name},
                           {"length", s->length()},
                           {"channels", s->audio != nullptr ? s->audio->getNumChannels() : 1}};
    const auto& st = doc.settings;
    return {
        {"name", doc.name},
        {"modified", session.modified()},
        {"saved", session.folder() != juce::File()},
        {"folder", session.folder().getFullPathName().toStdString()},
        {"sampleRate", doc.sampleRate},
        {"rateOk", session.rateMatches()},
        {"deviceRate", processor.getSampleRate()},
        {"tempo", doc.tempo},
        {"beatsPerBar", doc.beatsPerBar},
        {"selected", doc.selected},
        {"loop", region(doc.loop)},
        {"punch", region(doc.punch)},
        {"settings",
         {{"metronome", st.metronome},
          {"metronomeVolume", st.metronomeVolume},
          {"countInBars", st.countInBars},
          {"speed", st.speed},
          {"pitch", st.pitch},
          {"masterDb", st.masterDb},
          {"returnToStart", st.returnToStart},
          {"snap", st.snap}}},
        {"tracks", std::move(tracks)},
        {"sources", std::move(sources)},
        {"length", doc.length()},
        {"canUndo", doc.canUndo()},
        {"canRedo", doc.canRedo()},
        {"undoLabel", doc.undoLabel()},
        {"redoLabel", doc.redoLabel()},
        {"hasClipboard", doc.hasClipboard()}};
}

json RecorderCommands::meters()
{
    auto& session = *processor.recorderSession();
    auto& engine = processor.recorderEngine();
    const auto s = engine.status();
    auto peaks = json::array();
    auto frozen = json::array();
    for (int k = 0; k < recorder::numTracks; ++k)
    {
        peaks.push_back(engine.takePeak(k));
        frozen.push_back(std::round(session.frozen(k) * 100.0f) / 100.0f);
    }
    return {{"transport", recorder::transportName(s.transport)},
            {"recording", s.recording},
            {"practice", s.practice},
            {"position", s.position},
            {"countIn", s.countIn},
            {"beat", s.beat},
            {"beatCount", s.beatCount},
            {"peaks", std::move(peaks)},
            {"frozen", std::move(frozen)}};
}

} // namespace openrig
