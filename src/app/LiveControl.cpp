#include "app/LiveControl.h"

#include "app/Parameters.h"

namespace openrig {

void LiveControl::setActive(bool on)
{
    if (on == liveOn)
        return;
    liveOn = on;
    live.releaseAll();
    // Leaving with the tuner up: put it away.
    if (!on && live.mode() == engine::LiveMode::Tuner)
        apply(live.setMode(live.baseMode()));
    if (!on)
        liveLearnTarget = -1, liveCalibration.reset();
    liveSyncedPreset.clear();
    syncBank();
    midi.setLiveActive(on);
    configure();
}

int LiveControl::banks() const noexcept
{
    int last = -1;
    for (int i = 0; i < 128; ++i)
        if (!program(i).empty())
            last = i;
    return last < 0 ? 1 : last / engine::liveSwitches + 1;
}

std::vector<int> LiveControl::setList() const
{
    std::vector<int> list;
    for (int i = 0; i < 128; ++i)
        if (!program(i).empty())
            list.push_back(i);
    return list;
}

std::vector<std::shared_ptr<engine::Block>> LiveControl::stomps() const
{
    std::vector<std::shared_ptr<engine::Block>> out;
    for (const auto& z : session.rig().zoneSpecs())
        if (z.role == engine::ZoneRole::Stomps)
            for (const auto& b : session.rig().zone(z.id))
                if (out.size() < static_cast<std::size_t>(engine::liveSwitches))
                    out.push_back(b);
    return out;
}

void LiveControl::syncBank()
{
    // The bank follows the loaded preset, however it was loaded.
    if (session.currentPreset().id == liveSyncedPreset)
        return;
    liveSyncedPreset = session.currentPreset().id;
    for (int i = 0; i < 128; ++i)
        if (!session.currentPreset().id.empty() && program(i) == session.currentPreset().id)
        {
            liveBankIndex = i / engine::liveSwitches;
            return;
        }
}

void LiveControl::apply(const std::vector<engine::LiveAction>& actions)
{
    using K = engine::LiveAction::Kind;
    for (const auto& a : actions)
    {
        std::string error;
        switch (a.kind)
        {
        case K::LoadSlot:
            if (const auto& id = program(liveBankIndex * engine::liveSwitches + a.arg);
                !id.empty() && id != session.currentPreset().id)
                session.loadPreset(id, error);
            break;
        case K::Bank:
        {
            const int n = banks();
            liveBankIndex = ((liveBankIndex + a.arg) % n + n) % n;
            break;
        }
        case K::Preset:
            stepSetList(a.arg);
            break;
        case K::Stomp:
        {
            const auto blocks = stomps();
            if (a.arg < static_cast<int>(blocks.size()))
                blocks[static_cast<std::size_t>(a.arg)]->setBypassed(
                    !blocks[static_cast<std::size_t>(a.arg)]->isBypassed());
            break;
        }
        case K::Mode:
            modeChanged(static_cast<engine::LiveMode>(a.arg));
            break;
        case K::TapTempo:
            session.tapTempo(juce::Time::getMillisecondCounterHiRes());
            break;
        case K::LooperTrack:
            looper.engine().post({engine::Looper::Op::Press, static_cast<std::int8_t>(a.arg)});
            break;
        case K::LooperUndo:
            looper.engine().post({engine::Looper::Op::Undo, static_cast<std::int8_t>(a.arg)});
            break;
        case K::LooperPlayStop:
            looper.engine().post({engine::Looper::Op::PlayStop, 0});
            break;
        }
    }
    syncBank();
}

void LiveControl::stepSetList(int delta)
{
    std::string error;
    // Without a set list, through the library.
    const auto list = setList();
    if (list.empty())
    {
        session.stepPreset(delta, error);
        return;
    }
    int at = -1;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (program(list[i]) == session.currentPreset().id)
            at = static_cast<int>(i);
    const int n = static_cast<int>(list.size());
    const int next = at < 0 ? (delta > 0 ? 0 : n - 1) : ((at + delta) % n + n) % n;
    session.loadPreset(program(list[static_cast<std::size_t>(next)]), error);
}

void LiveControl::modeChanged(engine::LiveMode m)
{
    // The tuner is up only in Tuner mode.
    if (auto* p = parameters.getParameter(params::tuner);
        p != nullptr && (p->getValue() >= 0.5f) != (m == engine::LiveMode::Tuner))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(m == engine::LiveMode::Tuner ? 1.0f : 0.0f);
        p->endChangeGesture();
    }
    if (m == engine::LiveMode::Looper)
        looper.enable();
}

