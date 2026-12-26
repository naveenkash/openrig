#include "app/commands/RecorderCommands.h"

#include "app/AppCore.h"
#include "recorder/AudioFiles.h"
#include "recorder/Session.h"

namespace openrig {

using nlohmann::json;

namespace {

int trackArg(const json& args, const recorder::Project& doc)
{
    return std::clamp(args.value("track", doc.selected), 0, recorder::numTracks - 1);
}
std::uint32_t clipArg(const json& args) { return args.value("clip", 0u); }
std::int64_t position(const json& args, const char* key)
{
    return std::max<std::int64_t>(0, args.value(key, std::int64_t{0}));
}

} // namespace

RecorderCommands::RecorderCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
{
    table.add("recorderEnable", this, &RecorderCommands::enable);
    table.add("recorderKeep", this, &RecorderCommands::keep);
    const auto add = [&](const char* name, json (RecorderCommands::*command)(const json&)) {
        table.add(name, [this, command](const json& args) {
            return core.recorderSession() != nullptr ? (this->*command)(args) : fail("The recorder isn't on");
        });
    };
    add("recorderView", &RecorderCommands::setView);
    add("recorder", &RecorderCommands::transport);
    add("recorderSet", &RecorderCommands::set);
    add("recorderTrack", &RecorderCommands::setTrack);
    add("recorderSelect", &RecorderCommands::select);
    add("recorderEdit", &RecorderCommands::edit);
    add("recorderPeaks", &RecorderCommands::peaks);
    add("recorderNew", &RecorderCommands::newProject);
    add("recorderOpen", &RecorderCommands::open);
    add("recorderSave", &RecorderCommands::save);
    add("recorderImport", &RecorderCommands::importFile);
    add("recorderUploadBegin", &RecorderCommands::uploadBegin);
    add("recorderUploadChunk", &RecorderCommands::uploadChunk);
    add("recorderUploadEnd", &RecorderCommands::uploadEnd);
    add("recorderBounce", &RecorderCommands::bounce);
    add("recorderUndo", &RecorderCommands::undo);
    add("recorderRedo", &RecorderCommands::redo);
}

json RecorderCommands::enable(const json& args)
{
    const bool fresh = core.recorderSession() == nullptr;
    auto& session = core.enableRecorder();
    if (fresh)
    {
        // Carry on with the last project.
        const auto last = ctx.settings.all().value("recorder.lastProject", std::string());
        const auto file = juce::File(juce::String(last)).getChildFile("project.json");
        std::string error;
        if (!last.empty() && juce::File::isAbsolutePath(juce::String(last)) && file.existsAsFile() &&
            !session.open(file, error))
            ctx.pendingError = "Couldn't reopen the last project: " + error;
    }
    session.setViewOpen(true);
    sentRevision = session.revision();
    return ok({{"project", project()}});
}

json RecorderCommands::keep(const json& args)
{
    if (core.recorder().status().recording)
        return fail("You're already recording this");
    auto take = recorder::takeFrom(core.takeMemory().recallNew(), core.sampleRate());
    if (!take)
        return fail("There's nothing new to keep: play something first");
    // Reopening the last project loads its rig: keep the one this was played with.
    const auto rig = core.session().captureTrackRig();
    enable(args);
    const auto clip = core.recorderSession()->keep(std::move(*take), core.sampleRate(), rig);
    core.takeMemory().markKept();
    sentRevision = core.recorderSession()->revision();
    return ok({{"clip", clip}, {"project", project()}});
}

json RecorderCommands::setView(const json& args)
{
    auto& session = *core.recorderSession();
    session.setViewOpen(args.value("open", false));
    return ok();
}

json RecorderCommands::transport(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    static const std::map<std::string, recorder::Recorder::Op> ops{
        {"play", recorder::Recorder::Op::Play},     {"stop", recorder::Recorder::Op::Stop},
        {"record", recorder::Recorder::Op::Record}, {"playStop", recorder::Recorder::Op::PlayStop},
        {"rewind", recorder::Recorder::Op::Rewind}, {"locate", recorder::Recorder::Op::Locate}};
    const auto op = ops.find(stringArg(args, "op"));
    if (op == ops.end())
        return fail("Unknown transport command");
    if (!session.rateMatches())
        return fail("The project is at " + juce::String(doc.sampleRate / 1000.0, 1).toStdString() +
                    " kHz: set the audio device to that rate to play it");
    core.recorder().post({op->second, position(args, "position")});
    return ok();
}

json RecorderCommands::set(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    const auto region = [&](const char* key, recorder::Region& r) {
        if (const auto it = args.find(key); it != args.end() && it->is_object())
        {
            r.start = std::max<std::int64_t>(0, it->value("start", r.start));
            r.end = std::max<std::int64_t>(r.start, it->value("end", r.end));
            r.on = it->value("on", r.on) && r.valid();
        }
    };
    region("loop", doc.loop);
    region("punch", doc.punch);
    auto& st = doc.settings;
    st.metronome = args.value("metronome", st.metronome);
    st.metronomeVolume = std::clamp(args.value("metronomeVolume", st.metronomeVolume), 0.0f, 1.0f);
    st.countInBars = std::clamp(args.value("countInBars", st.countInBars), 0, 2);
    st.speed = std::clamp(args.value("speed", st.speed), 0.5f, 2.0f);
    st.pitch = std::clamp(args.value("pitch", st.pitch), -12.0f, 12.0f);
    st.masterDb = std::clamp(args.value("masterDb", st.masterDb), -60.0f, 6.0f);
    st.returnToStart = args.value("returnToStart", st.returnToStart);
    st.snap = args.value("snap", st.snap);
    doc.beatsPerBar = std::clamp(args.value("beatsPerBar", doc.beatsPerBar), 1, 12);
    if (args.contains("name") && args["name"].is_string())
        doc.name = juce::String(args["name"].get<std::string>()).trim().substring(0, 80).toStdString();
    session.changed();
    return ok();
}

json RecorderCommands::setTrack(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    auto& t = doc.tracks[static_cast<std::size_t>(trackArg(args, doc))];
    if (const auto it = args.find("name"); it != args.end() && it->is_string())
    {
        const auto name = juce::String(it->get<std::string>()).trim().substring(0, 40);
        if (name.isNotEmpty())
            t.name = name.toStdString();
    }
    t.volumeDb = std::clamp(args.value("volumeDb", t.volumeDb), -60.0f, 6.0f);
    t.pan = std::clamp(args.value("pan", t.pan), -1.0f, 1.0f);
    t.mute = args.value("mute", t.mute);
    t.solo = args.value("solo", t.solo);
    t.arm = args.value("arm", t.arm);
    t.rigBypass = args.value("rigBypass", t.rigBypass);
    if (const auto it = args.find("input"); it != args.end() && it->is_string())
        t.input = recorder::Project::inputFromName(it->get<std::string>());
    if (const auto it = args.find("eq"); it != args.end() && it->is_array())
        for (std::size_t b = 0; b < std::min<std::size_t>(3, it->size()); ++b)
            if ((*it)[b].is_number())
                t.eq[b] = std::clamp((*it)[b].get<float>(), -15.0f, 15.0f);
    session.changed();
    return ok();
}

json RecorderCommands::select(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    session.selectTrack(trackArg(args, doc));
    return ok();
}

json RecorderCommands::edit(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    const auto op = stringArg(args, "op");
    std::vector<std::uint32_t> ids;
    if (const auto it = args.find("clips"); it != args.end() && it->is_array())
        for (const auto& id : *it)
            if (id.is_number_unsigned())
                ids.push_back(id.get<std::uint32_t>());
    if (op == "copy")
        return doc.copy(ids) ? ok() : fail("Nothing selected to copy");
    static const std::map<std::string, std::string> labels{
        {"move", "Move Clip"},      {"trim", "Trim Clip"}, {"split", "Split Clip"},
        {"delete", "Delete"},       {"gain", "Clip Gain"}, {"fades", "Fades"},
        {"duplicate", "Duplicate"}, {"cut", "Cut"},        {"paste", "Paste"}};
    const auto label = labels.find(op);
    if (label == labels.end())
        return fail("Unknown edit");
    doc.checkpoint(label->second);
    json extra = json::object();
    if (!applyEdit(op, ids, args, extra))
    {
        doc.discardCheckpoint();
        return fail("That edit can't be made here");
    }
    session.changed();
    return ok(extra);
}

json RecorderCommands::peaks(const json& args)
{
    auto& session = *core.recorderSession();
    const auto* peaks = session.peaks(stringArg(args, "source"));
    if (peaks == nullptr)
        return fail("No such audio");
    return ok({{"step", recorder::Session::peakStep},
               {"peaks", juce::Base64::toBase64(peaks->data(), peaks->size()).toStdString()}});
}

json RecorderCommands::newProject(const json& args)
{
    auto& session = *core.recorderSession();
    session.newProject();
    return ok();
}

json RecorderCommands::open(const json& args)
{
    if (!ctx.fileChooser)
        return fail("No file dialog");
    ctx.fileChooser("Open a project", "project.json", {}, [this](const std::string& path) {
        auto* s = core.recorderSession();
        if (path.empty() || s == nullptr)
            return;
        std::string error;
        if (!s->open(juce::File(juce::String(path)), error))
            ctx.pendingError = error;
        else
            rememberProject();
    });
    return ok();
}

json RecorderCommands::save(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    if (session.folder() != juce::File() && !args.value("as", false))
    {
        std::string error;
        if (!session.save(session.folder(), error))
            return fail(error);
        rememberProject();
        return ok();
    }
    if (!ctx.fileChooser)
        return fail("No file dialog");
    recorder::Session::defaultFolder().createDirectory();
    const auto suggested = recorder::Session::defaultFolder().getChildFile(juce::String(doc.name)).getFullPathName();
    ctx.fileChooser("Save the project as", "*", suggested.toStdString(), [this](const std::string& path) {
        auto* s = core.recorderSession();
        if (path.empty() || s == nullptr)
            return;
        // The chosen name becomes the project's folder.
        auto file = juce::File(juce::String(path));
        const auto folder = file.getParentDirectory().getChildFile(file.getFileNameWithoutExtension());
        std::string error;
        if (!s->save(folder, error))
            ctx.pendingError = error;
        else
            rememberProject();
    });
    return ok();
}

json RecorderCommands::importFile(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    if (!ctx.fileChooser)
        return fail("No file dialog");
    const int track = trackArg(args, doc);
    const auto at = position(args, "at");
    ctx.fileChooser(
        "Import audio", "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a", {}, [this, track, at](const std::string& path) {
            auto* s = core.recorderSession();
            std::string error;
            if (!path.empty() && s != nullptr && !s->import(juce::File(juce::String(path)), track, at, error))
                ctx.pendingError = error;
        });
    return ok();
}

json RecorderCommands::uploadBegin(const json& args)
{
    auto name = juce::File::createLegalFileName(juce::String(stringArg(args, "name")));
    if (name.isEmpty())
        name = "audio.wav";
    const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("OpenRig Imports");
    dir.createDirectory();
    const auto token = std::to_string(++uploadCount);
    const auto file = dir.getChildFile(juce::String(token) + "-" + name);
    file.deleteFile();
    uploads[token] = file;
    return ok({{"token", token}});
}

json RecorderCommands::uploadChunk(const json& args)
{
    const auto it = uploads.find(stringArg(args, "token"));
    if (it == uploads.end())
        return fail("Unknown upload");
    juce::MemoryOutputStream decoded;
    if (!juce::Base64::convertFromBase64(decoded, juce::String(stringArg(args, "data"))))
        return fail("The file didn't arrive intact");
    if (it->second.getSize() + static_cast<juce::int64>(decoded.getDataSize()) > 1024ll * 1024 * 1024)
        return fail("The file is over 1 GB");
    if (!it->second.appendData(decoded.getData(), decoded.getDataSize()))
        return fail("Can't write a temporary file");
    return ok();
}

json RecorderCommands::uploadEnd(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    const auto it = uploads.find(stringArg(args, "token"));
    if (it == uploads.end())
        return fail("Unknown upload");
    const auto file = it->second;
    uploads.erase(it);
    std::string error;
    const bool imported = session.import(file, trackArg(args, doc), position(args, "at"), error);
    file.deleteFile();
    return imported ? ok() : fail(error);
}

json RecorderCommands::bounce(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    std::string error;
    auto mix = session.bounce(error);
    if (mix.getNumSamples() == 0)
        return fail(error);
    if (!ctx.fileChooser)
        return fail("No file dialog");
    const bool aiff = args.value("format", std::string("wav")) == "aiff";
    const int bits = args.value("bits", 24);
    const auto name = (doc.name.empty() ? std::string("Mix") : doc.name + " Mix") + (aiff ? ".aif" : ".wav");
    const double rate = doc.sampleRate;
    ctx.fileChooser("Bounce the mix", aiff ? "*.aif;*.aiff" : "*.wav", name,
                    [this, mix = std::move(mix), rate, bits](const std::string& path) {
                        if (path.empty())
                            return;
                        std::string problem;
                        if (!writeAudioFile(juce::File(juce::String(path)), mix, rate, bits, problem))
                            ctx.pendingError = problem;
                    });
    return ok();
}

json RecorderCommands::undo(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    if (!doc.undo())
        return fail("Nothing to undo");
    session.changed();
    return ok();
}

json RecorderCommands::redo(const json& args)
{
    auto& session = *core.recorderSession();
    auto& doc = session.project();
    if (!doc.redo())
        return fail("Nothing to redo");
    session.changed();
    return ok();
}

bool RecorderCommands::applyEdit(const std::string& op, const std::vector<std::uint32_t>& ids, const json& args,
                                 json& extra)
{
    auto& doc = core.recorderSession()->project();
    bool done = false;
    if (op == "move")
        done = doc.move(clipArg(args), trackArg(args, doc), position(args, "start"));
    else if (op == "trim")
    {
        std::optional<std::int64_t> start, end;
        if (args.contains("start"))
            start = position(args, "start");
        if (args.contains("end"))
            end = position(args, "end");
        done = doc.trim(clipArg(args), start, end);
    }
    else if (op == "split")
    {
        std::uint32_t right = 0;
        done = doc.split(clipArg(args), position(args, "at"), &right);
        extra["clip"] = right;
    }
    else if (op == "delete")
        for (const auto id : ids)
            done = doc.remove(id) || done;
    else if (op == "gain")
        done = doc.setGain(clipArg(args), args.value("db", 0.0f));
    else if (op == "fades")
    {
        std::optional<std::int64_t> in, out;
        std::optional<recorder::FadeCurve> curve;
        if (args.contains("fadeIn"))
            in = position(args, "fadeIn");
        if (args.contains("fadeOut"))
            out = position(args, "fadeOut");
        if (const auto it = args.find("curve"); it != args.end() && it->is_string())
            curve = recorder::Project::curveFromName(it->get<std::string>());
        done = doc.setFades(clipArg(args), in, out, curve);
    }
    else if (op == "duplicate")
    {
        const auto id = doc.duplicate(clipArg(args));
        done = id != 0;
        extra["clip"] = id;
    }
    else if (op == "cut")
        done = doc.cut(ids);
    else if (op == "paste")
    {
        const auto pasted = doc.paste(trackArg(args, doc), position(args, "at"));
        done = !pasted.empty();
        extra["clips"] = pasted;
    }
    return done;
}

std::optional<json> RecorderCommands::changed()
{
    auto* session = core.recorderSession();
    if (session == nullptr || session->revision() == sentRevision)
        return std::nullopt;
    sentRevision = session->revision();
    return project();
}

void RecorderCommands::rememberProject()
{
    if (auto* session = core.recorderSession(); session != nullptr && session->folder() != juce::File())
        ctx.settings.set("recorder.lastProject", session->folder().getFullPathName().toStdString());
}

} // namespace openrig
