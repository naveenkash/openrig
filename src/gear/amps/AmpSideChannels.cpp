#include "gear/amps/AmpSideChannels.h"

#include "dsp/Util.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::gear {

// Kirchhoff at the node where the three branches meet, with +x on the straight branch and -x on the
// crossed one, then the bilinear transform.
void SideChannels::TwoPole::set(const PhaseNetwork& p, double rate) noexcept
{
    const double gs = 1.0 / p.straightOhms, gg = 1.0 / p.groundOhms, tau = p.crossFarads * p.crossOhms;
    const double n2 = p.straightFarads * tau, n1 = p.straightFarads + gs * tau - p.crossFarads, n0 = gs;
    const double shunt = p.straightFarads + p.groundFarads;
    const double d2 = shunt * tau, d1 = shunt + (gs + gg) * tau + p.crossFarads, d0 = gs + gg;
    const double k = 2.0 * rate, a0 = d2 * k * k + d1 * k + d0;
    b0 = (n2 * k * k + n1 * k + n0) / a0;
    b1 = (2.0 * n0 - 2.0 * n2 * k * k) / a0;
    b2 = (n2 * k * k - n1 * k + n0) / a0;
    a1 = (2.0 * d0 - 2.0 * d2 * k * k) / a0;
    a2 = (d2 * k * k - d1 * k + d0) / a0;
}

SideChannels::SideChannels(const SecondChannel* second, const VibratoChannel* vibrato) : plain(second), unit(vibrato) {}

void SideChannels::prepare(double rate, int maxBlockSize, const StackFeed& feed)
{
    sampleRate = rate;
    for (std::size_t c = 0; c < made.size(); ++c)
    {
        made[c].assign(static_cast<std::size_t>(maxBlockSize), 0.0f);
        pointers[c] = made[c].data();
    }
    for (auto* ramp : {&secondGain, &vibratoGain, &swing, &both})
        ramp->prepare(sampleRate, 0.03);
    if (unit != nullptr)
        for (auto& v : voices)
        {
            v.first.set(unit->first, sampleRate);
            v.second.set(unit->second, sampleRate);
            v.lift.setLowPass(sampleRate, unit->liftHz);
            for (std::size_t k = 0; k < v.lowCut.size(); ++k)
                v.lowCut[k].setLowPass(sampleRate, unit->lowCutHz[k]);
        }
    if (plain != nullptr && plain->stack != nullptr)
    {
        // Unity at 1 kHz with the knobs at noon, as the main channel's controls are.
        stack = *plain->stack;
        stack.sourceOhms = feed.sourceOhms;
        stack.loadOhms = feed.loadOhms;
        dsp::ToneStack probe;
        probe.set(stack, sampleRate, feed.bassAtNoon, feed.middleAtNoon, feed.trebleAtNoon);
        stackRecovery = static_cast<float>(1.0 / std::max(1.0e-3, probe.magnitudeAt(1000.0, sampleRate)));
        bass = -1.0;
    }
    if (plain != nullptr && plain->darkHz > 0.0f)
        for (auto& v : voices)
            for (auto& dark : v.dark)
            {
                // The main channel's low-passes run at the tubes' rate. At this one a plain one-pole falls
                // short of them in the top octave, so this is bent to agree with them at 6 kHz.
                const double k = std::tan(std::numbers::pi * 6000.0 / sampleRate) * plain->darkHz / 6000.0;
                dark.b0 = dark.b1 = k / (1.0 + k);
                dark.a1 = (k - 1.0) / (k + 1.0);
            }
    reset();
}

void SideChannels::reset() noexcept
{
    phase = 0.0;
    for (auto& v : voices)
    {
        v.first.z1 = v.first.z2 = v.second.z1 = v.second.z2 = 0.0;
        v.lift.reset();
        for (auto& cut : v.lowCut)
            cut.reset();
        v.stack.reset();
        v.bright.reset();
        for (auto& dark : v.dark)
            dark.z1 = dark.z2 = 0.0;
    }
    for (auto* ramp : {&secondGain, &vibratoGain, &swing, &both})
        ramp->reset(ramp->targetValue());
}

void SideChannels::set(const Settings& now) noexcept
{
    secondGain.setTarget(plain != nullptr ? now.second * dsp::dbToGain(plain->levelDb) : 0.0f);
    if (plain != nullptr && plain->stack != nullptr)
        setTone(now);
    if (unit == nullptr)
        return;
    vibratoGain.setTarget(now.vibrato * dsp::dbToGain(unit->levelDb));
    swing.setTarget(now.running ? unit->swing : 0.0f);
    both.setTarget(now.tremolo ? 0.0f : 1.0f);
    step = unit->speedHz[static_cast<std::size_t>(now.speed)] / sampleRate;
}

void SideChannels::setTone(const Settings& now) noexcept
{
    if (now.bass == bass && now.middle == middle && now.treble == treble && now.brightTurned == brightTurned)
        return;
    bass = now.bass;
    middle = now.middle;
    treble = now.treble;
    brightTurned = now.brightTurned;
    for (auto& v : voices)
    {
        v.stack.set(stack, sampleRate, bass, middle, treble);
        v.bright.copyCoefficients(now.bright);
    }
}

// The pair of tubes share the note between the two networks; `rock` is the oscillator, -1..1.
float SideChannels::throughVibrato(Voice& v, float x, float rock, float two) noexcept
{
    const double a = v.first.process(x), b = v.second.process(x);
    auto y = static_cast<float>(0.5 * ((1.0 + rock) * a + two * (1.0 - rock) * b));
    y += (dsp::dbToGain(unit->liftDb) - 1.0f) * v.lift.highPass(y);
    for (auto& cut : v.lowCut)
        y = cut.highPass(y);
    return y;
}

void SideChannels::process(const float* const* in, int numChannels, int numSamples) noexcept
{
    const auto startSecond = secondGain, startVibrato = vibratoGain, startSwing = swing, startBoth = both;
    const double startPhase = phase;
    const bool toneControls = plain != nullptr && plain->stack != nullptr;
    const bool darkens = plain != nullptr && plain->darkHz > 0.0f;
    for (int c = 0; c < numChannels; ++c)
    {
        auto g2 = startSecond, gv = startVibrato, deep = startSwing, two = startBoth;
        double turn = startPhase;
        auto& v = voices[static_cast<std::size_t>(c)];
        float* out = pointers[static_cast<std::size_t>(c)];
        for (int i = 0; i < numSamples; ++i)
        {
            // Both reach the power stage upside down beside the main channel: one tube fewer on the
            // way, or the phase inverter's other grid.
            float toned = toneControls ? v.bright.process(v.stack.process(in[c][i]) * stackRecovery) : in[c][i];
            if (darkens)
                toned = static_cast<float>(v.dark[1].process(v.dark[0].process(toned)));
            float y = -g2.next() * toned;
            if (unit != nullptr)
            {
                const auto rock = deep.next() * static_cast<float>(std::sin(2.0 * std::numbers::pi * turn));
                y -= gv.next() * throughVibrato(v, in[c][i], rock, two.next());
                turn += step;
                turn -= std::floor(turn);
            }
            out[i] = y;
        }
        if (c == numChannels - 1)
        {
            secondGain = g2;
            vibratoGain = gv;
            swing = deep;
            both = two;
            phase = turn;
        }
    }
}

} // namespace openrig::gear
