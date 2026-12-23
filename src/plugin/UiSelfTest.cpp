#include "plugin/UiSelfTest.h"

#include "engine/Rig.h"
#include "recorder/Session.h"

#include <cmath>
#include <cstdio>

namespace openrig {

namespace {
nlohmann::json parse(const juce::var& v) { return nlohmann::json::parse(v.toString().toStdString(), nullptr, false); }
} // namespace

UiSelfTest::UiSelfTest(OpenRigProcessor& p, juce::WebBrowserComponent& b) : processor(p), core(p.core()), browser(b)
{
    checkPage();
    checkPresets();
    checkRouting();
    checkCabRoom();
    checkMixer();
    checkMidiLearn();
    checkTuner();
    checkLooper();
    startRecording();
    checkTake();
    checkRecorderBar();
    checkMetronome();
    checkSettingsMenu();
    checkGearSwitch();
    checkLive();
}

void UiSelfTest::tick(bool pageConnected)
{
    if (finished)
        return;
    ++ticks;
    const auto now = juce::Time::getMillisecondCounter();
    const auto pause = lastTick == 0 ? 0 : now - lastTick;
    lastTick = now;
    if (!pageConnected)
    {
        if (ticks > 300) // ~10 s
            fail("the page never connected");
        return;
    }
    // Steps are counted from the moment the page connected.
    if (connectedAt < 0)
        connectedAt = ticks;
    // Handing the page the rig and the gear list must not freeze the app.
    if (ticks - connectedAt < 30 && pause > 1000)
        return fail("the app froze for " + juce::String(pause) + " ms when the page connected");
    if (const auto step = steps.find(ticks - connectedAt); step != steps.end())
        step->second();
}

void UiSelfTest::finish(bool ok, const juce::String& detail)
{
    finished = true;
    std::printf("OPENRIG_UI_SELFTEST %s %s\n", ok ? "PASS" : "FAIL", detail.toRawUTF8());
    std::fflush(stdout);
    if (auto* app = juce::JUCEApplicationBase::getInstance())
    {
        app->setApplicationReturnValue(ok ? 0 : 1);
        app->systemRequestedQuit();
    }
}

void UiSelfTest::ask(const juce::String& script, std::function<void(const juce::var&)> answer)
{
    // The editor owns both the browser and this.
    browser.evaluateJavascript(script, [this, safe = juce::Component::SafePointer<juce::Component>(&browser),
                                        answer = std::move(answer)](juce::WebBrowserComponent::EvaluationResult r) {
        if (safe == nullptr || finished)
            return;
        if (const auto* v = r.getResult())
            answer(*v);
        else
            fail("a script failed: " + r.getError()->message);
    });
}

// The page rendered the rig with the native backend. The bottom bar's Input
// knob reaches the processor, and Output Level, moved as a host would,
// reaches the knob.
void UiSelfTest::checkPage()
{
    at(30, [this] {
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
        ask(script, [this](const juce::var& v) {
            const auto json = parse(v);
            const bool ok = json.is_object() && json.value("native", false) && json.value("zones", 0) > 0 &&
                            json.value("knobs", 0) > 0 && json.value("inputKnob", false);
            if (ok)
                pageDetail = v.toString();
            else
                fail("page check: " + v.toString());
        });
    });
    at(50, [this] {
        const float trim = core.parameters().getRawParameterValue("global.inputTrim")->load();
        if (std::abs(trim - -24.0f) > 0.01f)
            return fail("UI -> C++: input trim is " + juce::String(trim) + ", expected -24");
        auto* out = core.parameters().getParameter("global.outputLevel");
        out->setValueNotifyingHost(out->convertTo0to1(-12.0f)); // as host automation would
    });
    at(70, [this] {
        const char* script = R"js((() => {
            const shown = document.querySelector('footer [role=slider][aria-label="Output"]').getAttribute('aria-valuenow');
            document.querySelector('[aria-label="Preset Browser"]').click();
            return shown;
        })())js";
        ask(script, [this](const juce::var& v) {
            const float shown = static_cast<float>(v.toString().getDoubleValue());
            if (std::abs(shown - -12.0f) > 0.05f)
                fail("C++ -> UI: output knob shows " + juce::String(shown) + ", expected -12");
        });
    });
}

