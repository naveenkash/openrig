#include "app/commands/ToneMatchCommands.h"

#include "app/AppCore.h"
#include "presets/ImportReport.h"
#include "recorder/AudioFiles.h"

namespace openrig {

using nlohmann::json;

namespace {

constexpr double shortestPart = 3.0; // seconds of playing worth matching with

// What was played last, dry; empty if that is too little.
std::vector<float> lastPart(AppCore& core)
{
    const double rate = core.sampleRate();
    const auto take = recorder::takeFrom(core.takeMemory().recall(), rate);
    if (!take || take->to - take->from < static_cast<int>(shortestPart * rate))
        return {};
    juce::AudioBuffer<float> part(1, take->to - take->from);
    const int channel = take->input == recorder::Input::Right ? std::min(1, take->audio.getNumChannels() - 1) : 0;
    part.copyFrom(0, 0, take->audio, channel, take->from, part.getNumSamples());
    part = resampled(std::move(part), rate, presets::toneMatchRate);
    return {part.getReadPointer(0), part.getReadPointer(0) + part.getNumSamples()};
}

} // namespace

ToneMatchCommands::ToneMatchCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
{
    table.add("toneMatchOpen", this, &ToneMatchCommands::open);
    table.add("toneMatchStart", this, &ToneMatchCommands::start);
    table.add("toneMatchCancel", this, &ToneMatchCommands::cancel);
}

json ToneMatchCommands::open(const json& args)
{
    return ok({{"playedSeconds", static_cast<double>(lastPart(core).size()) / presets::toneMatchRate}});
}

json ToneMatchCommands::start(const json& args)
{
    if (!ctx.fileChooser)
        return fail("No file chooser available");
    std::vector<float> part;
    if (args.value("samePart", false))
    {
        part = lastPart(core);
        if (part.empty())
            return fail("Play the part first, for at least three seconds");
    }
    ctx.fileChooser("Match a recording of a guitar", "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.m4a;*.ogg", {},
                    [this, part = std::move(part)](const std::string& path) {
                        if (path.empty())
                            return;
                        const juce::File file{juce::String(path)};
                        recordingName = file.getFileName().toStdString();
                        matching.start(file, part);
                    });
    return ok();
}

json ToneMatchCommands::cancel(const json& args)
{
    matching.cancel();
    return ok();
}

std::optional<json> ToneMatchCommands::changed()
{
    switch (matching.state())
    {
    case ToneMatching::State::Idle:
        return std::nullopt;
    case ToneMatching::State::Working:
        return json{{"state", "working"}, {"file", recordingName}, {"progress", matching.progress()}};
    case ToneMatching::State::Failed:
    {
        json event{{"state", "failed"}, {"file", recordingName}, {"error", matching.error()}};
        matching.cancel();
        return event;
    }
    case ToneMatching::State::Done:
        break;
    }
    return finish();
}

json ToneMatchCommands::finish()
{
    const auto match = *matching.result();
    matching.cancel();
    auto before = core.session().captureRig();
    if (!core.session().restoreRig(match.toRig()))
        return {{"state", "failed"}, {"file", recordingName}, {"error", "The matched rig couldn't be loaded"}};
    core.session().recordEdit(std::move(before), {}, "Tone Match");
    return {{"state", "done"},
            {"file", recordingName},
            {"amp", presets::gearName(match.amp)},
            {"gain", match.gain},
            {"cab", presets::gearName(match.cab)},
            {"eq", match.eq.has_value()},
            {"difference", match.differenceDb},
            {"recording", match.recording},
            {"rig", match.rig}};
}

} // namespace openrig
