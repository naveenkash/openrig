#include "plugin/UiSelfTest.h"

#include "engine/Looper.h"
#include "recorder/Session.h"

namespace openrig {

// Runs blocks with nothing on the input; returns the output's peak.
float UiSelfTest::playSilence(int blocks)
{
    juce::AudioBuffer<float> buffer(2, 256);
    juce::MidiBuffer midi;
    float peak = 0.0f;
    for (int i = 0; i < blocks; ++i)
    {
        buffer.clear();
        processor.processBlock(buffer, midi);
        peak = std::max(peak, buffer.getMagnitude(0, buffer.getNumSamples()));
    }
    return peak;
}

// The Bottom Bar's recorder controls reach the project and the transport.
void UiSelfTest::checkRecorderBar()
{
    at(700, [this] {
        run(R"js((() => {
            const bar = document.querySelector('footer');
            bar.querySelector('[aria-label="Track 3"]').click();
            bar.querySelector('[aria-label=Metronome]').click();
            const speed = bar.querySelector('[aria-label="Playback speed"]');
            Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(speed, '-1');
            speed.dispatchEvent(new Event('input', { bubbles: true }));
            bar.querySelector('[aria-label="Pitch in semitones"]')
                .dispatchEvent(new KeyboardEvent('keydown', { key: 'ArrowUp', bubbles: true }));
            bar.querySelector('[aria-label=Tracks]').click();
        })())js");
    });
    at(720, [this] {
        const auto& doc = core.recorderSession()->project();
        if (doc.selected != 2)
            return fail("bottom bar: the track button didn't select track 3");
        if (!doc.settings.metronome)
            return fail("bottom bar: the metronome button didn't switch the recorder's click on");
        if (std::abs(doc.settings.speed - 0.5f) > 0.01f || std::abs(doc.settings.pitch - 1.0f) > 0.01f)
            return fail("bottom bar: the speed and pitch didn't change");
        ask("(() => !document.querySelector('[data-lane]') && !!document.querySelector('[data-zone]'))()",
            [this](const juce::var& v) {
                if (!static_cast<bool>(v))
                    fail("bottom bar: hiding the tracks didn't show the chain");
            });
        run("document.querySelector('footer [data-kind=play]').click()");
    });
    at(735, [this] {
        playSilence(40);
        const auto s = core.recorder().status();
        if (s.transport != recorder::Recorder::Transport::Playing || s.position <= 0)
            return fail("bottom bar: Play didn't start the transport");
        run("document.querySelector('footer [data-kind=play]').click()");
        run("document.querySelector('footer [aria-label=Rewind]').click()");
    });
    at(750, [this] {
        playSilence(4);
        const auto s = core.recorder().status();
        if (s.transport != recorder::Recorder::Transport::Stopped || s.position != 0)
            return fail("bottom bar: Stop and Rewind didn't bring the transport back to the start");
        run("document.querySelector('footer [aria-label=Tracks]').click()");
        run("[...document.querySelectorAll('[aria-label=Mode] button')].find((b) => b.textContent === 'Rig').click()");
    });
}

// Outside the recorder the metronome sounds on its own.
void UiSelfTest::checkMetronome()
{
    at(765, [this] {
        // The loop from before is still going round with the recorder's test
        // tone on it, as loud as the rig's amp makes it: it would be heard
        // as the click.
        core.looper().engine().post({engine::Looper::Op::ClearAll});
        playSilence(4);
        run("document.querySelector('footer [aria-label=Metronome]').click()");
    });
    at(780, [this] {
        if (!core.looper().engine().settings().metronome)
            return fail("bottom bar: the metronome button didn't switch the click on");
        clickPeak = playSilence(300);
        run("document.querySelector('footer [aria-label=Metronome]').click()");
    });
    at(795, [this] {
        playSilence(20);
        const float quiet = playSilence(300);
        if (core.looper().engine().settings().metronome || clickPeak < 0.01f || clickPeak < 4.0f * quiet)
            return fail("bottom bar: the click peaked at " + juce::String(clickPeak, 4) + " on and " +
                        juce::String(quiet, 4) + " off");
    });
}

// The settings menu opens, and About shows the version this was built as.
void UiSelfTest::checkSettingsMenu()
{
    at(800, [this] { run("document.querySelector('header [aria-label=Settings]').click()"); });
    at(804, [this] {
        run("[...document.querySelectorAll('[role=menuitem]')].find((b) => b.textContent.startsWith('About')).click()");
    });
    at(808, [this] {
        ask("(() => document.querySelector('[role=dialog]')?.textContent ?? 'none')()", [this](const juce::var& v) {
            if (!v.toString().contains("Version " OPENRIG_VERSION))
                fail("top bar: About shows " + v.toString().substring(0, 80));
        });
        run("[...document.querySelectorAll('[role=dialog] button')].find((b) => b.textContent === 'Done').click()");
    });
}

// The scope opens from the bar, draws what the engine sends it, and closing it stops the engine sending.
void UiSelfTest::checkScope()
{
    at(872, [this] {
        run("document.querySelector('footer [aria-label=Scope]').click()");
        run("[...document.querySelectorAll('[aria-label=\"Scope view\"] button')][1].click()");
    });
    at(882, [this] { playSilence(200); });
    at(887, [this] {
        if (!core.scope().isWatched())
            return fail("scope: opening it didn't reach the engine");
        ask(R"js((() => {
            const c = document.querySelector('section[aria-label=Scope] canvas');
            return c.getContext('2d').getImageData(0, 0, c.width, c.height).data.some((v) => v > 60);
        })())js",
            [this](const juce::var& v) {
                if (!static_cast<bool>(v))
                    fail("scope: its screen is blank");
            });
        run("document.querySelector('[aria-label=\"Close the scope\"]').click()");
    });
    at(900, [this] {
        if (core.scope().isWatched())
            fail("scope: closing it didn't reach the engine");
    });
}

// Changing the amp, then a pedal: the stage must never be drawn empty, or with a picture still to load.
void UiSelfTest::checkGearSwitch()
{
    at(815, [this] {
        run(R"js((() => {
            const view = document.querySelector('.gear-view');
            const seen = (window.gearSwitch = { drawn: 0, bad: [] });
            const look = () => {
                seen.drawn++;
                const art = [...view.querySelectorAll('.stage__content .gear-art')];
                const late = [...view.querySelectorAll('.stage__content img')].filter((i) => !i.complete || !i.naturalWidth);
                if (!art.length) seen.bad.push('an empty stage');
                late.forEach((i) => seen.bad.push(i.getAttribute('src')));
            };
            document.querySelector('[data-zone="b0.amp"] [data-thumb]').click();
            setTimeout(() => {
                new MutationObserver(look).observe(view, { childList: true, subtree: true, attributes: true, attributeFilter: ['src'] });
                document.querySelector('.gear-view [aria-label="Next model"]').click();
            }, 400);
            setTimeout(() => document.querySelector('[data-zone="pre"] [data-thumb]').click(), 900);
            setTimeout(() => document.querySelector('[aria-label=Units] [aria-label="Next model"]').click(), 1200);
        })())js");
    });
    at(870, [this] {
        ask("(() => !window.gearSwitch.drawn ? 'nothing changed' : window.gearSwitch.bad.slice(0, 3).join(', '))()",
            [this](const juce::var& v) {
                if (v.toString().isNotEmpty())
                    fail("changing gear showed: " + v.toString());
            });
    });
}

} // namespace openrig