// The Preset Browser loads a factory preset, the Top Bar names it, and
// Cmd/Ctrl+Z undoes it.
void UiSelfTest::checkPresets()
{
    at(90, [this] {
        const char* script = R"js((() => {
            const rows = [...document.querySelectorAll('[aria-label="Presets"][role=grid] [aria-selected]')];
            const row = rows.find((r) => r.textContent.includes('Glass Clean'));
            if (row) row.click();
            return rows.length;
        })())js";
        ask(script, [this](const juce::var& v) {
            const int rows = static_cast<int>(v);
            if (rows < 10)
                fail("presets: the browser listed " + juce::String(rows) + " presets");
        });
    });
    at(110, [this] {
        if (core.session().currentPreset().id != "factory/glass-clean")
            return fail("presets: loaded '" + juce::String(core.session().currentPreset().id) + "'");
        const char* script = R"js((() => {
            const name = document.querySelector('[data-preset-name]').textContent;
            document.querySelector('[aria-label="Close the Preset Browser"]').click();
            window.dispatchEvent(new KeyboardEvent('keydown', { key: 'z', metaKey: true, ctrlKey: true, bubbles: true }));
            return name;
        })())js";
        ask(script, [this](const juce::var& v) {
            if (v.toString() != "Glass Clean")
                fail("presets: the Top Bar shows '" + v.toString() + "'");
        });
    });
    at(130, [this] {
        const auto& h = core.session().history();
        if (!h.canRedo() || h.redoLabel() != "Load Glass Clean")
            return fail("undo: redo label is '" + juce::String(h.redoLabel()) + "'");
        // Routing (M7): switch to a three-way split from the chain strip.
        run("document.querySelector('[aria-label^=\"Three-way split\"]').click()");
    });
}

// A three-way split from the chain strip.
void UiSelfTest::checkRouting()
{
    at(150, [this] {
        if (core.session().rig().chainType() != engine::ChainType::Split3)
            return fail("routing: the chain type is still " +
                        juce::String(engine::chainTypeName(core.session().rig().chainType())));
        const char* script = R"js((() => JSON.stringify({
            lanes: document.querySelectorAll('[data-tone=branch]').length,
            amps: document.querySelectorAll('[data-zone$=".amp"] [data-thumb]').length
        }))())js";
        ask(script, [this](const juce::var& v) {
            const auto json = parse(v);
            if (!json.is_object() || json.value("lanes", 0) != 2 || json.value("amps", 0) != 3)
                fail("routing: the chain strip shows " + v.toString());
        });
    });
}

// The first cab's room opens and its switch works.
void UiSelfTest::checkCabRoom()
{
    at(170, [this] {
        // Cab room (M8): open the first cab and turn its room on.
        run("document.querySelector('[data-zone=\"b0.cab\"] [data-thumb]').click()");
    });
    at(190, [this] {
        const char* script = R"js((() => {
            document.querySelectorAll('.cab-console__tab')[2].click();
            return JSON.stringify({
                mics: document.querySelectorAll('.cab-room__cab .mic__handle').length,
                console: !!document.querySelector('.cab-console')
            });
        })())js";
        ask(script, [this](const juce::var& v) {
            const auto json = parse(v);
            if (!json.is_object() || json.value("mics", 0) != 2 || !json.value("console", false))
                fail("cab room: the view shows " + v.toString());
        });
    });
    at(210, [this] { run("document.querySelector('.cab-roompage [role=switch]').click()"); });
    at(230, [this] {
        const auto& cab = core.session().rig().zone("b0.cab");
        const auto* block = cab.empty() ? nullptr : cab.front().get();
        const int mute = block != nullptr ? block->params().indexOf("room.mute") : -1;
        if (mute < 0 || block->params().get(mute) != 0.0f)
            return fail("cab room: the room switch didn't reach the engine");
        // Mixer (M9): open it from the chain strip.
        run("document.querySelector('.chain-icon--mixer').click()");
    });
}

