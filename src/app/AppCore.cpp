#include "app/AppCore.h"

#include "app/Parameters.h"
#include "app/RecorderHost.h"
#include "app/Settings.h"
#include "dsp/Level.h"
#include "recorder/Session.h"

namespace openrig {

AppCore::AppCore(juce::AudioProcessor& h, juce::AudioProcessorValueTreeState& p)
    : host(h), params(p), tunerOnParam(p.getRawParameterValue(params::tuner)),
      tunerMuteParam(p.getRawParameterValue(params::tunerMute)), looperControl(rigSession.retired()),
      recorderAudio(rigSession.retired()),
      midiControl(rigSession, p, looperControl.engine(), recorderAudio, usesUserPreferences()),
      hostParams(rigSession, p), liveMode(rigSession, midiControl, looperControl, p)
{
    // (wrapperType is set by the time the plugin wrapper or app constructs us.)
    if (usesUserPreferences())
        loadPreferences();
    rigSession.onRigChanged = [this] { service(); };
    service();
}

AppCore::~AppCore()
{
    recording.reset(); // its freezer runs a rig of its own
}

void AppCore::loadPreferences()
{
    Settings prefs;
    const auto all = prefs.all();
    midiControl.restoreSetup(engine::MidiSetup::fromJson(all.value("midi", nlohmann::json::object())));
    tunerEngine.setSettings(engine::TunerSettings::fromJson(all.value("tuner", nlohmann::json::object())));
    const auto flag = [&](const char* key, bool fallback) {
        const auto it = all.find(key);
        return it != all.end() && it->is_boolean() ? it->get<bool>() : fallback;
    };
    rigSession.setCabLink(flag("cabLink", true));
    rigSession.setTempoFromPreset(all.value("tempoSource", std::string()) == "preset");
    rigSession.setCabsBypassed(flag("cabBypass", false));
    const auto level = all.find("interfaceInputDbu");
    setInterfaceInputDbu(level != all.end() && level->is_number() ? std::optional(level->get<double>()) : std::nullopt);
}

void AppCore::setInterfaceInputDbu(std::optional<double> dbu) noexcept
{
    const double level =
        std::clamp(dbu.value_or(dsp::fullScaleDbu), dsp::quietestInterfaceDbu, dsp::loudestInterfaceDbu);
    calibrationDb.store(static_cast<float>(level - dsp::fullScaleDbu), std::memory_order_relaxed);
}

void AppCore::prepare(double sampleRate, int maximumBlockSize)
{
    tunerEngine.prepare(sampleRate);
    scopeTap.prepare(sampleRate);
    rigSession.prepare(sampleRate, maximumBlockSize);
    host.setLatencySamples(rigSession.engine().latencySamples());
    looperControl.prepare(sampleRate);
    recorderAudio.prepare(sampleRate, std::max(16, maximumBlockSize));
    if (isStandalone())
        lastTakes.prepare(sampleRate, inputChannels());
    if (recording != nullptr)
        recording->rateChanged();
}

void AppCore::service()
{
    engine::MidiEvent event;
    while (midiControl.router().popEvent(event))
        if (!liveMode.handle(event))
            midiControl.handle(event);
    liveMode.service();
    midiControl.refresh();
    hostParams.service();
    rigSession.service();
    if (recording != nullptr)
        recording->service();
    if (const int latency = rigSession.engine().latencySamples(); latency != host.getLatencySamples())
        host.setLatencySamples(latency);
}

void AppCore::setTunerSettings(const engine::TunerSettings& s)
{
    tunerEngine.setSettings(s);
    if (usesUserPreferences())
        Settings().set("tuner", tunerEngine.settings().toJson());
}

recorder::Session& AppCore::enableRecorder()
{
    if (recording == nullptr)
    {
        recorderAudio.enable();
        recording = std::make_unique<recorder::Session>(std::make_unique<RecorderHost>(*this), recorderAudio);
    }
    return *recording;
}

} // namespace openrig
