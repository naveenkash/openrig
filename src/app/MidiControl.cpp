#include "app/MidiControl.h"

#include "app/Settings.h"

namespace openrig {

void MidiControl::setSetup(engine::MidiSetup setup)
{
    midi = std::move(setup);
    ++midiRev;
    refresh();
    if (saves)
        Settings().set("midi", midi.toJson());
}

void MidiControl::restoreSetup(engine::MidiSetup setup)
{
    midi = std::move(setup);
    ++midiRev;
}

void MidiControl::setPresetBindings(std::vector<engine::MidiBinding> bindings, const std::string& label)
{
    session.beginEdit({}, label);
    session.rig().setMidiBindings(std::move(bindings));
    ++midiRev;
    refresh();
}

void MidiControl::startLearn(bool global, engine::MidiBinding target)
{
    learn = Learn{global, std::move(target)};
    midiRouter.armLearn(true);
    ++midiRev;
}

void MidiControl::cancelLearn()
{
    learn.reset();
    midiRouter.armLearn(false);
    ++midiRev;
}

void MidiControl::refresh()
{
    const auto liveNow = liveOn ? std::optional<engine::LiveProfile>(midi.live) : std::nullopt;
    if (session.rig().revision() == compiledRigRevision && session.rig().midiBindings() == compiledPresetMidi &&
        midi.global == compiledGlobalMidi && liveNow == compiledLive)
        return;
    compiledRigRevision = session.rig().revision();
    if (session.rig().midiBindings() != compiledPresetMidi)
        ++midiRev; // a preset or undo brought other bindings
    compiledPresetMidi = session.rig().midiBindings();
    compiledGlobalMidi = midi.global;
    compiledLive = liveNow;
    midiRouter.publish(engine::MidiRouter::compile(
        session.rig(), midi.global, session.rig().midiBindings(), liveNow ? &*liveNow : nullptr));
}

void MidiControl::setLiveActive(bool on)
{
    liveOn = on;
    refresh();
}

void MidiControl::handle(const engine::MidiEvent& e)
{
    switch (e.type)
    {
    case engine::MidiEvent::Type::Learned:
        if (learn)
            bindLearned(e.number);
        break;
    case engine::MidiEvent::Type::ProgramChange:
    {
        if (midi.programChannel != 0 && midi.programChannel != e.channel)
            break;
        const auto& id = midi.programs[e.number];
        std::string error;
        if (!id.empty() && id != session.currentPreset().id)
            session.loadPreset(id, error);
        break;
    }
    case engine::MidiEvent::Type::Global:
    {
        const auto* id = engine::midiGlobalId(static_cast<engine::MidiGlobal>(e.code));
        if (auto* p = parameters.getParameter(id))
        {
            float n = e.normalised;
            if (e.latch) // flip the switch
                n = p->getValue() >= 0.5f ? 0.0f : 1.0f;
            p->beginChangeGesture();
            p->setValueNotifyingHost(n);
            p->endChangeGesture();
        }
        break;
    }
    case engine::MidiEvent::Type::Command:
        runCommand(e);
        break;
    case engine::MidiEvent::Type::LiveSwitch: // LiveControl takes these
    case engine::MidiEvent::Type::LiveExpression:
        break;
    }
}

void MidiControl::bindLearned(int cc)
{
    auto binding = learn->target;
    binding.cc = cc;
    // A switch that sends only presses (or 127/0 pairs) toggles; a
    // pedal sweeps. Bypass and on/off targets latch by default.
    binding.latch = binding.target == engine::MidiTarget::Bypass || binding.target == engine::MidiTarget::Slot;
    auto add = [&](std::vector<engine::MidiBinding> list) {
        std::erase_if(list, [&](const auto& b) { return b.sameTarget(binding); });
        list.push_back(binding);
        return list;
    };
    const bool global = learn->global;
    learn.reset();
    if (global)
    {
        auto setup = midi;
        setup.global = add(setup.global);
        setSetup(std::move(setup));
    }
    else
    {
        setPresetBindings(add(session.rig().midiBindings()), "MIDI Learn");
    }
}

void MidiControl::runCommand(const engine::MidiEvent& e)
{
    std::string error;
    // An encoder's turn: one preset per message, either way.
    if (const int turn = engine::midiEncoderDirection(static_cast<engine::MidiCommand>(e.code), e.value);
        turn != 0 || static_cast<engine::MidiCommand>(e.code) >= engine::MidiCommand::PresetBrowse)
    {
        if (turn != 0)
            session.stepPreset(turn, error);
        return;
    }
    if (e.value < 64)
        return; // commands act on the press
    switch (static_cast<engine::MidiCommand>(e.code))
    {
    case engine::MidiCommand::PresetNext:
        session.stepPreset(1, error);
        break;
    case engine::MidiCommand::PresetPrev:
        session.stepPreset(-1, error);
        break;
    case engine::MidiCommand::AbToggle:
        session.selectAb(1 - session.activeAbSlot());
        break;
    case engine::MidiCommand::TapTempo:
        session.tapTempo(e.time);
        break;
    default: // the looper's commands act on the audio thread
        break;
    }
}

} // namespace openrig
