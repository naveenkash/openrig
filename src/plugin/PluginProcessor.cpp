#include "plugin/PluginProcessor.h"

#include "app/Parameters.h"
#include "dsp/Util.h"

namespace openrig {

namespace {
constexpr double gainRampSeconds = 0.02;

float dbToGain(float db) noexcept { return dsp::dbToGain(db, -60.0f); }

void applyGain(juce::AudioBuffer<float>& buffer, int numChannels,
               juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>& gain) noexcept
{
    const int numSamples = buffer.getNumSamples();
    if (!gain.isSmoothing())
    {
        const float g = gain.getTargetValue();
        if (g != 1.0f)
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.applyGain(ch, 0, numSamples, g);
        return;
    }
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = gain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer(ch)[i] *= g;
    }
}

nlohmann::json parseJson(const juce::String& text) { return nlohmann::json::parse(text.toStdString(), nullptr, false); }
} // namespace

OpenRigProcessor::OpenRigProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "OpenRig", params::createLayout()),
      inputTrimDb(parameters.getRawParameterValue(params::inputTrim)),
      outputLevelDb(parameters.getRawParameterValue(params::outputLevel)), appCore(*this, parameters)
{
    startTimerHz(30);
}

OpenRigProcessor::~OpenRigProcessor() { stopTimer(); }

void OpenRigProcessor::prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock)
{
    inputGain.reset(sampleRate, gainRampSeconds);
    outputGain.reset(sampleRate, gainRampSeconds);
    inputGain.setCurrentAndTargetValue(dbToGain(inputTrimDb->load() + appCore.inputCalibrationDb()));
    outputGain.setCurrentAndTargetValue(dbToGain(outputLevelDb->load()));
    tunerMuteGain.reset(sampleRate, 0.005);
    tunerMuteGain.setCurrentAndTargetValue(appCore.tunerOn() && appCore.tunerMuted() ? 0.0f : 1.0f);
    appCore.prepare(sampleRate, maximumExpectedSamplesPerBlock);
}

void OpenRigProcessor::releaseResources() {}

bool OpenRigProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    // Stereo in to mono out would drop a channel silently, so it is not offered.
    return inOk && outOk && in.size() <= out.size();
}

void OpenRigProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    auto& midiRouter = appCore.midi().router();
    auto& recorder = appCore.recorder();
    auto& tuner = appCore.tuner();

    // MIDI first, so a pedal's move applies to this block.
    midiRouter.beginBlock();
    for (const auto m : midiMessages)
        midiRouter.handle(m.data, m.numBytes);
    appCore.hostParameters().process();

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // Hosts may leave garbage in output-only channels.
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    inputGain.setTargetValue(dbToGain(inputTrimDb->load(std::memory_order_relaxed) + appCore.inputCalibrationDb()));
    outputGain.setTargetValue(dbToGain(outputLevelDb->load(std::memory_order_relaxed)));
    applyGain(buffer, numIn, inputGain);
    // The tuner hears the input before any gear, as the reference app's does.
    const bool tuning = appCore.tunerOn();
    if (tuning || tuner.isWatched())
        tuner.push(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, numSamples);

    auto& scope = appCore.scope();
    scope.pushInput(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, numSamples);

    appCore.takeMemory().push(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, numSamples);

    auto& meters = appCore.meters();
    meters.note(PeakMeters::InL, buffer.getMagnitude(0, 0, numSamples));
    meters.note(PeakMeters::InR, buffer.getMagnitude(numIn > 1 ? 1 : 0, 0, numSamples));

    engine::ProcessContext context;
    context.bpm = appCore.session().tempo();
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
        {
            if (auto bpm = position->getBpm())
                context.bpm = *bpm;
            if (auto ppq = position->getPpqPosition())
                context.ppqPosition = *ppq;
            context.playing = position->getIsPlaying();
        }

    // The recorder records the input; with the selected track's rig off it
    // passes the input on as it is.
    recorder.beginBlock(buffer.getArrayOfReadPointers(), numIn, numSamples);
    if (!recorder.monitorDry())
        appCore.session().engine().process(buffer, numIn, context);
    else if (numIn == 1 && numOut > 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    recorder.afterRig(buffer.getArrayOfReadPointers(), numOut, numSamples);
    // The looper records the rig and plays back before the output level,
    // and so do the recorder's tracks.
    appCore.looper().engine().process(buffer.getArrayOfWritePointers(), numOut, numSamples, context.bpm);
    recorder.endBlock(buffer.getArrayOfWritePointers(), numOut, numSamples);
    applyGain(buffer, numOut, outputGain);
    tunerMuteGain.setTargetValue(tuning && appCore.tunerMuted() ? 0.0f : 1.0f);
    applyGain(buffer, numOut, tunerMuteGain);
    scope.pushOutput(buffer.getReadPointer(0), numOut > 1 ? buffer.getReadPointer(1) : nullptr, numSamples);
    meters.note(PeakMeters::OutL, buffer.getMagnitude(0, 0, numSamples));
    meters.note(PeakMeters::OutR, buffer.getMagnitude(numOut > 1 ? 1 : 0, 0, numSamples));
}

void OpenRigProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto& session = appCore.session();
    auto state = parameters.copyState();
    state.setProperty("rig", juce::String(session.captureRig().dump()), nullptr);
    state.setProperty("uiWidth", uiSize.x, nullptr);
    state.setProperty("uiHeight", uiSize.y, nullptr);
    state.setProperty("preset", juce::String(session.savePresetState().dump()), nullptr);
    state.setProperty("midi", juce::String(appCore.midi().setup().toJson().dump()), nullptr);
    state.setProperty("tunerSettings", juce::String(appCore.tuner().settings().toJson().dump()), nullptr);
    state.setProperty("tempo", session.tempo(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void OpenRigProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr || !xml->hasTagName(parameters.state.getType()))
        return;
    auto tree = juce::ValueTree::fromXml(*xml);
    const auto rigJson = tree.getProperty("rig").toString();
    tree.removeProperty("rig", nullptr);
    if (tree.hasProperty("uiWidth") && tree.hasProperty("uiHeight"))
        uiSize = {std::clamp(static_cast<int>(tree.getProperty("uiWidth")), 900, 1800),
                  std::clamp(static_cast<int>(tree.getProperty("uiHeight")), 600, 1200)};
    tree.removeProperty("uiWidth", nullptr);
    tree.removeProperty("uiHeight", nullptr);
    const auto metaJson = tree.getProperty("preset").toString();
    tree.removeProperty("preset", nullptr);
    // The session's MIDI map and tuner settings, if it saved them.
    if (tree.hasProperty("midi"))
        appCore.midi().restoreSetup(engine::MidiSetup::fromJson(parseJson(tree.getProperty("midi").toString())));
    if (tree.hasProperty("tunerSettings"))
        appCore.tuner().setSettings(
            engine::TunerSettings::fromJson(parseJson(tree.getProperty("tunerSettings").toString())));
    if (tree.hasProperty("tempo"))
        appCore.session().setTempo(static_cast<double>(tree.getProperty("tempo")));
    tree.removeProperty("midi", nullptr);
    tree.removeProperty("tunerSettings", nullptr);
    tree.removeProperty("tempo", nullptr);
    parameters.replaceState(tree);
    // The preset name, modified flag and A/B slots come back with the rig.
    appCore.session().restoreState(parseJson(rigJson), parseJson(metaJson));
}

} // namespace openrig
