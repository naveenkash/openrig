#include "app/HostParameters.h"

#include "app/Parameters.h"

namespace openrig {

HostParameters::HostParameters(RigSession& s, juce::AudioProcessorValueTreeState& parameters)
    : session(s), hostAutomation(s.retired())
{
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
    {
        auto& slot = hostSlots[static_cast<std::size_t>(i)];
        slot.param = parameters.getParameter(params::automationId(i));
        slot.raw = parameters.getRawParameterValue(params::automationId(i));
    }
}

void HostParameters::process() noexcept
{
    float hostValues[engine::HostAutomation::numSlots];
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
        hostValues[i] = hostSlots[static_cast<std::size_t>(i)].raw->load(std::memory_order_relaxed);
    hostAutomation.process(hostValues);
}

void HostParameters::service()
{
    refresh();
    sync();
}

void HostParameters::setBindings(std::vector<engine::HostBinding> bindings, const std::string& label)
{
    session.beginEdit({}, label);
    session.rig().setHostBindings(std::move(bindings));
    refresh();
}

void HostParameters::refresh()
{
    if (session.rig().revision() == compiledHostRevision && session.rig().hostBindings() == compiledHostBindings)
        return;
    compiledHostRevision = session.rig().revision();
    if (session.rig().hostBindings() != compiledHostBindings)
        ++bindingsRev; // the window shows them beside the MIDI assignments
    compiledHostBindings = session.rig().hostBindings();
    auto next = engine::HostAutomation::compile(session.rig(), compiledHostBindings);
    // A slot that now drives something else starts from its control: the
    // host parameter takes the control's value, not the other way round.
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
    {
        const auto k = static_cast<std::size_t>(i);
        const auto& now = next->slots[k];
        const bool same = hostTargets != nullptr && hostTargets->slots[k].params == now.params &&
                          hostTargets->slots[k].index == now.index && hostTargets->slots[k].block == now.block;
        if (!same)
        {
            auto& slot = hostSlots[k];
            if (now.assigned() && !engine::HostAutomation::matches(now, slot.param->getValue()))
            {
                slot.param->beginChangeGesture();
                slot.param->setValueNotifyingHost(engine::HostAutomation::valueOf(now));
                slot.param->endChangeGesture();
            }
            slot.lastHost = slot.lastPushed = slot.param->getValue();
            // The audio thread measures the host's moves from here. Without
            // this it could only note whatever it found in its first block,
            // and a curve already holding the parameter elsewhere was missed.
            slot.baseline = slot.raw->load(std::memory_order_relaxed);
            ++slot.epoch;
        }
    }
    auto live = engine::HostAutomation::compile(session.rig(), compiledHostBindings);
    for (std::size_t k = 0; k < hostSlots.size(); ++k)
    {
        live->baseline[k] = hostSlots[k].baseline;
        live->epoch[k] = hostSlots[k].epoch;
    }
    hostAutomation.publish(std::move(live));
    hostTargets = std::move(next);
}

void HostParameters::sync()
{
    if (hostTargets == nullptr)
        return;
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
    {
        const auto k = static_cast<std::size_t>(i);
        const auto& target = hostTargets->slots[k];
        if (!target.assigned())
            continue;
        auto& slot = hostSlots[k];
        const float host = slot.param->getValue();
        const bool moved = host != slot.lastHost;
        slot.lastHost = host;
        // In step, or the host has just moved it: the audio thread applies
        // that in its next block.
        if (moved || engine::HostAutomation::matches(target, host))
            continue;
        if (host != slot.lastPushed && hostAutomation.applied(i) != host)
        {
            // The host set a value no audio block has picked up (the host
            // isn't running audio): apply it here.
            if (target.params != nullptr)
                target.params->set(target.index, target.params->spec(target.index).fromNormalised(host));
            else
                target.block->setBypassed(host < 0.5f);
            slot.lastPushed = host;
            continue;
        }
        // The control was moved in the window, by MIDI, by a preset or by
        // undo: the host parameter follows, as a move the host can record.
        slot.param->beginChangeGesture();
        slot.param->setValueNotifyingHost(engine::HostAutomation::valueOf(target));
        slot.param->endChangeGesture();
        slot.lastHost = slot.lastPushed = slot.param->getValue();
    }
}

} // namespace openrig
