#include "app/commands/AppCommands.h"

#include "app/AppCore.h"
#include "app/AudioSetup.h"
#include "dsp/Level.h"

#include <algorithm>
#include <cmath>

namespace openrig {

using nlohmann::json;

namespace {
// Fewer digits than a float has: these lists go to the page 30 times a second.
json rounded(const std::vector<float>& values, float perUnit)
{
    auto list = json::array();
    for (const float v : values)
        list.push_back(static_cast<int>(std::clamp(v, -1000.0f, 1000.0f) * perUnit + (v < 0.0f ? -0.5f : 0.5f)));
    return list;
}
} // namespace

AppCommands::AppCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
{
    table.add("getSettings", this, &AppCommands::getSettings);
    table.add("setSetting", this, &AppCommands::setSetting);
    table.add("getAudio", [this](const json& args) { return audio("getAudio", args); });
    table.add("setAudio", [this](const json& args) { return audio("setAudio", args); });
    table.add("setTunerView", this, &AppCommands::setTunerView);
    table.add("getTunerSettings", this, &AppCommands::getTunerSettings);
    table.add("setTunerSettings", this, &AppCommands::setTunerSettings);
    table.add("setScope", this, &AppCommands::setScope);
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
    if (key == "interfaceInputDbu" && !value.is_null() &&
        (!value.is_number() || value.get<double>() < dsp::quietestInterfaceDbu ||
         value.get<double>() > dsp::loudestInterfaceDbu))
        return fail("An interface's input level is between 0 and 30 dBu");
    ctx.settings.set(key, value);
    // Preferences the engine acts on.
    if (key == "cabBypass" && value.is_boolean())
        core.session().setCabsBypassed(value.get<bool>());
    else if (key == "cabLink" && value.is_boolean())
        core.session().setCabLink(value.get<bool>());
    else if (key == "interfaceInputDbu")
        core.setInterfaceInputDbu(value.is_null() ? std::nullopt : std::optional(value.get<double>()));
    else if (key == "tempoSource" && value.is_string())
        core.session().setTempoFromPreset(value.get<std::string>() == "preset");
    return ok();
}

json AppCommands::audio(const std::string& command, const json& args)
{
    auto* audio = core.audioSetup();
    if (audio == nullptr)
        return fail("The host owns the audio settings");
    std::string error;
    if (command == "setAudio")
        error = audio->apply(args);
    auto state = audio->state();
    // The rig's own delay, which the host (here, nobody) would make up for.
    state["rigLatency"] = core.latencySamples();
    if (!error.empty())
        return {{"ok", false}, {"error", error}, {"audio", std::move(state)}};
    return ok({{"audio", std::move(state)}});
}

json AppCommands::setTunerView(const json& args)
{
    core.tuner().setWatched(args.value("open", false));
    return ok();
}

json AppCommands::getTunerSettings(const json& args) { return ok({{"settings", core.tuner().settings().toJson()}}); }

json AppCommands::setTunerSettings(const json& args)
{
    core.setTunerSettings(engine::TunerSettings::fromJson(args));
    return ok({{"settings", core.tuner().settings().toJson()}});
}

json AppCommands::setScope(const json& args)
{
    const auto view = stringArg(args, "view");
    if (view != "wave" && view != "spectrum" && view != "off")
        return fail("The scope shows a wave or a spectrum");
    scopeSpectrum = view == "spectrum";
    if (const auto ms = args.find("ms"); ms != args.end() && ms->is_number())
        scopeMs = std::clamp(ms->get<double>(), 5.0, 50.0);
    core.scope().setWatched(view != "off");
    return ok();
}

json AppCommands::setTempo(const json& args)
{
    core.session().setTempo(args.value("bpm", core.session().tempo()));
    return ok({{"tempo", core.session().tempo()}});
}

json AppCommands::tapTempo(const json& args)
{
    core.session().tapTempo(juce::Time::getMillisecondCounterHiRes());
    return ok({{"tempo", core.session().tempo()}});
}

json AppCommands::tuner() const
{
    const auto r = core.tuner().reading();
    json t{{"on", core.tunerOn()},
           {"mute", core.tunerMuted()},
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

json AppCommands::scope()
{
    auto& tap = core.scope();
    json s{{"view", scopeSpectrum ? "spectrum" : "wave"},
           {"running", tap.isRunning(juce::Time::getMillisecondCounterHiRes() * 0.001)}};
    if (scopeSpectrum)
    {
        const auto spectrum = tap.spectrum();
        s["in"] = rounded(spectrum.in, 10.0f); // tenths of a dB
        s["out"] = rounded(spectrum.out, 10.0f);
        s["hz"] = {engine::Scope::lowestHz, engine::Scope::highestHz};
        return s;
    }
    // With the selected recorder track's rig off, the guitar passes straight through.
    const auto wave = tap.wave(scopeMs, core.recorder().monitorDry() ? 0 : core.latencySamples());
    s["in"] = rounded(wave.in, 10000.0f); // ten-thousandths of full scale
    s["out"] = rounded(wave.out, 10000.0f);
    s["shift"] = wave.shift;
    s["ms"] = scopeMs;
    return s;
}

} // namespace openrig
