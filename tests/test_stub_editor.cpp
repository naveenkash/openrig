// The real editor lives in the plugin target. The test runner only needs a
// definition so the processor links.
#include "plugin/PluginProcessor.h"

juce::AudioProcessorEditor* openrig::OpenRigProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor(*this);
}
