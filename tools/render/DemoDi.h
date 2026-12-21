#pragma once

#include "presets/Preset.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace openrig::demo {

// Short performances played on a synthesised guitar or bass (an extended
// Karplus-Strong string with pick and pickup position, palm muting, bends
// and vibrato), recorded as a DI at about -18 dBFS RMS. They are for
// demonstrating presets without a recording; a real DI sounds better.
enum class Style
{
    Rock,  // palm-muted power chords
    Clean, // open-chord arpeggios
    Lead,  // a pentatonic phrase with bends and vibrato
    Bass   // a fingerstyle bass line
};

juce::AudioBuffer<float> performance(Style style, double sampleRate);

// The performance that suits a preset's tags.
Style styleFor(const presets::PresetInfo& info);

const char* nameOf(Style style);

} // namespace openrig::demo
