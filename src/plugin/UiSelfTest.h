#pragma once

#include "plugin/PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>

namespace openrig {

// OPENRIG_UI_SELFTEST=1: a scripted end-to-end check of the web view and the
// bridge that needs no screen access. Each step runs at its tick (30 a second,
// counted from when the page connected), clicks through JavaScript and checks
// what reached the engine, or the other way round. Prints PASS or FAIL and
// quits with a matching exit code. The UI host plays the audio itself; an
// installed app may have no sound card, so there (hostPlays false) the checks
// that need sound are left out.
class UiSelfTest
{
public:
    UiSelfTest(OpenRigProcessor& processor, juce::WebBrowserComponent& browser, bool hostPlays);

    void tick(bool pageConnected);

private:
    void at(int step, std::function<void()> action)
    {
        // Two at the same step: the second would never run, and the test would pass without it.
        if (!steps.emplace(step, std::move(action)).second)
            steps[0] = [this, step] { fail("two checks share step " + juce::String(step)); };
    }
    void run(const juce::String& script) { browser.evaluateJavascript(script); }
    void ask(const juce::String& script, std::function<void(const juce::var&)> answer);
    void finish(bool ok, const juce::String& detail);
    void fail(const juce::String& why) { finish(false, why); }

    void checkPage();
    void checkPresets();
    void checkRouting();
    void checkCabRoom();
    void checkMixer();
    void checkMidiLearn();
    void checkTuner();
    void checkLooper();
    void startRecording();
    void checkTake();
    void checkRecorderBar();
    void checkMetronome();
    void checkSettingsMenu();
    void checkGearSwitch();
    void checkScope();
    float playSilence(int blocks);
    void checkLive();

    OpenRigProcessor& processor;
    AppCore& core;
    juce::WebBrowserComponent& browser;
    std::map<int, std::function<void()>> steps;
    int ticks = 0;
    int connectedAt = -1;
    juce::uint32 lastTick = 0;
    float clickPeak = 0.0f;
    bool finished = false;
    juce::String pageDetail; // what the page check saw, printed with PASS
};

} // namespace openrig
