#include "app/commands/AppCommands.h"

#include "app/AudioSetup.h"
#include "plugin/PluginProcessor.h"

#include <cmath>

namespace openrig {

using nlohmann::json;

AppCommands::AppCommands(CommandContext& context, CommandTable& table) : ctx(context), processor(context.processor)
{
    table.add("getSettings", this, &AppCommands::getSettings);
    table.add("setSetting", this, &AppCommands::setSetting);
    table.add("getAudio", [this](const json& args) { return audio("getAudio", args); });
    table.add("setAudio", [this](const json& args) { return audio("setAudio", args); });
    table.add("setTunerView", this, &AppCommands::setTunerView);
    table.add("getTunerSettings", this, &AppCommands::getTunerSettings);
    table.add("setTunerSettings", this, &AppCommands::setTunerSettings);
    table.add("setTempo", this, &AppCommands::setTempo);
    table.add("tapTempo", this, &AppCommands::tapTempo);
}

json AppCommands::getSettings(const json& args) { return ok({{"settings", ctx.settings.all()}}); }

json AppCommands::setSetting(const json& args)
{
    const auto key = args.value("key", std::string());
    if (key.empty() || !args.contains("value"))
        return fail("setSetting needs a key and a value");
    const auto& value = args["value"];
    ctx.settings.set(key, value);
    // Preferences the engine acts on.
    if (key == "cabBypass" && value.is_boolean())
        processor.setCabsBypassed(value.get<bool>());
    else if (key == "cabLink" && value.is_boolean())
        processor.setCabLink(value.get<bool>());
    else if (key == "tempoSource" && value.is_string())
        processor.setTempoFromPreset(value.get<std::string>() == "preset");
    return ok();
}

json AppCommands::audio(const std::string& command, const json& args)
{
    auto* audio = processor.audioSetup();
    if (audio == nullptr)
        return fail("The host owns the audio settings");
    std::string error;
    if (command == "setAudio")
        error = audio->apply(args);
    auto state = audio->state();
    // The rig's own delay, which the host (here, nobody) would make up for.
    state["rigLatency"] = processor.getLatencySamples();
    if (!error.empty())
        return {{"ok", false}, {"error", error}, {"audio", std::move(state)}};
    return ok({{"audio", std::move(state)}});
}

json AppCommands::setTunerView(const json& args)
{
    processor.tuner().setWatched(args.value("open", false));
    return ok();
}

json AppCommands::getTunerSettings(const json& args)
{
    return ok({{"settings", processor.tuner().settings().toJson()}});
}

json AppCommands::setTunerSettings(const json& args)
{
    processor.setTunerSettings(engine::TunerSettings::fromJson(args));
    return ok({{"settings", processor.tuner().settings().toJson()}});
}

json AppCommands::setTempo(const json& args)
{
    processor.setAppTempo(args.value("bpm", processor.appTempo()));
    return ok({{"tempo", processor.appTempo()}});
}

json AppCommands::tapTempo(const json& args)
{
    processor.tapTempo(juce::Time::getMillisecondCounterHiRes());
    return ok({{"tempo", processor.appTempo()}});
}

json AppCommands::tuner() const
{
    const auto r = processor.tuner().reading();
    json t{{"on", processor.tunerOn()},
           {"mute", processor.tunerMuted()},
           {"active", r.active},
           {"pitched", r.pitched},
           {"level", r.level}};
    if (r.pitched)
    {
        t["hz"] = r.hz;
        t["note"] = r.note.name;
        t["octave"] = r.note.octave;
        t["cents"] = r.note.cents;
        t["target"] = r.note.targetHz;
        auto strobe = json::array();
        for (const float v : r.strobe)
            strobe.push_back(std::round(v * 1000.0f) / 1000.0f);
        t["strobe"] = std::move(strobe);
    }
    return t;
}

} // namespace openrig
