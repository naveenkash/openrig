#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace openrig::bench {

struct Rig
{
    std::string name;
    double budgetPercent;
    std::function<std::unique_ptr<juce::AudioProcessor>()> make;
    std::function<void(juce::AudioProcessor&)> configure = [](juce::AudioProcessor&) {};
    std::function<void(juce::AudioProcessor&)> waitUntilReady = [](juce::AudioProcessor&) {};
};

std::vector<Rig> rigs();

} // namespace openrig::bench
