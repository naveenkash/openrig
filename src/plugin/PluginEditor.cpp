#include "plugin/PluginEditor.h"

#include "recorder/Session.h"

#include "OpenRigUiData.h"

namespace openrig {

namespace {
// Set OPENRIG_UI_DEV_URL=http://localhost:5173 to load the UI from Vite's
// dev server with hot reload instead of the copy built into the plugin.
juce::String devServerUrl() { return juce::SystemStats::getEnvironmentVariable("OPENRIG_UI_DEV_URL", {}); }

std::vector<std::byte> toBytes(const char* data, int size)
{
    const auto* begin = reinterpret_cast<const std::byte*>(data);
    return {begin, begin + size};
}
} // namespace

OpenRigEditor::OpenRigEditor(OpenRigProcessor& p)
    : AudioProcessorEditor(p), rigProcessor(p), controller(p), browser(browserOptions())
{
    controller.setFileChooser([this](const std::string& title, const std::string& patterns, const std::string& saveAs,
                                     std::function<void(const std::string&)> done) {
        const bool save = !saveAs.empty();
        const auto start = save ? juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                      .getChildFile(juce::File::createLegalFileName(juce::String(saveAs)))
                                : juce::File();
        chooser = std::make_unique<juce::FileChooser>(juce::String(title), start, juce::String(patterns));
        const int mode = save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                              : juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
        chooser->launchAsync(mode, [done = std::move(done)](const juce::FileChooser& fc) {
            done(fc.getResult().getFullPathName().toStdString());
        });
    });

    // Live Mode's full screen: the size limit is lifted while it's on.
    controller.setFullScreenHandler([this](bool on) {
        setResizeLimits(900, 600, on ? 16384 : 1800, on ? 16384 : 1200);
        if (auto* peer = getTopLevelComponent()->getPeer())
            peer->setFullScreen(on);
    });

    addAndMakeVisible(browser);
    const auto dev = devServerUrl();
    browser.goToURL(dev.isNotEmpty() ? dev : juce::WebBrowserComponent::getResourceProviderRoot());

    // Resizable from 900x600 to 1800x1200 (F17); the size is remembered.
    setResizable(true, true);
    setResizeLimits(900, 600, 1800, 1200);
    const auto size = rigProcessor.editorSize();
    setSize(size.x, size.y);
    if (selfTest || juce::SystemStats::getEnvironmentVariable("OPENRIG_UI_SELFTEST", {}).isNotEmpty())
        selfTestTicks = 0;
    startTimerHz(30);
}

// OPENRIG_UI_SELFTEST=1: a scripted end-to-end check of the web view and
// the bridge that needs no screen access. Once the page connects it
//   1. checks the page rendered the rig with the native backend,
//   2. turns the bottom-bar Input knob from JavaScript and checks the
//      processor received it (UI -> C++),
//   3. moves Output Level like host automation and checks the UI knob
//      followed (C++ -> UI),
//   4. opens the Preset Browser, clicks a factory preset and checks the
//      processor loaded it and the Top Bar shows it,
//   5. presses Cmd/Ctrl+Z and checks the load was undone,
// then prints PASS or FAIL and quits with a matching exit code.
void OpenRigEditor::runSelfTest()
{
    if (selfTestTicks < 0)
        return;
    ++selfTestTicks;
    auto finish = [](bool ok, const juce::String& detail) {
        std::printf("OPENRIG_UI_SELFTEST %s %s\n", ok ? "PASS" : "FAIL", detail.toRawUTF8());
        std::fflush(stdout);
        if (auto* app = juce::JUCEApplicationBase::getInstance())
        {
            app->setApplicationReturnValue(ok ? 0 : 1);
            app->systemRequestedQuit();
        }
    };
    if (!controller.isConnected())
    {
        if (selfTestTicks > 300) // ~10 s
        {
            selfTestTicks = -1;
            finish(false, "the page never connected");
        }
        return;
    }
    // Steps are counted from the moment the page connected.
    if (selfTestConnectedAt < 0)
        selfTestConnectedAt = selfTestTicks;
    const int step = selfTestTicks - selfTestConnectedAt;
    auto& params = rigProcessor.getParameters();
    juce::Component::SafePointer<OpenRigEditor> safe(this);

    if (step == 30)
    {
        const char* script = R"js((() => {
            const knob = document.querySelector('footer [role=slider][aria-label="Input"]');
            if (knob) knob.dispatchEvent(new KeyboardEvent('keydown', { key: 'Home', bubbles: true }));
            return JSON.stringify({
                zones: document.querySelectorAll('[data-zone]').length,
                thumbs: document.querySelectorAll('[data-thumb]').length,
                knobs: document.querySelectorAll('[role=slider]').length,
                native: !!(window.__JUCE__ && window.__JUCE__.backend),
                inputKnob: !!knob
            });
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const auto json = nlohmann::json::parse(v != nullptr ? v->toString().toStdString() : "", nullptr, false);
            const bool ok = json.is_object() && json.value("native", false) && json.value("zones", 0) > 0 &&
                            json.value("knobs", 0) > 0 && json.value("inputKnob", false);
            if (ok)
                safe->selfTestDetail = v->toString();
            else
            {
                safe->selfTestTicks = -1;
                finish(false, "page check: " + (v != nullptr ? v->toString() : r.getError()->message));
            }
        });
    }
    else if (step == 50)
    {
        const float trim = params.getRawParameterValue("global.inputTrim")->load();
        if (std::abs(trim - -24.0f) > 0.01f)
        {
            selfTestTicks = -1;
            return finish(false, "UI -> C++: input trim is " + juce::String(trim) + ", expected -24");
        }
        auto* out = params.getParameter("global.outputLevel");
        out->setValueNotifyingHost(out->convertTo0to1(-12.0f)); // as host automation would
    }
    else if (step == 70)
    {
        const char* script = R"js((() => {
            const shown = document.querySelector('footer [role=slider][aria-label="Output"]').getAttribute('aria-valuenow');
            document.querySelector('[aria-label="Preset Browser"]').click();
            return shown;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const float shown = v != nullptr ? static_cast<float>(v->toString().getDoubleValue()) : 999.0f;
            if (std::abs(shown - -12.0f) > 0.05f)
            {
                safe->selfTestTicks = -1;
                finish(false, "C++ -> UI: output knob shows " + juce::String(shown) + ", expected -12");
            }
        });
    }
    else if (step == 90)
    {
        const char* script = R"js((() => {
            const rows = [...document.querySelectorAll('[aria-label="Presets"][role=grid] [aria-selected]')];
            const row = rows.find((r) => r.textContent.includes('Glass Clean'));
            if (row) row.click();
            return rows.length;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const int rows = v != nullptr ? static_cast<int>(*v) : 0;
            if (rows < 10)
            {
                safe->selfTestTicks = -1;
                finish(false, "presets: the browser listed " + juce::String(rows) + " presets");
            }
        });
    }
    else if (step == 110)
    {
        if (rigProcessor.currentPreset().id != "factory/glass-clean")
        {
            selfTestTicks = -1;
            return finish(false, "presets: loaded '" + juce::String(rigProcessor.currentPreset().id) + "'");
        }
        const char* script = R"js((() => {
            const name = document.querySelector('[data-preset-name]').textContent;
            document.querySelector('[aria-label="Close the Preset Browser"]').click();
            window.dispatchEvent(new KeyboardEvent('keydown', { key: 'z', metaKey: true, ctrlKey: true, bubbles: true }));
            return name;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            if (v == nullptr || v->toString() != "Glass Clean")
            {
                safe->selfTestTicks = -1;
                finish(false, "presets: the Top Bar shows '" + (v != nullptr ? v->toString() : juce::String()) + "'");
            }
        });
    }
    else if (step == 130)
    {
        const auto& h = rigProcessor.history();
        if (!h.canRedo() || h.redoLabel() != "Load Glass Clean")
        {
            selfTestTicks = -1;
            return finish(false, "undo: redo label is '" + juce::String(h.redoLabel()) + "'");
        }
        // Routing (M7): switch to a three-way split from the chain strip.
        browser.evaluateJavascript("document.querySelector('[aria-label^=\"Three-way split\"]').click()");
    }
    else if (step == 150)
    {
        if (rigProcessor.rig().chainType() != engine::ChainType::Split3)
        {
            selfTestTicks = -1;
            return finish(false, "routing: the chain type is still " +
                                     juce::String(engine::chainTypeName(rigProcessor.rig().chainType())));
        }
        const char* script = R"js((() => JSON.stringify({
            lanes: document.querySelectorAll('[data-tone=branch]').length,
            amps: document.querySelectorAll('[data-zone$=".amp"] [data-thumb]').length
        }))())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const auto json = nlohmann::json::parse(v != nullptr ? v->toString().toStdString() : "", nullptr, false);
            if (!json.is_object() || json.value("lanes", 0) != 2 || json.value("amps", 0) != 3)
            {
                safe->selfTestTicks = -1;
                finish(false, "routing: the chain strip shows " + (v != nullptr ? v->toString() : juce::String()));
            }
        });
    }
    else if (step == 170)
    {
        // Cab room (M8): open the first cab and turn its room on.
        browser.evaluateJavascript("document.querySelector('[data-zone=\"b0.cab\"] [data-thumb]').click()");
    }
    else if (step == 190)
    {
        const char* script = R"js((() => {
            document.querySelectorAll('.cab-console__tab')[2].click();
            return JSON.stringify({
                mics: document.querySelectorAll('.cab-room__cab .mic__handle').length,
                console: !!document.querySelector('.cab-console')
            });
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const auto json = nlohmann::json::parse(v != nullptr ? v->toString().toStdString() : "", nullptr, false);
            if (!json.is_object() || json.value("mics", 0) != 2 || !json.value("console", false))
            {
                safe->selfTestTicks = -1;
                finish(false, "cab room: the view shows " + (v != nullptr ? v->toString() : juce::String()));
            }
        });
    }
    else if (step == 210)
    {
        browser.evaluateJavascript("document.querySelector('.cab-roompage [role=switch]').click()");
    }
    else if (step == 230)
    {
        const auto& cab = rigProcessor.rig().zone("b0.cab");
        const auto* block = cab.empty() ? nullptr : cab.front().get();
        const int mute = block != nullptr ? block->params().indexOf("room.mute") : -1;
        if (mute < 0 || block->params().get(mute) != 0.0f)
        {
            selfTestTicks = -1;
            return finish(false, "cab room: the room switch didn't reach the engine");
        }
        // Mixer (M9): open it from the chain strip.
        browser.evaluateJavascript("document.querySelector('.chain-icon--mixer').click()");
    }
    else if (step == 250)
    {
        // Three-way split: mic 1, mic 2, room, three buses and the master.
        // Solo mic 1 and open the master's insert menu.
        const char* script = R"js((() => {
            const strips = document.querySelectorAll('[aria-label=Mixer] [data-strip]').length;
            document.querySelector('[aria-label="Solo Mic 1"]').click();
            document.querySelector('section[aria-label=Master] [aria-label^="Add an insert"]').click();
            return strips;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const int strips = v != nullptr ? static_cast<int>(*v) : 0;
            if (strips != 7)
            {
                safe->selfTestTicks = -1;
                finish(false, "mixer: the view shows " + juce::String(strips) + " strips");
            }
        });
    }
    else if (step == 260)
    {
        browser.evaluateJavascript(R"js([...document.querySelectorAll('.context-menu button, [role=menuitem]')]
            .find((b) => b.textContent.trim() === 'Plate Reverb').click())js");
    }
    else if (step == 280)
    {
        const auto& cab = rigProcessor.rig().zone("b0.cab");
        const auto* block = cab.empty() ? nullptr : cab.front().get();
        const int solo = block != nullptr ? block->params().indexOf("mic1.solo") : -1;
        if (solo < 0 || block->params().get(solo) != 1.0f)
        {
            selfTestTicks = -1;
            return finish(false, "mixer: mic 1's solo didn't reach the engine");
        }
        const auto& master = rigProcessor.rig().zone("master");
        if (master.empty() || master.front()->typeId() != "rack.plate")
        {
            selfTestTicks = -1;
            return finish(false, "mixer: the master insert wasn't added");
        }
        // MIDI (M10): open the amp and MIDI-learn its first knob.
        browser.evaluateJavascript("document.querySelector('[data-zone=\"b0.amp\"] [data-thumb]').click()");
    }
    else if (step == 300)
    {
        browser.evaluateJavascript(R"js((() => {
            const dial = document.querySelector('.gear-view .knob__dial');
            const r = dial.getBoundingClientRect();
            dial.dispatchEvent(new MouseEvent('contextmenu', { bubbles: true, clientX: r.x + 5, clientY: r.y + 5 }));
            setTimeout(() => [...document.querySelectorAll('[role=menuitem]')].find((b) => b.textContent === 'MIDI Learn').click(), 50);
        })())js");
    }
    else if (step == 320)
    {
        if (!rigProcessor.midiLearning())
        {
            selfTestTicks = -1;
            return finish(false, "midi: MIDI Learn from a knob didn't reach the engine");
        }
        browser.evaluateJavascript("document.querySelector('[role=status] button').click()");
    }
    else if (step == 340)
    {
        if (rigProcessor.midiLearning())
        {
            selfTestTicks = -1;
            return finish(false, "midi: cancelling MIDI Learn didn't reach the engine");
        }
        // The tuner's Advanced mode (M10).
        browser.evaluateJavascript("document.querySelector('.chain [title^=Tuner]').click()");
    }
    else if (step == 360)
    {
        browser.evaluateJavascript("document.querySelectorAll('[aria-label=\"Tuner mode\"] [role=tab]')[1].click()");
    }
    else if (step == 380)
    {
        const char* script = R"js((() => {
            const selects = document.querySelectorAll('.tuner-settings [aria-haspopup=listbox]');
            const strobe = !!document.querySelector('.strobe__canvas');
            if (selects.length === 3) {
                // The drop-downs are OpenRig's own: open the temperament's list and click Meantone.
                // The list is drawn after the click returns, so the choice is clicked a moment later.
                selects[1].click();
                setTimeout(() => {
                    const meantone = [...document.querySelectorAll('[role="option"]')].find((o) => /meantone/i.test(o.textContent));
                    if (meantone) meantone.click();
                    else document.title = 'no meantone: ' + document.querySelectorAll('[role="option"]').length + ' options, open ' + selects[1].getAttribute('aria-expanded');
                }, 250);
            }
            return JSON.stringify({ selects: selects.length, strobe });
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const auto json = nlohmann::json::parse(v != nullptr ? v->toString().toStdString() : "", nullptr, false);
            if (!json.is_object() || json.value("selects", 0) != 3 || !json.value("strobe", false))
            {
                safe->selfTestTicks = -1;
                finish(false, "tuner: the Advanced view shows " + (v != nullptr ? v->toString() : juce::String()));
            }
        });
    }
    else if (step == 400)
    {
        if (rigProcessor.tuner().settings().temperament != 3)
        {
            selfTestTicks = -1;
            return finish(false, "tuner: the temperament didn't reach the engine");
        }
        browser.evaluateJavascript("document.querySelector('[aria-label=\"MIDI control\"]').click()");
    }
    else if (step == 420)
    {
        const char* script = R"js((() => {
            const ok = !!document.querySelector('[role=dialog] [role=table]');
            document.querySelector('.modal__close').click();
            return ok;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            if (v == nullptr || !static_cast<bool>(*v))
            {
                safe->selfTestTicks = -1;
                return finish(false, "midi: the MIDI panel didn't open");
            }
        });
    }
    // The looper (M11): switch modes, record a loop on track 1 and close it.
    else if (step == 440)
    {
        browser.evaluateJavascript("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => "
                                   "b.textContent === 'Looper').click()");
    }
    else if (step == 470)
    {
        if (!rigProcessor.looperEngine().hasStorage())
        {
            selfTestTicks = -1;
            return finish(false, "looper: opening the looper didn't enable it");
        }
        browser.evaluateJavascript("document.querySelector('[aria-label^=\"Track 1:\"]').click()");
    }
    else if (step == 490)
    {
        // Nothing feeds the processor here, so run blocks to move the
        // looper along.
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 40; ++i)
        {
            buffer.clear();
            rigProcessor.processBlock(buffer, midi);
        }
        if (rigProcessor.looperEngine().status().tracks[0].state != engine::Looper::State::Recording)
        {
            selfTestTicks = -1;
            return finish(false, "looper: pressing track 1 didn't start recording");
        }
        browser.evaluateJavascript("document.querySelector('[aria-label^=\"Track 1:\"]').click()");
    }
    else if (step == 510)
    {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        buffer.clear();
        rigProcessor.processBlock(buffer, midi);
        const auto s = rigProcessor.looperEngine().status();
        if (s.tracks[0].state != engine::Looper::State::Overdubbing || s.cycle < 40 * 256)
        {
            selfTestTicks = -1;
            return finish(false, "looper: pressing track 1 again didn't close the loop");
        }
    }
    else if (step == 530)
    {
        const char* script = R"js((() => {
            const b = document.querySelector('[aria-label^="Track 1:"]');
            return b ? b.className : 'none';
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            const auto cls = v != nullptr ? v->toString() : juce::String();
            if (!cls.contains("is-overdubbing"))
            {
                safe->selfTestTicks = -1;
                finish(false, "looper: the track button shows " + cls);
            }
        });
    }
    // The recorder (M11): open it, arm track 1, record, stop, and see the
    // take on the timeline.
    else if (step == 550)
    {
        browser.evaluateJavascript("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => "
                                   "b.textContent === 'Recorder').click()");
    }
    else if (step == 590)
    {
        if (rigProcessor.recorderSession() == nullptr)
        {
            selfTestTicks = -1;
            return finish(false, "recorder: opening the recorder didn't enable it");
        }
        const char* script = R"js((() => {
            const heads = document.querySelectorAll('[data-track-head]').length;
            document.querySelector('[data-track-head] [data-kind=arm]')?.click();
            return heads;
        })())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            if (v == nullptr || static_cast<int>(*v) != recorder::numTracks)
            {
                safe->selfTestTicks = -1;
                finish(false, "recorder: the timeline didn't show 8 tracks");
            }
        });
    }
    else if (step == 610)
    {
        if (!rigProcessor.recorderSession()->project().tracks[0].arm)
        {
            selfTestTicks = -1;
            return finish(false, "recorder: the arm button didn't arm track 1");
        }
        browser.evaluateJavascript("document.querySelector('[aria-label=Transport] [data-kind=rec]').click()");
    }
    else if (step == 630)
    {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 40; ++i)
        {
            for (int c = 0; c < 2; ++c)
                for (int n = 0; n < 256; ++n)
                    buffer.setSample(c, n, 0.1f * std::sin(0.05f * static_cast<float>(i * 256 + n)));
            rigProcessor.processBlock(buffer, midi);
        }
        if (!rigProcessor.recorderEngine().status().recording)
        {
            selfTestTicks = -1;
            return finish(false, "recorder: pressing Record didn't start recording");
        }
        browser.evaluateJavascript("document.querySelector('[aria-label=Transport] [aria-label=Stop]').click()");
    }
    else if (step == 650)
    {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        buffer.clear();
        rigProcessor.processBlock(buffer, midi);
        if (rigProcessor.recorderEngine().status().recording)
        {
            selfTestTicks = -1;
            return finish(false, "recorder: pressing Stop didn't stop recording");
        }
    }
    else if (step == 680)
    {
        const auto& clips = rigProcessor.recorderSession()->project().tracks[0].clips;
        if (clips.size() != 1 || clips[0].length < 40 * 256)
        {
            selfTestTicks = -1;
            return finish(false, "recorder: the take didn't land on track 1");
        }
        const char* script =
            R"js((() => document.querySelectorAll('[data-lane]')[0]?.querySelectorAll('[data-clip]').length ?? -1)())js";
        browser.evaluateJavascript(script, [safe, finish](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            const auto* v = r.getResult();
            if (v == nullptr || static_cast<int>(*v) != 1)
            {
                safe->selfTestTicks = -1;
                finish(false, "recorder: the take isn't on the timeline");
            }
        });
    }
    // Live Mode (M12): open it, fill the set list from its empty state, and
    // press footswitch 2 on a MIDI pedalboard.
    else if (step == 700)
    {
        browser.evaluateJavascript(
            "[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => b.textContent === 'Live').click()");
    }
    else if (step == 740)
    {
        if (!rigProcessor.liveActive())
        {
            selfTestTicks = -1;
            return finish(false, "live: opening Live Mode didn't start it");
        }
        browser.evaluateJavascript("document.querySelector('[data-use-all]')?.click()");
    }
    else if (step == 770)
    {
        const auto& programs = rigProcessor.midiSetup().programs;
        if (programs[1].empty())
        {
            selfTestTicks = -1;
            return finish(false, "live: Use All Presets didn't fill the set list");
        }
        juce::AudioBuffer<float> buffer(2, 256);
        for (const int value : {127, 0})
        {
            juce::MidiBuffer midi;
            midi.addEvent(
                juce::MidiMessage::controllerEvent(1, rigProcessor.midiSetup().live.switches[1].number, value), 0);
            buffer.clear();
            rigProcessor.processBlock(buffer, midi);
            rigProcessor.serviceMessageThread();
        }
        if (rigProcessor.currentPreset().id != programs[1])
        {
            selfTestTicks = -1;
            return finish(false, "live: footswitch 2 didn't load the bank's second preset");
        }
    }
    else if (step == 800)
    {
        const char* script =
            R"js((() => document.querySelector('.is-current [data-pad-name]')?.textContent ?? '')())js";
        const auto expected = juce::String(rigProcessor.currentPreset().info.name);
        browser.evaluateJavascript(script, [safe, finish, expected](juce::WebBrowserComponent::EvaluationResult r) {
            if (safe == nullptr)
                return;
            safe->selfTestTicks = -1;
            const auto* v = r.getResult();
            const auto shown = v != nullptr ? v->toString() : juce::String();
            if (shown != expected)
                return finish(false, "live: the lit pad shows '" + shown + "', not '" + expected + "'");
            finish(true, safe->selfTestDetail);
        });
    }
}

