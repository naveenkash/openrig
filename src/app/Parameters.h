#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace openrig::params {

// Parameter IDs are stable strings. Never rename one after a release: that
// breaks saved presets and DAW automation.
inline constexpr const char* inputTrim = "global.inputTrim";
inline constexpr const char* outputLevel = "global.outputLevel";
inline constexpr const char* tuner = "global.tuner";
inline constexpr const char* tunerMute = "global.tunerMute";

// The version each parameter was added in (juce::ParameterID's version
// hint, which AU hosts use to tell old and new parameters apart). New
// parameters take a higher number; existing ones never change.
inline constexpr int firstVersion = 1;
inline constexpr int tunerVersion = 2;
inline constexpr int automationVersion = 3;

// The sixteen assignable host parameters: "auto.1" to "auto.16", shown to
// the host as "Param 1" to "Param 16". The names are fixed because most
// hosts can't rename a parameter while the plugin is open.
juce::String automationId(int slot);

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

} // namespace openrig::params
