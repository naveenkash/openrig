#include "app/LooperControl.h"

#include <algorithm>

namespace openrig {

void LooperControl::makeStorage() { looper.install(engine::Looper::makeStorage(rate, seconds)); }

void LooperControl::enable()
{
    if (!looper.hasStorage())
        makeStorage();
}

void LooperControl::setMaxSeconds(double newSeconds)
{
    seconds = std::clamp(newSeconds, 10.0, 600.0);
    if (looper.hasStorage())
        makeStorage();
}

void LooperControl::prepare(double sampleRate)
{
    const bool changed = sampleRate != rate;
    rate = sampleRate;
    if (changed && looper.hasStorage())
        makeStorage();
}

} // namespace openrig
