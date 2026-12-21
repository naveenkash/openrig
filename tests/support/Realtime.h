#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Marks a function as realtime. With RealtimeSanitizer (OPENRIG_RTSAN builds
// on clang 20+), any allocation, lock or blocking syscall made while it runs
// aborts the test with a report. Other builds rely on AllocationGuard.
#if defined(__clang__)
#define OPENRIG_NONBLOCKING [[clang::nonblocking]]
#else
#define OPENRIG_NONBLOCKING
#endif

namespace openrig::test {

inline void processRealtime(juce::AudioProcessor& processor, juce::AudioBuffer<float>& buffer,
                            juce::MidiBuffer& midi) noexcept OPENRIG_NONBLOCKING
{
    processor.processBlock(buffer, midi);
}

} // namespace openrig::test
