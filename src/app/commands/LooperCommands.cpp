#include "app/commands/LooperCommands.h"

#include "plugin/PluginProcessor.h"
#include "recorder/AudioFiles.h"

#include <map>
#include <optional>

namespace openrig {

using nlohmann::json;

LooperCommands::LooperCommands(CommandContext& context, CommandTable& table)
    : ctx(context), processor(context.processor)
{
    table.add("looperEnable", this, &LooperCommands::enable);
    table.add("looper", this, &LooperCommands::transport);
    table.add("setLooper", this, &LooperCommands::set);
    table.add("exportLoop", this, &LooperCommands::exportLoop);
}

json LooperCommands::enable(const json& args)
{
    // The settings the user left it with; the buffers on first use.
    const auto saved = ctx.settings.all().value("looper", json::object());
    if (auto max = saved.find("maxSeconds");
        max != saved.end() && max->is_number() && !processor.looperEngine().hasStorage())
        processor.setLooperMaxSeconds(max->get<double>());
    processor.enableLooper();
    apply(saved);
    return ok({{"looper", state()}});
}

json LooperCommands::transport(const json& args)
{
    static const std::map<std::string, engine::Looper::Op> ops{
        {"press", engine::Looper::Op::Press},      {"stop", engine::Looper::Op::Stop},
        {"undo", engine::Looper::Op::Undo},        {"redo", engine::Looper::Op::Redo},
        {"clear", engine::Looper::Op::Clear},      {"clearAll", engine::Looper::Op::ClearAll},
        {"playAll", engine::Looper::Op::PlayAll},  {"stopAll", engine::Looper::Op::StopAll},
        {"playStop", engine::Looper::Op::PlayStop}};
    const auto op = ops.find(stringArg(args, "op"));
    if (op == ops.end())
        return fail("Unknown looper command");
    if (!processor.looperEngine().hasStorage())
        return fail("The looper isn't on");
    processor.looperEngine().post({op->second, static_cast<std::int8_t>(std::clamp(intArg(args, "track"), 0, 1))});
    return ok();
}

json LooperCommands::set(const json& args)
{
    if (auto max = args.find("maxSeconds"); max != args.end() && max->is_number())
        processor.setLooperMaxSeconds(max->get<double>());
    apply(args);
    auto saved = ctx.settings.all().value("looper", json::object());
    if (!saved.is_object())
        saved = json::object();
    for (const auto& [key, value] : args.items())
        saved[key] = value;
    ctx.settings.set("looper", saved);
    return ok({{"looper", state()}});
}

json LooperCommands::exportLoop(const json& args)
{
    const auto which = args.value("which", std::string("mix"));
    const auto& looper = processor.looperEngine();
    auto audio = which == "mix" ? looper.renderMix() : looper.render(which == "2" ? 1 : 0);
    if (audio.getNumSamples() == 0)
        return fail("There's no loop to export (or one is still recording)");
    if (!ctx.fileChooser)
        return fail("No file dialog");
    const double rate = looper.status().sampleRate;
    const auto name = std::string(which == "mix" ? "Loop Mix" : "Loop Track " + which) + ".wav";
    ctx.fileChooser("Export loop", "*.wav;*.aif;*.aiff", name, [this, audio, rate](const std::string& path) {
        if (path.empty())
            return;
        std::string error;
        if (!writeAudioFile(juce::File(juce::String(path)), audio, rate, 24, error))
            ctx.pendingError = error;
    });
    return ok();
}

json LooperCommands::state()
{
    auto& looper = processor.looperEngine();
    const auto s = looper.status();
    auto& cfg = looper.settings();
    auto tracks = json::array();
    for (int k = 0; k < engine::Looper::numTracks; ++k)
    {
        const auto& t = s.tracks[static_cast<std::size_t>(k)];
        tracks.push_back(
            {{"state", engine::looperStateName(t.state)},
             {"mode", t.mode == engine::Looper::Mode::RecOdPlay ? "recOdPlay" : "recPlayOd"},
             {"length", t.length / s.sampleRate},
             {"position", t.position / s.sampleRate},
             {"canUndo", t.canUndo},
             {"canRedo", t.canRedo},
             {"stopPending", t.stopPending},
             {"peak", looper.takePeak(k)},
             {"volume", t.volume}});
    }
    return {{"ready", s.ready},
            {"tracks", std::move(tracks)},
            {"cycle", s.cycle / s.sampleRate},
            {"beat", s.beat},
            {"beatCount", s.beatCount},
            {"countIn", s.countInBeats},
            {"loopBpm", s.loopBpm},
            {"maxSeconds", processor.looperMaxSeconds()},
            {"master", cfg.master.load()},
            {"stopMode", cfg.stopMode.load() == 0 ? "atEnd" : "sudden"},
            {"metronome", cfg.metronome.load()},
            {"metronomeMute", cfg.metronomeMute.load()},
            {"metronomeVolume", cfg.metronomeVolume.load()},
            {"countInBars", cfg.countInBars.load()},
            {"beatsPerBar", cfg.beatsPerBar.load()}};
}

void LooperCommands::apply(const json& j)
{
    auto& cfg = processor.looperEngine().settings();
    const auto num = [&](const char* key) -> std::optional<double> {
        const auto it = j.find(key);
        if (it != j.end() && it->is_number())
            return it->get<double>();
        if (it != j.end() && it->is_boolean())
            return it->get<bool>() ? 1.0 : 0.0;
        return std::nullopt;
    };
    if (auto v = j.find("volume"); v != j.end() && v->is_array())
        for (std::size_t k = 0; k < std::min<std::size_t>(v->size(), engine::Looper::numTracks); ++k)
            if ((*v)[k].is_number())
                cfg.volume[k] = std::clamp((*v)[k].get<float>(), 0.0f, 2.0f);
    if (auto m = j.find("modes"); m != j.end() && m->is_array())
        for (std::size_t k = 0; k < std::min<std::size_t>(m->size(), engine::Looper::numTracks); ++k)
            if ((*m)[k].is_string())
                cfg.mode[k] = static_cast<std::uint8_t>(
                    (*m)[k] == "recPlayOd" ? engine::Looper::Mode::RecPlayOd : engine::Looper::Mode::RecOdPlay);
    if (auto s = j.find("stopMode"); s != j.end() && s->is_string())
        cfg.stopMode = static_cast<std::uint8_t>(*s == "sudden" ? 1 : 0);
    if (auto v = num("master"))
        cfg.master = std::clamp(static_cast<float>(*v), 0.0f, 2.0f);
    if (auto v = num("metronome"))
        cfg.metronome = *v > 0.5;
    if (auto v = num("metronomeMute"))
        cfg.metronomeMute = *v > 0.5;
    if (auto v = num("metronomeVolume"))
        cfg.metronomeVolume = std::clamp(static_cast<float>(*v), 0.0f, 1.0f);
    if (auto v = num("countInBars"))
        cfg.countInBars = std::clamp(static_cast<int>(*v), 0, 2);
    if (auto v = num("beatsPerBar"))
        cfg.beatsPerBar = std::clamp(static_cast<int>(*v), 1, 12);
}

} // namespace openrig