// Solo on a mic, and an insert on the master.
void UiSelfTest::checkMixer()
{
    at(250, [this] {
        // Three-way split: mic 1, mic 2, room, three buses and the master.
        // Solo mic 1 and open the master's insert menu.
        const char* script = R"js((() => {
            const strips = document.querySelectorAll('[aria-label=Mixer] [data-strip]').length;
            document.querySelector('[aria-label="Solo Mic 1"]').click();
            document.querySelector('section[aria-label=Master] [aria-label^="Add an insert"]').click();
            return strips;
        })())js";
        ask(script, [this](const juce::var& v) {
            const int strips = static_cast<int>(v);
            if (strips != 7)
                fail("mixer: the view shows " + juce::String(strips) + " strips");
        });
    });
    at(260, [this] {
        run(R"js([...document.querySelectorAll('.context-menu button, [role=menuitem]')]
            .find((b) => b.textContent.trim() === 'Plate Reverb').click())js");
    });
    at(280, [this] {
        const auto& cab = core.session().rig().zone("b0.cab");
        const auto* block = cab.empty() ? nullptr : cab.front().get();
        const int solo = block != nullptr ? block->params().indexOf("mic1.solo") : -1;
        if (solo < 0 || block->params().get(solo) != 1.0f)
            return fail("mixer: mic 1's solo didn't reach the engine");
        const auto& master = core.session().rig().zone("master");
        if (master.empty() || master.front()->typeId() != "rack.plate")
            return fail("mixer: the master insert wasn't added");
        // MIDI (M10): open the amp and MIDI-learn its first knob.
        run("document.querySelector('[data-zone=\"b0.amp\"] [data-thumb]').click()");
    });
}

// MIDI Learn from an amp's knob, and cancelling it.
void UiSelfTest::checkMidiLearn()
{
    at(300, [this] {
        run(R"js((() => {
            const dial = document.querySelector('.gear-view .knob__dial');
            const r = dial.getBoundingClientRect();
            dial.dispatchEvent(new MouseEvent('contextmenu', { bubbles: true, clientX: r.x + 5, clientY: r.y + 5 }));
            setTimeout(() => [...document.querySelectorAll('[role=menuitem]')].find((b) => b.textContent === 'MIDI Learn').click(), 50);
        })())js");
    });
    // The gear's pictures come from the app, beside the page: one that isn't served leaves a hole.
    at(310, [this] {
        const char* script = R"js((() => {
            const pictures = [...document.querySelectorAll('img')].filter((i) => i.complete);
            const lost = pictures.filter((i) => !i.naturalWidth).map((i) => i.src);
            if (document.getElementById('loading')) return 'the loading screen is still there';
            return pictures.length ? lost.slice(0, 3).join(', ') : 'none on the page';
        })())js";
        ask(script, [this](const juce::var& v) {
            if (v.toString().isNotEmpty())
                fail("missing pictures: " + v.toString());
        });
    });
    at(320, [this] {
        if (!core.midi().learning())
            return fail("midi: MIDI Learn from a knob didn't reach the engine");
        run("document.querySelector('[role=status] button').click()");
    });
    at(340, [this] {
        if (core.midi().learning())
            return fail("midi: cancelling MIDI Learn didn't reach the engine");
        // The tuner's Advanced mode (M10).
        run("document.querySelector('.chain [title^=Tuner]').click()");
    });
}

// The tuner's Advanced mode, then the MIDI panel.
void UiSelfTest::checkTuner()
{
    at(360, [this] { run("document.querySelectorAll('[aria-label=\"Tuner mode\"] [role=tab]')[1].click()"); });
    at(380, [this] {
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
        ask(script, [this](const juce::var& v) {
            const auto json = parse(v);
            if (!json.is_object() || json.value("selects", 0) != 3 || !json.value("strobe", false))
                fail("tuner: the Advanced view shows " + v.toString());
        });
    });
    at(400, [this] {
        if (core.tuner().settings().temperament != 3)
            return fail("tuner: the temperament didn't reach the engine");
        run("document.querySelector('[aria-label=\"MIDI control\"]').click()");
    });
    at(420, [this] {
        const char* script = R"js((() => {
            const ok = !!document.querySelector('[role=dialog] [role=table]');
            document.querySelector('.modal__close').click();
            return ok;
        })())js";
        ask(script, [this](const juce::var& v) {
            if (!static_cast<bool>(v))
                return fail("midi: the MIDI panel didn't open");
        });
    });
}

// Record a loop on track 1 and close it.
void UiSelfTest::checkLooper()
{
    at(440, [this] {
        run("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => "
            "b.textContent === 'Looper').click()");
    });
    at(470, [this] {
        if (!core.looper().engine().hasStorage())
            return fail("looper: opening the looper didn't enable it");
        run("document.querySelector('[aria-label^=\"Track 1:\"]').click()");
    });
    at(490, [this] {
        // Nothing feeds the processor here, so run blocks to move the
        // looper along.
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 40; ++i)
        {
            buffer.clear();
            processor.processBlock(buffer, midi);
        }
        if (core.looper().engine().status().tracks[0].state != engine::Looper::State::Recording)
            return fail("looper: pressing track 1 didn't start recording");
        run("document.querySelector('[aria-label^=\"Track 1:\"]').click()");
    });
    at(510, [this] {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        buffer.clear();
        processor.processBlock(buffer, midi);
        const auto s = core.looper().engine().status();
        if (s.tracks[0].state != engine::Looper::State::Overdubbing || s.cycle < 40 * 256)
            return fail("looper: pressing track 1 again didn't close the loop");
    });
    at(530, [this] {
        const char* script = R"js((() => {
            const b = document.querySelector('[aria-label^="Track 1:"]');
            return b ? b.className : 'none';
        })())js";
        ask(script, [this](const juce::var& v) {
            const auto cls = v.toString();
            if (!cls.contains("is-overdubbing"))
                fail("looper: the track button shows " + cls);
        });
    });
}

