#pragma once

#include "app/AudioSetup.h"
#include "app/HostParameters.h"
#include "app/LiveControl.h"
#include "app/LooperControl.h"
#include "app/MidiControl.h"
#include "app/PeakMeters.h"
#include "app/RigSession.h"
#include "engine/Scope.h"
#include "engine/Tuner.h"
#include "recorder/Recorder.h"
#include "recorder/TakeMemory.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <memory>
#include <optional>

namespace openrig {

namespace recorder {
class Session;
}

// Everything behind the window, whatever wraps it: the plug-in, the
// standalone app or a test. The processor (plugin/) feeds it audio, MIDI and
// parameters; the UI's commands (app/commands/) act on it. Message thread
// unless a part says otherwise.
class AppCore
{
public:
    AppCore(juce::AudioProcessor& host, juce::AudioProcessorValueTreeState& parameters);
    ~AppCore();

    void prepare(double sampleRate, int maximumBlockSize);
    // Runs on a timer, and after every change of the rig: MIDI, the host's
    // parameters, deferred work and the latency reported to the host. Tests
    // call it directly.
    void service();

    RigSession& session() noexcept { return rigSession; }
    const RigSession& session() const noexcept { return rigSession; }
    MidiControl& midi() noexcept { return midiControl; }
    LiveControl& live() noexcept { return liveMode; }
    LooperControl& looper() noexcept { return looperControl; }
    HostParameters& hostParameters() noexcept { return hostParams; }
    PeakMeters& meters() noexcept { return peakMeters; }
    juce::AudioProcessorValueTreeState& parameters() noexcept { return params; }

    // The tuner (F20): on/off and mute are the global.tuner and
    // global.tunerMute parameters.
    engine::Tuner& tuner() noexcept { return tunerEngine; }
    bool tunerOn() const noexcept { return tunerOnParam->load(std::memory_order_relaxed) > 0.5f; }
    bool tunerMuted() const noexcept { return tunerMuteParam->load(std::memory_order_relaxed) > 0.5f; }
    // Reference A4, transposition, temperament and its root. Saved with the
    // plugin state and as a user preference.
    void setTunerSettings(const engine::TunerSettings& s);

    // The interface's instrument input: the dBu that reach full scale with its gain at its lowest, as its
    // manual gives it. Nothing means the player hasn't said, and the input is taken as it comes.
    void setInterfaceInputDbu(std::optional<double> dbu) noexcept;
    // What that adds to the input, in dB, so a guitar reaches the gear at the level it would reach the real thing.
    float inputCalibrationDb() const noexcept { return calibrationDb.load(std::memory_order_relaxed); }

    // The oscilloscope and spectrum panel's view of the input and output.
    engine::Scope& scope() noexcept { return scopeTap; }

    // ---- The recorder (F22), standalone app.
    recorder::Recorder& recorder() noexcept { return recorderAudio; }
    // The last minutes of the guitar, for keeping something after it was
    // played. Only the standalone app fills it.
    recorder::TakeMemory& takeMemory() noexcept { return lastTakes; }
    // Starts the recorder (a new project, or the last one) on first use.
    recorder::Session& enableRecorder();
    recorder::Session* recorderSession() noexcept { return recording.get(); }

    // The standalone app's audio and MIDI settings; null in a plugin, whose
    // host owns them.
    void attachAudioSetup(std::unique_ptr<AudioSetup> setup) { audioSettings = std::move(setup); }
    AudioSetup* audioSetup() const noexcept { return audioSettings.get(); }

    // ---- What the app plays through.
    bool isStandalone() const noexcept { return host.wrapperType == juce::AudioProcessor::wrapperType_Standalone; }
    double sampleRate() const noexcept { return host.getSampleRate(); }
    int inputChannels() const noexcept { return host.getTotalNumInputChannels(); }
    int latencySamples() const noexcept { return host.getLatencySamples(); }

private:
    // User preferences are only read and written by a real plugin or app,
    // never by tests that build a processor directly.
    bool usesUserPreferences() const noexcept
    {
        return host.wrapperType != juce::AudioProcessor::wrapperType_Undefined;
    }
    void loadPreferences();

    juce::AudioProcessor& host;
    juce::AudioProcessorValueTreeState& params;
    std::atomic<float>* tunerOnParam;
    std::atomic<float>* tunerMuteParam;
    std::atomic<float> calibrationDb{0.0f};

    RigSession rigSession; // before what uses it
    engine::Tuner tunerEngine;
    engine::Scope scopeTap;
    LooperControl looperControl;
    recorder::Recorder recorderAudio;
    recorder::TakeMemory lastTakes;
    MidiControl midiControl;
    HostParameters hostParams;
    LiveControl liveMode;
    PeakMeters peakMeters;
    std::unique_ptr<recorder::Session> recording;
    std::unique_ptr<AudioSetup> audioSettings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AppCore)
};

} // namespace openrig
