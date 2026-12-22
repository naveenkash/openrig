#pragma once

#include "engine/Looper.h"

namespace openrig {

// The looper (F21) and its memory, taken the first time it's enabled (Looper
// mode in the standalone). Message thread, except engine().process().
class LooperControl
{
public:
    explicit LooperControl(engine::RetireBin& retired) : looper(retired) {}

    engine::Looper& engine() noexcept { return looper; }
    void enable();
    double maxSeconds() const noexcept { return seconds; }
    void setMaxSeconds(double newSeconds); // clears the loops
    // Loops are kept at the rate they were recorded at; a new rate starts
    // them afresh.
    void prepare(double sampleRate);

private:
    void makeStorage();

    engine::Looper looper;
    double seconds = 180.0;
    double rate = 48000.0;
};

} // namespace openrig