// The standalone app's window takes the operating system's own title bar
// (on a Mac, the three buttons at the left) in place of JUCE's drawn one.
// A plugin's window belongs to its host and is left alone.
void OpenRigEditor::parentHierarchyChanged()
{
    if (rigProcessor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        return;
    auto* window = dynamic_cast<juce::ResizableWindow*>(getTopLevelComponent());
    if (window == nullptr || window->isUsingNativeTitleBar())
        return;
    // Changing the title bar rebuilds the native window, so not from inside
    // the callback that reports it being built.
    juce::MessageManager::callAsync([safe = juce::Component::SafePointer<juce::ResizableWindow>(window)] {
        if (safe != nullptr && !safe->isUsingNativeTitleBar())
            safe->setUsingNativeTitleBar(true);
    });
}

OpenRigEditor::~OpenRigEditor() { stopTimer(); }

juce::WebBrowserComponent::Options OpenRigEditor::browserOptions()
{
    using Options = juce::WebBrowserComponent::Options;
    auto options = Options{}
                       .withBackend(Options::Backend::webview2)
                       .withWinWebView2Options(Options::WinWebView2{}.withUserDataFolder(
                           juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("OpenRig")))
                       .withNativeIntegrationEnabled()
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withNativeFunction("invoke", [this](const juce::Array<juce::var>& args,
                                                            juce::WebBrowserComponent::NativeFunctionCompletion done) {
                           const auto command = args.isEmpty() ? std::string() : args[0].toString().toStdString();
                           const auto payload = args.size() > 1 ? args[1].toString().toStdString() : std::string("{}");
                           auto json = nlohmann::json::parse(payload, nullptr, false);
                           if (!json.is_object())
                               json = nlohmann::json::object();
                           done(juce::var(juce::String(controller.handle(command, json).dump())));
                       });
    const auto dev = devServerUrl();
    return dev.isNotEmpty() ? options.withResourceProvider(resource, juce::URL(dev).getOrigin())
                            : options.withResourceProvider(resource);
}

std::optional<juce::WebBrowserComponent::Resource> OpenRigEditor::resource(const juce::String& url)
{
    const auto path = url.upToFirstOccurrenceOf("?", false, false);
    if (path == "/" || path == "/index.html")
        return juce::WebBrowserComponent::Resource{toBytes(OpenRigUiData::index_html, OpenRigUiData::index_htmlSize),
                                                   "text/html"};
    return std::nullopt;
}

void OpenRigEditor::timerCallback()
{
    runSelfTest();
    if (!controller.isConnected())
        return;
    for (auto& event : controller.poll())
        browser.emitEventIfBrowserIsVisible(juce::Identifier(juce::String(event.name)),
                                            juce::var(juce::String(event.payload.dump())));
}

void OpenRigEditor::paint(juce::Graphics& g) { g.fillAll(juce::Colour(0xff0f1012)); }

void OpenRigEditor::resized()
{
    browser.setBounds(getLocalBounds());
    rigProcessor.setEditorSize({getWidth(), getHeight()});
}

} // namespace openrig
