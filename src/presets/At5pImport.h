#pragma once

#include "presets/ImportReport.h"

#include <juce_core/juce_core.h>

#include <string>

namespace openrig::presets {

// Reads an AmpliTube 5 preset (.at5p) and rebuilds it from OpenRig's own
// gear. Like the .ngrr import this is a translation, not the same sound:
// each amp, cab and effect becomes the nearest kind of gear OpenRig has, in
// the same place in the chain.
//
// The file is plain XML: a <Chain> naming one of four layouts (single,
// two-way split, three-way split, two in parallel), then a section for each
// part of the chain. An effect section names a model id for each slot and
// holds that slot's settings; settings are in real units (ms, Hz, dB, %) or
// on 0-10 knobs, so the ones that mean the same thing here are carried over
// as values. The model ids and names were collected by others from their own
// installations (github.com/zagatozee/RS-to-AT5p); nothing here comes from
// that program's code, and no preset of theirs ships with OpenRig.

// The preset as an OpenRig rig. Message thread: it reads the gear registry
// for parameter ranges.
bool at5pToRig(const juce::String& xml, ImportedPreset& out, std::string& error);

bool importAt5p(const juce::File& file, ImportedPreset& out, std::string& error);

} // namespace openrig::presets
