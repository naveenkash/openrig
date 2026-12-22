#include "app/commands/MidiCommands.h"

#include "plugin/PluginProcessor.h"

namespace openrig {

using nlohmann::json;

MidiCommands::MidiCommands(CommandContext& context, CommandTable& table) : ctx(context), processor(context.processor)
{
    table.add("getMidi", this, &MidiCommands::get);
    table.add("setMidi", this, &MidiCommands::set);
    table.add("midiLearn", this, &MidiCommands::learn);
    table.add("cancelMidiLearn", this, &MidiCommands::cancelLearn);
}

json MidiCommands::get(const json& args)
{
    sentRevision = processor.midiRevision();
    return ok({{"midi", state()}});
}

json MidiCommands::set(const json& args)
{
    if (args.contains("global") || args.contains("programs") || args.contains("programChannel") ||
        args.contains("live"))
    {
        auto current = processor.midiSetup().toJson();
        for (const char* key : {"global", "programs", "programChannel", "live"})
            if (args.contains(key))
                current[key] = args[key];
        processor.setMidiSetup(engine::MidiSetup::fromJson(current));
    }
    if (args.contains("preset"))
        processor.setPresetMidi(engine::bindingsFromJson(args["preset"]), "Edit MIDI");
    if (args.contains("automation"))
        processor.setHostBindings(engine::hostBindingsFromJson(args["automation"]), "Edit Automation");
    return ok({{"midi", state()}});
}

json MidiCommands::learn(const json& args)
{
    engine::MidiBinding b;
    if (!engine::fromJson(args.value("binding", json::object()), b))
        return fail("Unknown MIDI target");
    processor.startMidiLearn(args.value("scope", std::string("preset")) == "global", b);
    return ok();
}

json MidiCommands::cancelLearn(const json& args)
{
    processor.cancelMidiLearn();
    return ok();
}

json MidiCommands::state() const
{
    auto j = processor.midiSetup().toJson();
    j["preset"] = engine::toJson(processor.rig().midiBindings());
    j["automation"] = engine::toJson(processor.rig().hostBindings());
    // Only a plugin has a host to automate it.
    j["hosted"] = processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    j["learning"] = processor.midiLearning();
    return j;
}

std::optional<json> MidiCommands::changed()
{
    if (processor.midiRevision() == sentRevision)
        return std::nullopt;
    sentRevision = processor.midiRevision();
    return state();
}

} // namespace openrig