// The recorder opens, track 1 arms and Record starts.
void UiSelfTest::startRecording()
{
    at(550, [this] {
        run("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => "
            "b.textContent === 'Recorder').click()");
    });
    at(590, [this] {
        if (core.recorderSession() == nullptr)
            return fail("recorder: opening the recorder didn't enable it");
        const char* script = R"js((() => {
            const heads = document.querySelectorAll('[data-track-head]').length;
            document.querySelector('[data-track-head] [data-kind=arm]')?.click();
            return heads;
        })())js";
        ask(script, [this](const juce::var& v) {
            if (static_cast<int>(v) != recorder::numTracks)
                fail("recorder: the timeline didn't show 8 tracks");
        });
    });
    at(610, [this] {
        if (!core.recorderSession()->project().tracks[0].arm)
            return fail("recorder: the arm button didn't arm track 1");
        run("document.querySelector('[aria-label=Transport] [data-kind=rec]').click()");
    });
    at(630, [this] {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        for (int i = 0; i < 40; ++i)
        {
            for (int c = 0; c < 2; ++c)
                for (int n = 0; n < 256; ++n)
                    buffer.setSample(c, n, 0.1f * std::sin(0.05f * static_cast<float>(i * 256 + n)));
            processor.processBlock(buffer, midi);
        }
        if (!core.recorder().status().recording)
            return fail("recorder: pressing Record didn't start recording");
        run("document.querySelector('[aria-label=Transport] [data-kind=play]').click()");
    });
}

// Stop, and the take is on the timeline.
void UiSelfTest::checkTake()
{
    at(650, [this] {
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        buffer.clear();
        processor.processBlock(buffer, midi);
        if (core.recorder().status().recording)
            return fail("recorder: pressing Stop didn't stop recording");
    });
    at(680, [this] {
        const auto& clips = core.recorderSession()->project().tracks[0].clips;
        if (clips.size() != 1 || clips[0].length < 40 * 256)
            return fail("recorder: the take didn't land on track 1");
        const char* script =
            R"js((() => document.querySelectorAll('[data-lane]')[0]?.querySelectorAll('[data-clip]').length ?? -1)())js";
        ask(script, [this](const juce::var& v) {
            if (static_cast<int>(v) != 1)
                fail("recorder: the take isn't on the timeline");
        });
    });
}

// Fill the set list from its empty state, and press footswitch 2 on a MIDI
// pedalboard.
void UiSelfTest::checkLive()
{
    at(880, [this] {
        run("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => b.textContent === 'Live').click()");
    });
    at(920, [this] {
        if (!core.live().active())
            return fail("live: opening Live Mode didn't start it");
        run("document.querySelector('[data-use-all]')?.click()");
    });
    at(950, [this] {
        const auto& programs = core.midi().setup().programs;
        if (programs[1].empty())
            return fail("live: Use All Presets didn't fill the set list");
        juce::AudioBuffer<float> buffer(2, 256);
        for (const int value : {127, 0})
        {
            juce::MidiBuffer midi;
            midi.addEvent(juce::MidiMessage::controllerEvent(1, core.midi().setup().live.switches[1].number, value), 0);
            buffer.clear();
            processor.processBlock(buffer, midi);
            core.service();
        }
        if (core.session().currentPreset().id != programs[1])
            return fail("live: footswitch 2 didn't load the bank's second preset");
    });
    at(980, [this] {
        const char* script =
            R"js((() => document.querySelector('.is-current [data-pad-name]')?.textContent ?? '')())js";
        const auto expected = juce::String(core.session().currentPreset().info.name);
        ask(script, [this, expected](const juce::var& v) {
            const auto shown = v.toString();
            if (shown != expected)
                return fail("live: the lit pad shows '" + shown + "', not '" + expected + "'");
            finish(true, pageDetail);
        });
    });
}

} // namespace openrig
