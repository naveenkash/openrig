#pragma once

#include "app/RigSession.h"
#include "engine/Automation.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace openrig {

// The sixteen assignable host parameters. What they drive lives in the rig
// (rig().hostBindings()). Message thread, except process().
class HostParameters
{
public:
    HostParameters(RigSession& session, juce::AudioProcessorValueTreeState& parameters);

    // Replaces the assignments, as one undo step.
    void setBindings(std::vector<engine::HostBinding> bindings, const std::string& label);
    // Bumped when the assignments change, by hand or with a preset.
    int revision() const noexcept { return bindingsRev; }

    // Audio thread: the host's moves reach the controls.
    void process() noexcept;
    // Compiles again if the rig or the assignments changed, then keeps each
    // parameter showing its control's value.
    void service();

private:
    void refresh();
    void sync();

    RigSession& session;
    engine::HostAutomation hostAutomation;
    struct HostSlot
    {
        juce::RangedAudioParameter* param = nullptr;
        std::atomic<float>* raw = nullptr;
        float lastHost = 0.0f;   // the parameter's value at the last look
        float lastPushed = 0.0f; // the value last written to it from here
        float baseline = 0.0f;   // its value when the slot was last assigned or loaded
        std::uint32_t epoch = 0; // counts those moments, for the audio thread
    };
    std::array<HostSlot, engine::HostAutomation::numSlots> hostSlots;
    // The message thread's own copy of what they drive.
    std::unique_ptr<engine::HostAutomation::Map> hostTargets;
    std::vector<engine::HostBinding> compiledHostBindings;
    int compiledHostRevision = -1;
    int bindingsRev = 0;
};

} // namespace openrig
