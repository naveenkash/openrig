#include "app/commands/MidiCommands.h"

#include "app/AppCore.h"

namespace openrig {

using nlohmann::json;

MidiCommands::MidiCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
{
    table.add("getMidi", this, &MidiCommands::get);
    table.add("setMidi", this, &MidiCommands::set);
    table.add("midiLearn", this, &MidiCommands::learn);
    table.add("cancelMidiLearn", this, &MidiCommands::cancelLearn);
}

json MidiCommands::get(const json& args)
{
    sentRevision = core.midi().revision();
    return ok({{"midi", state()}});
}

json MidiCommands::set(const json& args)
{
    if (args.contains("global") || args.contains("programs") || args.contains("programChannel") ||
        args.contains("live"))
    {
        auto current = core.midi().setup().toJson();
        for (const char* key : {"global", "programs", "programChannel", "live"})
            if (args.contains(key))
                current[key] = args[key];
        core.midi().setSetup(engine::MidiSetup::fromJson(current));
    }
    if (args.contains("preset"))
        core.midi().setPresetBindings(engine::bindingsFromJson(args["preset"]), "Edit MIDI");
    if (args.contains("automation"))
        core.hostParameters().setBindings(engine::hostBindingsFromJson(args["automation"]), "Edit Automation");
    return ok({{"midi", state()}});
}

json MidiCommands::learn(const json& args)
{
    engine::MidiBinding b;
    if (!engine::fromJson(args.value("binding", json::object()), b))
        return fail("Unknown MIDI target");
    core.midi().startLearn(args.value("scope", std::string("preset")) == "global", b);
    return ok();
}

json MidiCommands::cancelLearn(const json& args)
{
    core.midi().cancelLearn();
    return ok();
}

json MidiCommands::state() const
{
    auto j = core.midi().setup().toJson();
    j["preset"] = engine::toJson(core.session().rig().midiBindings());
    j["automation"] = engine::toJson(core.session().rig().hostBindings());
    // Only a plugin has a host to automate it.
    j["hosted"] = !core.isStandalone();
    j["learning"] = core.midi().learning();
    return j;
}

std::optional<json> MidiCommands::changed()
{
    if (core.midi().revision() == sentRevision)
        return std::nullopt;
    sentRevision = core.midi().revision();
    return state();
}

} // namespace openrig
