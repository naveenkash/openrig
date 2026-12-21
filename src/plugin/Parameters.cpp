#include "plugin/Parameters.h"

namespace openrig::params {

namespace {
juce::String formatDecibels(float value, int) { return juce::String(value, 1) + " dB"; }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using juce::AudioParameterFloat;
    using juce::AudioParameterFloatAttributes;
    using juce::NormalisableRange;
    using juce::ParameterID;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{inputTrim, firstVersion}, "Input Trim", NormalisableRange<float>(-24.0f, 24.0f, 0.1f),
        0.0f, AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDecibels)));

    layout.add(std::make_unique<AudioParameterFloat>(
        ParameterID{outputLevel, firstVersion}, "Output Level", NormalisableRange<float>(-60.0f, 12.0f, 0.1f),
        0.0f, AudioParameterFloatAttributes().withLabel("dB").withStringFromValueFunction(formatDecibels)));

    // The tuner, and whether it mutes the output while it's on.
    layout.add(std::make_unique<juce::AudioParameterBool>(ParameterID{tuner, tunerVersion}, "Tuner", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(ParameterID{tunerMute, tunerVersion}, "Tuner Mute", true));

    for (int slot = 0; slot < 16; ++slot)
        layout.add(std::make_unique<AudioParameterFloat>(ParameterID{automationId(slot), automationVersion},
                                                         "Param " + juce::String(slot + 1),
                                                         NormalisableRange<float>(0.0f, 1.0f), 0.0f));

    return layout;
}

juce::String automationId(int slot) { return "auto." + juce::String(slot + 1); }

} // namespace openrig::params
