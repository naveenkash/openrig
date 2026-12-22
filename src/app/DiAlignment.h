#pragma once

#include "app/RigSession.h"

namespace openrig {

// Measures how far the amp path lags the DI path (amp, cab and effects delay
// the sound a little even with latency compensated) by playing a noise burst
// through a private copy of the rig, and returns the DI delay in ms that lines
// the two up: -1 if one of the paths is silent, -2 if the rig didn't load.
// Message thread. Takes a moment: captures and IRs are loaded again.
double measureDiAlignment(const RigSession& live, double sampleRate);

} // namespace openrig
