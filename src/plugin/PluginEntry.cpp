// Plugin-only entry points. Kept out of openrig_core so the test runner can
// build the processor without any editor or plugin-wrapper code.
#include "app/AudioSetup.h"
#include "plugin/PluginEditor.h"
#include "plugin/PluginProcessor.h"

#if JucePlugin_Build_Standalone
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

juce::AudioProcessorEditor* openrig::OpenRigProcessor::createEditor()
{
    return new OpenRigEditor(*this);
}

#if JucePlugin_Build_Standalone
namespace {
// The standalone app listens to every MIDI input, as the reference app does, so a
// footswitch works without visiting the audio settings: devices are
// switched on when they first appear (also when plugged in later). One
// switched off in the settings stays off until it's unplugged.
class StandaloneMidiInputs final : public juce::Timer
{
public:
    StandaloneMidiInputs() { startTimer(1000); }
    openrig::AudioSetup* audio = nullptr;

private:
    void timerCallback() override
    {
        auto* holder = juce::StandalonePluginHolder::getInstance();
        if (holder == nullptr)
            return;
        // Once, the first time the app runs: OpenRig's own defaults in
        // place of JUCE's (both inputs, and the input muted).
        if (audio != nullptr && holder->settings != nullptr && holder->deviceManager.getCurrentAudioDevice() != nullptr
            && !holder->settings->getBoolValue("openrigAudioDefaults", false))
        {
            holder->settings->setValue("openrigAudioDefaults", true);
            audio->applyFirstRunDefaults();
        }
        const auto devices = juce::MidiInput::getAvailableDevices();
        if (devices == known)
            return;
        for (const auto& d : devices)
            if (!known.contains(d))
                holder->deviceManager.setMidiInputDeviceEnabled(d.identifier, true);
        known = devices;
    }

    juce::Array<juce::MidiDeviceInfo> known;
};
} // namespace
#endif

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    auto* processor = new openrig::OpenRigProcessor();
#if JucePlugin_Build_Standalone
    if (processor->wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        auto helper = std::make_unique<StandaloneMidiInputs>();
        // The holder is making this processor, and outlives it.
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
        {
            processor->attachAudioSetup(std::make_unique<openrig::AudioSetup>(holder->deviceManager, holder->getMuteInputValue(),
                                                                              [holder] { holder->saveAudioDeviceState(); }));
            helper->audio = processor->audioSetup();
        }
        processor->attachWrapperHelper(std::move(helper));
    }
#endif
    return processor;
}
