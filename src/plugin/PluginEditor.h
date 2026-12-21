#pragma once

#include "app/UiController.h"
#include "plugin/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

namespace openrig {

// Hosts the React UI in a WebBrowserComponent. JavaScript calls the single
// native function "invoke" (command, JSON args); the editor forwards it to
// UiController and streams UiController's events back at 30 Hz.
class OpenRigEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit OpenRigEditor(OpenRigProcessor& processor);
    ~OpenRigEditor() override;

    void resized() override;
    void paint(juce::Graphics& g) override;
    void parentHierarchyChanged() override;

    // Runs the UI self-test (see runSelfTest) even without OPENRIG_UI_SELFTEST.
    static inline bool selfTest = false;

    static constexpr int defaultWidth = 1280;
    static constexpr int defaultHeight = 800;

private:
    void timerCallback() override;
    juce::WebBrowserComponent::Options browserOptions();
    static std::optional<juce::WebBrowserComponent::Resource> resource(const juce::String& url);

    void runSelfTest();

    OpenRigProcessor& rigProcessor;
    int selfTestTicks = -1; // >= 0 while OPENRIG_UI_SELFTEST runs
    int selfTestConnectedAt = -1;
    juce::String selfTestDetail;
    UiController controller;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::WebBrowserComponent browser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenRigEditor)
};

} // namespace openrig