void LiveControl::switchMessage(int sw, int value, double timeMs)
{
    if (!midi.setup().live.momentary)
        return apply(live.tap(sw)); // latching: every message is a press
    apply(value >= 64 ? live.press(sw, timeMs) : live.release(sw, timeMs));
}

void LiveControl::startLearn(int what)
{
    liveLearnTarget = std::clamp(what, -1, engine::liveSwitches);
    midi.router().armLearn(liveLearnTarget >= 0);
}

void LiveControl::startCalibration() { liveCalibration = std::pair{127, 0}; }

void LiveControl::finishCalibration(bool keep)
{
    if (keep && liveCalibration && liveCalibration->second - liveCalibration->first >= 8)
    {
        auto setup = midi.setup();
        setup.live.expressionMin = liveCalibration->first;
        setup.live.expressionMax = liveCalibration->second;
        midi.setSetup(std::move(setup));
    }
    liveCalibration.reset();
}

void LiveControl::learned(engine::LiveProfile::Kind kind, int number)
{
    auto setup = midi.setup();
    if (liveLearnTarget == engine::liveSwitches)
        setup.live.expressionCc = number;
    else
        setup.live.switches[static_cast<std::size_t>(liveLearnTarget)] = {kind, number};
    liveLearnTarget = -1;
    midi.setSetup(std::move(setup));
}

bool LiveControl::programSwitch(const engine::MidiEvent& e)
{
    const auto& profile = midi.setup().live;
    if (!liveOn || (profile.channel != 0 && profile.channel != e.channel))
        return false;
    bool isSwitch = false;
    for (int i = 0; i < engine::liveSwitches; ++i)
    {
        const auto& sw = profile.switches[static_cast<std::size_t>(i)];
        if (sw.kind == engine::LiveProfile::Kind::Program && sw.number == e.number)
        {
            apply(live.tap(i));
            isSwitch = true;
        }
    }
    return isSwitch;
}

bool LiveControl::handle(const engine::MidiEvent& e)
{
    using Type = engine::MidiEvent::Type;
    configure();
    switch (e.type)
    {
    case Type::Learned:
        if (liveLearnTarget < 0)
            return false;
        learned(engine::LiveProfile::Kind::Cc, e.number);
        return true;
    case Type::ProgramChange:
        // Learning a switch that sends program changes.
        if (liveLearnTarget >= 0 && liveLearnTarget < engine::liveSwitches)
        {
            midi.router().armLearn(false);
            learned(engine::LiveProfile::Kind::Program, e.number);
            return true;
        }
        return programSwitch(e);
    case Type::LiveSwitch:
        if (liveOn)
            switchMessage(e.code, e.value, e.time);
        return true;
    case Type::LiveExpression:
        liveExpressionValue = e.value;
        if (liveCalibration)
            liveCalibration = std::pair{
                std::min<int>(liveCalibration->first, e.value), std::max<int>(liveCalibration->second, e.value)};
        return true;
    case Type::Global:
    case Type::Command:
        return false;
    }
    return false;
}

void LiveControl::service()
{
    if (!liveOn)
        return;
    configure();
    apply(live.tick(juce::Time::getMillisecondCounterHiRes()));
}

} // namespace openrig
