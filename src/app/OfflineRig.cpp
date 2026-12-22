#include "app/OfflineRig.h"

namespace openrig {

OfflineRig::OfflineRig(double sampleRate, int inputs, int blockSize) : numInputs(inputs)
{
    session.onRigChanged = [this] { timerCallback(); };
    session.prepare(sampleRate, blockSize);
    timerCallback();
    startTimerHz(30);
}

void OfflineRig::timerCallback()
{
    session.service();
    latency.store(session.engine().latencySamples());
    blocksSettled.store(session.areBlocksSettled());
}

void OfflineRig::process(juce::AudioBuffer<float>& io)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = numInputs; ch < io.getNumChannels(); ++ch)
        io.clear(ch, 0, io.getNumSamples());
    engine::ProcessContext context;
    context.bpm = session.tempo();
    session.engine().process(io, numInputs, context);
}

} // namespace openrig
