#include "plugin/PluginProcessor.h"
#include "recorder/Session.h"

#include "app/Settings.h"
#include "dsp/Util.h"
#include "engine/FileRef.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "plugin/Parameters.h"
#include "presets/RigState.h"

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
} // namespace

OpenRigProcessor::OpenRigProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "OpenRig", params::createLayout()), engine(services())
{
    inputTrimDb = parameters.getRawParameterValue(params::inputTrim);
    outputLevelDb = parameters.getRawParameterValue(params::outputLevel);
    tunerOnParam = parameters.getRawParameterValue(params::tuner);
    tunerMuteParam = parameters.getRawParameterValue(params::tunerMute);
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
    {
        auto& slot = hostSlots[static_cast<std::size_t>(i)];
        slot.param = parameters.getParameter(params::automationId(i));
        slot.raw = parameters.getRawParameterValue(params::automationId(i));
    }

    // The default rig plays straight away: a crunch amp into a 4x12.
    setChain({createBlock("amp.amberline"), createBlock("cab.vintage412")});
    preset.info.name = "Default Rig";
    // The user's global MIDI map and tuner settings. (wrapperType is set by
    // the time the plugin wrapper or app constructs us.)
    if (usesUserPreferences())
    {
        Settings prefs;
        const auto all = prefs.all();
        midi = engine::MidiSetup::fromJson(all.value("midi", nlohmann::json::object()));
        tunerEngine.setSettings(engine::TunerSettings::fromJson(all.value("tuner", nlohmann::json::object())));
        const auto flag = [&](const char* key, bool fallback) {
            const auto it = all.find(key);
            return it != all.end() && it->is_boolean() ? it->get<bool>() : fallback;
        };
        cabLinkOn = flag("cabLink", true);
        presetTempo = all.value("tempoSource", std::string()) == "preset";
        setCabsBypassed(flag("cabBypass", false));
    }
    refreshMidiMap();
    startTimerHz(30);
}

OpenRigProcessor::~OpenRigProcessor()
{
    stopTimer();
    session.reset(); // its freezer runs a processor of its own
    // Jobs refer to blocks; finish them before anything is torn down.
    loader.stop();
}

std::shared_ptr<engine::Block> OpenRigProcessor::createBlock(const std::string& type)
{
    return gear::Registry::instance().create(type, services());
}

double OpenRigProcessor::measureDiAlignment()
{
    const double rate = getSampleRate() > 0.0 ? getSampleRate() : 48000.0;
    constexpr int block = 512, burst = 4096, total = 32 * block;
    const int maxLag = static_cast<int>(engine::MixerBlock::maxDiDelayMs * 0.001 * rate);

    OpenRigProcessor probe;
    probe.stopTimer();
    probe.setRateAndBufferSizeDetails(rate, block);
    probe.prepareToPlay(rate, block);
    if (!probe.restoreRig(captureRig()))
        return -2.0;
    probe.setCabsBypassed(cabsOff);
    auto& mixer = probe.rig().mixer()->params();
    mixer.set("di.delay", 0.0f);
    for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
    {
        const std::string key = engine::MixerBlock::channelKey(ch);
        mixer.set(key + ".solo", 0.0f);
        mixer.set(key + ".invert", 0.0f);
        mixer.set(key + ".pan", 0.0f);
    }
    const auto listenTo = [&](bool di) {
        for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
            mixer.set(std::string(engine::MixerBlock::channelKey(ch)) + ".mute",
                      (ch == engine::MixerBlock::diChannel) == di ? 0.0f : 1.0f);
    };

    juce::AudioBuffer<float> buffer(2, block);
    juce::MidiBuffer midi;
    const auto runSilence = [&](int blocks) {
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            probe.processBlock(buffer, midi);
            probe.serviceMessageThread();
        }
    };
    // Captures and IRs load in the background, then crossfade in. Nothing
    // is measured until every block plays what it was asked to load.
    const auto settled = [&] {
        if (!probe.isRigSettled() || probe.getEngine().alignmentStale())
            return false;
        for (const auto& b : probe.rig().allBlocks())
            if (!b->isSettled())
                return false;
        return true;
    };
    // The UI waits on this, so not for long: a rig that hasn't loaded in
    // four seconds is reported, not waited out.
    bool ready = false;
    const auto started = juce::Time::getMillisecondCounter();
    for (int i = 0; !ready && juce::Time::getMillisecondCounter() - started < 4000; ++i)
    {
        probe.waitForLoads();
        runSilence(4);
        ready = i >= 4 && settled();
        if (!ready)
            juce::Thread::sleep(2);
    }
    if (!ready)
        return -2.0;
    runSilence(static_cast<int>(0.3 * rate) / block); // crossfades

    // The same noise burst down each path.
    const auto capture = [&](bool di) {
        listenTo(di);
        runSilence(60); // mutes ramp, tails die away
        std::vector<float> out(static_cast<std::size_t>(total));
        juce::Random random(1234);
        int at = 0;
        for (int b = 0; b < total / block; ++b)
        {
            for (int i = 0; i < block; ++i, ++at)
            {
                const float x = at < burst ? (random.nextFloat() * 2.0f - 1.0f) * 0.1f : 0.0f;
                buffer.setSample(0, i, x);
                buffer.setSample(1, i, x);
            }
            probe.processBlock(buffer, midi);
            for (int i = 0; i < block; ++i)
                out[static_cast<std::size_t>(b * block + i)] = 0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i));
        }
        return out;
    };
    const auto direct = capture(true);
    const auto amp = capture(false);

    // The lag where the amp path matches the DI best (either polarity).
    std::vector<double> match(static_cast<std::size_t>(maxLag + 1));
    const int span = total - maxLag;
    double best = 0.0, directEnergy = 0.0, ampEnergy = 0.0;
    int bestLag = 0;
    for (int n = 0; n < span; ++n)
        directEnergy += static_cast<double>(direct[static_cast<std::size_t>(n)]) * direct[static_cast<std::size_t>(n)];
    for (const float v : amp)
        ampEnergy += static_cast<double>(v) * v;
    if (directEnergy < 1.0e-9 || ampEnergy < 1.0e-9)
        return -1.0; // one of the paths is silent: nothing to line up
    for (int lag = 0; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        for (int n = 0; n < span; ++n)
            sum += static_cast<double>(direct[static_cast<std::size_t>(n)]) * amp[static_cast<std::size_t>(n + lag)];
        match[static_cast<std::size_t>(lag)] = std::abs(sum);
        if (std::abs(sum) > best)
        {
            best = std::abs(sum);
            bestLag = lag;
        }
    }
    // Between samples: the peak of a parabola through its neighbours.
    double lag = bestLag;
    if (bestLag > 0 && bestLag < maxLag)
    {
        const double a = match[static_cast<std::size_t>(bestLag - 1)], b = match[static_cast<std::size_t>(bestLag)],
                     c = match[static_cast<std::size_t>(bestLag + 1)];
        if (const double curve = a - 2.0 * b + c; curve < 0.0)
            lag += 0.5 * (a - c) / curve;
    }
    return std::clamp(lag * 1000.0 / rate, 0.0, static_cast<double>(engine::MixerBlock::maxDiDelayMs));
}

void OpenRigProcessor::applyCabBypass()
{
    for (const char* zone : {"b0.cab", "b1.cab", "b2.cab"})
        for (const auto& cab : rigDoc.zone(zone))
            cab->forcedOff.store(cabsOff, std::memory_order_relaxed);
}

void OpenRigProcessor::setCabsBypassed(bool off)
{
    cabsOff = off;
    applyCabBypass();
}

void OpenRigProcessor::rigChanged()
{
    applyCabBypass();
    engine.setSchedule(rigDoc.compile());
    serviceMessageThread();
}

void OpenRigProcessor::setChain(std::vector<std::shared_ptr<engine::Block>> blocks)
{
    rigDoc.clear();
    for (auto& b : blocks)
    {
        if (b == nullptr)
            continue;
        const auto* info = gear::Registry::instance().find(b->typeId());
        const auto category = info != nullptr ? info->category : gear::Category::Stomp;
        std::string zone = "pre";
        if ((category == gear::Category::Amp || category == gear::Category::Capture) && rigDoc.zone("b0.amp").empty())
            zone = "b0.amp";
        else if (category == gear::Category::Cab)
            zone = "b0.cab";
        else if (category == gear::Category::Rack)
            zone = "b0.post";
        if (!rigDoc.insert(zone, -1, b))
            rigDoc.insert("pre", -1, b);
    }
    rigChanged();
}

void OpenRigProcessor::prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock)
{
    inputGain.reset(sampleRate, gainRampSeconds);
    outputGain.reset(sampleRate, gainRampSeconds);
    inputGain.setCurrentAndTargetValue(dbToGain(inputTrimDb->load()));
    outputGain.setCurrentAndTargetValue(dbToGain(outputLevelDb->load()));
    tunerMuteGain.reset(sampleRate, 0.005);
    tunerMuteGain.setCurrentAndTargetValue(tunerOn() && tunerMuted() ? 0.0f : 1.0f);
    tunerEngine.prepare(sampleRate);
    engine.prepare({sampleRate, std::max(16, maximumExpectedSamplesPerBlock)});
    setLatencySamples(engine.latencySamples());
    // Loops are kept at the rate they were recorded at; a new rate starts
    // them afresh.
    if (looper.hasStorage() && sampleRate != preparedRate)
        looper.install(engine::Looper::makeStorage(sampleRate, loopSeconds));
    recorderAudio.prepare(sampleRate, std::max(16, maximumExpectedSamplesPerBlock));
    preparedRate = sampleRate;
    if (session != nullptr)
        session->rateChanged();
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

    // MIDI first, so a pedal's move applies to this block.
    midiRouter.beginBlock();
    for (const auto m : midiMessages)
        midiRouter.handle(m.data, m.numBytes);
    {
        float hostValues[engine::HostAutomation::numSlots];
        for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
            hostValues[i] = hostSlots[static_cast<std::size_t>(i)].raw->load(std::memory_order_relaxed);
        hostAutomation.process(hostValues);
    }

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    // Hosts may leave garbage in output-only channels.
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear(ch, 0, numSamples);

    inputGain.setTargetValue(dbToGain(inputTrimDb->load(std::memory_order_relaxed)));
    outputGain.setTargetValue(dbToGain(outputLevelDb->load(std::memory_order_relaxed)));
    applyGain(buffer, numIn, inputGain);
    // The tuner hears the input before any gear, as the reference app's does.
    const bool tuning = tunerOn();
    if (tuning || tunerEngine.isWatched())
        tunerEngine.push(buffer.getReadPointer(0), numIn > 1 ? buffer.getReadPointer(1) : nullptr, numSamples);

    auto notePeak = [this](std::size_t index, float value) {
        if (value > peaks[index].load(std::memory_order_relaxed))
            peaks[index].store(value, std::memory_order_relaxed);
    };
    notePeak(0, buffer.getMagnitude(0, 0, numSamples));
    notePeak(1, buffer.getMagnitude(numIn > 1 ? 1 : 0, 0, numSamples));

    engine::ProcessContext context;
    context.bpm = tempoBpm.load(std::memory_order_relaxed);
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
    recorderAudio.beginBlock(buffer.getArrayOfReadPointers(), numIn, numSamples);
    if (!recorderAudio.monitorDry())
        engine.process(buffer, numIn, context);
    else if (numIn == 1 && numOut > 1)
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    recorderAudio.afterRig(buffer.getArrayOfReadPointers(), numOut, numSamples);
    // The looper records the rig and plays back before the output level,
    // and so do the recorder's tracks.
    looper.process(buffer.getArrayOfWritePointers(), numOut, numSamples, context.bpm);
    recorderAudio.endBlock(buffer.getArrayOfWritePointers(), numOut, numSamples);
    applyGain(buffer, numOut, outputGain);
    tunerMuteGain.setTargetValue(tuning && tunerMuted() ? 0.0f : 1.0f);
    applyGain(buffer, numOut, tunerMuteGain);
    notePeak(2, buffer.getMagnitude(0, 0, numSamples));
    notePeak(3, buffer.getMagnitude(numOut > 1 ? 1 : 0, 0, numSamples));
}

OpenRigProcessor::MeterValues OpenRigProcessor::takeMeters() noexcept
{
    MeterValues m;
    m.inL = peaks[0].exchange(0.0f);
    m.inR = peaks[1].exchange(0.0f);
    m.outL = peaks[2].exchange(0.0f);
    m.outR = peaks[3].exchange(0.0f);
    return m;
}

void OpenRigProcessor::serviceMessageThread()
{
    handleMidiEvents();
    if (liveOn)
    {
        liveApply(live.tick(juce::Time::getMillisecondCounterHiRes()));
        syncLiveBank();
    }
    refreshMidiMap();
    refreshHostAutomation();
    syncHostAutomation();
    engine.serviceMessageThread();
    if (session != nullptr)
        session->service();
    // A block's latency changed (a capture at another sample rate) or the
    // DI tap moved: compile again so the branches stay aligned.
    if (engine.alignmentStale())
        engine.setSchedule(rigDoc.compile());
    const int latency = engine.latencySamples();
    if (latency != getLatencySamples())
        setLatencySamples(latency);
}

void OpenRigProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    state.setProperty("rig", juce::String(presets::saveRig(rigDoc).dump()), nullptr);
    state.setProperty("uiWidth", uiSize.x, nullptr);
    state.setProperty("uiHeight", uiSize.y, nullptr);
    nlohmann::json meta{{"id", preset.id},
                        {"info", presets::infoToJson(preset.info)},
                        {"modified", preset.modified},
                        {"abActive", abActive},
                        {"abOther", abSlots[static_cast<std::size_t>(1 - abActive)]}};
    state.setProperty("preset", juce::String(meta.dump()), nullptr);
    state.setProperty("midi", juce::String(midi.toJson().dump()), nullptr);
    state.setProperty("tunerSettings", juce::String(tunerEngine.settings().toJson().dump()), nullptr);
    state.setProperty("tempo", appTempo(), nullptr);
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
    {
        midi = engine::MidiSetup::fromJson(
            nlohmann::json::parse(tree.getProperty("midi").toString().toStdString(), nullptr, false));
        ++midiRev;
    }
    if (tree.hasProperty("tunerSettings"))
        tunerEngine.setSettings(engine::TunerSettings::fromJson(
            nlohmann::json::parse(tree.getProperty("tunerSettings").toString().toStdString(), nullptr, false)));
    if (tree.hasProperty("tempo"))
        setAppTempo(static_cast<double>(tree.getProperty("tempo")));
    tree.removeProperty("midi", nullptr);
    tree.removeProperty("tunerSettings", nullptr);
    tree.removeProperty("tempo", nullptr);
    parameters.replaceState(tree);
    if (rigJson.isNotEmpty())
    {
        const auto json = nlohmann::json::parse(rigJson.toStdString(), nullptr, false);
        if (presets::loadRig(json, services(), rigDoc))
            rigChanged();
    }

    // The preset name, modified flag and A/B slots come back with the
    // session; undo history starts fresh.
    undoHistory.clear();
    preset = {};
    abSlots = {};
    abActive = 0;
    const auto meta = nlohmann::json::parse(metaJson.toStdString(), nullptr, false);
    if (meta.is_object())
    {
        preset.id = meta.value("id", std::string());
        preset.info = presets::infoFromJson(meta.value("info", nlohmann::json::object()));
        preset.modified = meta.value("modified", false);
        abActive = std::clamp(meta.value("abActive", 0), 0, 1);
        if (auto other = meta.find("abOther"); other != meta.end() && other->is_object())
            abSlots[static_cast<std::size_t>(1 - abActive)] = *other;
    }
    else
    {
        preset.info.name = "Default Rig";
    }
}

// ------------------------------------------------------------ presets, undo

nlohmann::json OpenRigProcessor::captureRig() const { return presets::saveRig(rigDoc); }

bool OpenRigProcessor::restoreRig(const nlohmann::json& json)
{
    if (presets::applyRigValues(json, rigDoc))
        return true; // same blocks: values only, nothing rebuilt
    // Blocks that survive (same node id and gear) are kept running.
    if (!presets::loadRig(json, services(), rigDoc, &rigDoc))
        return false;
    rigChanged();
    return true;
}

bool OpenRigProcessor::setChainType(engine::ChainType type)
{
    if (type == rigDoc.chainType())
        return true;
    auto before = captureRig();
    if (!presets::loadRig(presets::convertChainType(before, type), services(), rigDoc, &rigDoc))
        return false;
    recordEdit(std::move(before), {}, "Chain type");
    rigChanged();
    return true;
}

recorder::Session& OpenRigProcessor::enableRecorder()
{
    if (session == nullptr)
    {
        recorderAudio.enable();
        session = std::make_unique<recorder::Session>(*this, recorderAudio);
    }
    return *session;
}

nlohmann::json OpenRigProcessor::captureTrackRig() const
{
    return {{"rig", captureRig()},
            {"preset", {{"id", preset.id}, {"info", presets::infoToJson(preset.info)}, {"modified", preset.modified}}}};
}

bool OpenRigProcessor::restoreTrackRig(const nlohmann::json& trackRig)
{
    if (!trackRig.is_object() || !restoreRig(trackRig.value("rig", nlohmann::json())))
        return false;
    const auto meta = trackRig.value("preset", nlohmann::json::object());
    preset.id = meta.value("id", std::string());
    preset.info = presets::infoFromJson(meta.value("info", nlohmann::json::object()));
    preset.modified = meta.value("modified", false);
    abSlots = {};
    abActive = 0;
    return true;
}

nlohmann::json OpenRigProcessor::captureSession() const
{
    return {{"rig", captureRig()}, {"abActive", abActive}, {"abSlots", {abSlots[0], abSlots[1]}}};
}

void OpenRigProcessor::restoreSession(const nlohmann::json& session)
{
    restoreRig(session["rig"]);
    abActive = std::clamp(session.value("abActive", 0), 0, 1);
    abSlots = {session["abSlots"][0], session["abSlots"][1]};
}

void OpenRigProcessor::beginEdit(const std::string& mergeKey, const std::string& label)
{
    recordEdit(captureRig(), mergeKey, label);
}

void OpenRigProcessor::recordEdit(nlohmann::json before, const std::string& mergeKey, const std::string& label)
{
    auto session = captureSession();
    session["rig"] = std::move(before);
    undoHistory.record(std::move(session), mergeKey, label, juce::Time::getMillisecondCounterHiRes());
    preset.modified = true;
}

bool OpenRigProcessor::undo()
{
    auto session = undoHistory.undo(captureSession());
    if (!session)
        return false;
    restoreSession(*session);
    preset.modified = true;
    return true;
}

bool OpenRigProcessor::redo()
{
    auto session = undoHistory.redo(captureSession());
    if (!session)
        return false;
    restoreSession(*session);
    preset.modified = true;
    return true;
}

bool OpenRigProcessor::loadPreset(const std::string& id, std::string& error)
{
    presets::PresetInfo info;
    nlohmann::json rig;
    if (!library.read(id, info, rig, error))
        return false;
    // Files a preset refers to may sit next to it after being shared.
    auto roots = engine::fileSearchRoots();
    if (std::find(roots.begin(), roots.end(), library.userDir()) == roots.end())
    {
        roots.push_back(library.userDir());
        engine::setFileSearchRoots(roots);
    }
    auto before = captureSession();
    if (!restoreRig(rig))
    {
        error = "The preset's rig couldn't be loaded";
        return false;
    }
    undoHistory.record(std::move(before), {}, "Load " + info.name, juce::Time::getMillisecondCounterHiRes());
    if (presetTempo && info.tempo > 0.0)
        setAppTempo(info.tempo);
    preset = {id, info, false};
    abSlots = {};
    abActive = 0;
    return true;
}

bool OpenRigProcessor::loadPresetJson(const nlohmann::json& json, std::string& error)
{
    presets::PresetInfo info;
    nlohmann::json rig;
    if (!presets::parsePreset(json, info, rig, error))
        return false;
    auto before = captureSession();
    if (!restoreRig(rig))
    {
        error = "The preset's rig couldn't be loaded";
        return false;
    }
    undoHistory.record(std::move(before), {}, "Load " + info.name, juce::Time::getMillisecondCounterHiRes());
    if (presetTempo && info.tempo > 0.0)
        setAppTempo(info.tempo);
    if (info.name.empty())
        info.name = "Imported Rig";
    preset = {{}, info, true};
    abSlots = {};
    abActive = 0;
    return true;
}

std::string OpenRigProcessor::savePreset(const presets::PresetInfo& info, bool overwrite, std::string& error)
{
    const bool isUser = preset.id.rfind("user/", 0) == 0;
    auto id = library.save(info, captureRig(), overwrite && isUser ? preset.id : std::string(), error);
    if (id.empty())
        return {};
    preset = {id, info, false};
    preset.info.name = juce::String(info.name).trim().toStdString();
    return id;
}

void OpenRigProcessor::selectAb(int slot)
{
    slot = std::clamp(slot, 0, 1);
    if (slot == abActive)
        return;
    const auto current = captureRig();
    beginEdit({}, slot == 0 ? "Switch to A" : "Switch to B");
    auto& target = abSlots[static_cast<std::size_t>(slot)];
    if (target.is_null())
        target = current; // first visit: B starts as a copy of A
    else
        restoreRig(target);
    abSlots[static_cast<std::size_t>(abActive)] = current;
    target = nullptr; // the active slot lives in the rig itself
    abActive = slot;
}

void OpenRigProcessor::copyAb() { abSlots[static_cast<std::size_t>(1 - abActive)] = captureRig(); }

// ------------------------------------------------------------ MIDI, tuner

void OpenRigProcessor::setTunerSettings(const engine::TunerSettings& s)
{
    tunerEngine.setSettings(s);
    if (usesUserPreferences())
        Settings().set("tuner", tunerEngine.settings().toJson());
}

void OpenRigProcessor::setAppTempo(double bpm) noexcept
{
    tempoBpm.store(std::clamp(bpm, 40.0, 300.0), std::memory_order_relaxed);
}

void OpenRigProcessor::tapTempo(double timeMs)
{
    // A gap of more than two seconds starts a new run of taps.
    if (!taps.empty() && timeMs - taps.back() > 2000.0)
        taps.clear();
    taps.push_back(timeMs);
    if (taps.size() > 6)
        taps.erase(taps.begin());
    if (taps.size() >= 4)
        setAppTempo(60000.0 * static_cast<double>(taps.size() - 1) / (taps.back() - taps.front()));
}

void OpenRigProcessor::enableLooper()
{
    if (!looper.hasStorage())
        looper.install(engine::Looper::makeStorage(preparedRate > 0.0 ? preparedRate : 48000.0, loopSeconds));
}

void OpenRigProcessor::setLooperMaxSeconds(double seconds)
{
    loopSeconds = std::clamp(seconds, 10.0, 600.0);
    if (looper.hasStorage())
        looper.install(engine::Looper::makeStorage(preparedRate > 0.0 ? preparedRate : 48000.0, loopSeconds));
}

void OpenRigProcessor::setMidiSetup(engine::MidiSetup setup)
{
    midi = std::move(setup);
    ++midiRev;
    refreshMidiMap();
    if (usesUserPreferences())
        Settings().set("midi", midi.toJson());
}

void OpenRigProcessor::setPresetMidi(std::vector<engine::MidiBinding> bindings, const std::string& label)
{
    beginEdit({}, label);
    rigDoc.setMidiBindings(std::move(bindings));
    ++midiRev;
    refreshMidiMap();
}

void OpenRigProcessor::setHostBindings(std::vector<engine::HostBinding> bindings, const std::string& label)
{
    beginEdit({}, label);
    rigDoc.setHostBindings(std::move(bindings));
    refreshHostAutomation();
}

void OpenRigProcessor::refreshHostAutomation()
{
    if (rigDoc.revision() == compiledHostRevision && rigDoc.hostBindings() == compiledHostBindings)
        return;
    compiledHostRevision = rigDoc.revision();
    if (rigDoc.hostBindings() != compiledHostBindings)
        ++midiRev; // the window shows them beside the MIDI assignments
    compiledHostBindings = rigDoc.hostBindings();
    auto next = engine::HostAutomation::compile(rigDoc, compiledHostBindings);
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
    auto live = engine::HostAutomation::compile(rigDoc, compiledHostBindings);
    for (std::size_t k = 0; k < hostSlots.size(); ++k)
    {
        live->baseline[k] = hostSlots[k].baseline;
        live->epoch[k] = hostSlots[k].epoch;
    }
    hostAutomation.publish(std::move(live));
    hostTargets = std::move(next);
}

void OpenRigProcessor::syncHostAutomation()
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

void OpenRigProcessor::startMidiLearn(bool global, engine::MidiBinding target)
{
    learn = Learn{global, std::move(target)};
    midiRouter.armLearn(true);
    ++midiRev;
}

void OpenRigProcessor::cancelMidiLearn()
{
    learn.reset();
    midiRouter.armLearn(false);
    ++midiRev;
}

bool OpenRigProcessor::stepPreset(int delta, std::string& error)
{
    const auto list = library.list();
    if (list.empty())
        return false;
    int index = -1;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id == preset.id)
            index = static_cast<int>(i);
    const int n = static_cast<int>(list.size());
    // From an unsaved rig, next is the first preset and previous the last.
    const int next = index < 0 ? (delta > 0 ? 0 : n - 1) : ((index + delta) % n + n) % n;
    return loadPreset(list[static_cast<std::size_t>(next)].id, error);
}

void OpenRigProcessor::refreshMidiMap()
{
    // Recompiled when the rig's blocks, either set of bindings or the Live
    // profile (while Live Mode is open) changed.
    const auto liveNow = liveOn ? std::optional<engine::LiveProfile>(midi.live) : std::nullopt;
    if (rigDoc.revision() == compiledRigRevision && rigDoc.midiBindings() == compiledPresetMidi &&
        midi.global == compiledGlobalMidi && liveNow == compiledLive)
        return;
    compiledRigRevision = rigDoc.revision();
    if (rigDoc.midiBindings() != compiledPresetMidi)
        ++midiRev; // a preset or undo brought other bindings
    compiledPresetMidi = rigDoc.midiBindings();
    compiledGlobalMidi = midi.global;
    compiledLive = liveNow;
    live.configure(midi.live.gestures(), midi.live.holdMs);
    midiRouter.publish(
        engine::MidiRouter::compile(rigDoc, midi.global, rigDoc.midiBindings(), liveNow ? &*liveNow : nullptr));
}

// ---------------------------------------------------------------- Live Mode

void OpenRigProcessor::setLiveActive(bool on)
{
    if (on == liveOn)
        return;
    liveOn = on;
    live.releaseAll();
    // Leaving with the tuner up: put it away.
    if (!on && live.mode() == engine::LiveMode::Tuner)
        liveApply(live.setMode(live.baseMode()));
    if (!on)
        liveLearnTarget = -1, liveCalibration.reset();
    liveSyncedPreset.clear();
    syncLiveBank();
    ++liveRev;
    refreshMidiMap();
}

int OpenRigProcessor::liveBanks() const noexcept
{
    int last = -1;
    for (int i = 0; i < 128; ++i)
        if (!midi.programs[static_cast<std::size_t>(i)].empty())
            last = i;
    return last < 0 ? 1 : last / engine::liveSwitches + 1;
}

std::vector<int> OpenRigProcessor::liveSetList() const
{
    std::vector<int> list;
    for (int i = 0; i < 128; ++i)
        if (!midi.programs[static_cast<std::size_t>(i)].empty())
            list.push_back(i);
    return list;
}

std::vector<std::shared_ptr<engine::Block>> OpenRigProcessor::liveStomps() const
{
    std::vector<std::shared_ptr<engine::Block>> out;
    for (const auto& z : rigDoc.zoneSpecs())
        if (z.role == engine::ZoneRole::Stomps)
            for (const auto& b : rigDoc.zone(z.id))
                if (out.size() < static_cast<std::size_t>(engine::liveSwitches))
                    out.push_back(b);
    return out;
}

void OpenRigProcessor::syncLiveBank()
{
    // The bank follows the loaded preset, however it was loaded.
    if (preset.id == liveSyncedPreset)
        return;
    liveSyncedPreset = preset.id;
    for (int i = 0; i < 128; ++i)
        if (!preset.id.empty() && midi.programs[static_cast<std::size_t>(i)] == preset.id)
        {
            if (liveBankIndex != i / engine::liveSwitches)
            {
                liveBankIndex = i / engine::liveSwitches;
                ++liveRev;
            }
            return;
        }
}

void OpenRigProcessor::liveApply(const std::vector<engine::LiveAction>& actions)
{
    using K = engine::LiveAction::Kind;
    for (const auto& a : actions)
    {
        std::string error;
        switch (a.kind)
        {
        case K::LoadSlot:
        {
            const auto& id = midi.programs[static_cast<std::size_t>(liveBankIndex * engine::liveSwitches + a.arg)];
            if (!id.empty() && id != preset.id)
                loadPreset(id, error);
            break;
        }
        case K::Bank:
        {
            const int banks = liveBanks();
            liveBankIndex = ((liveBankIndex + a.arg) % banks + banks) % banks;
            ++liveRev;
            break;
        }
        case K::Preset:
        {
            // Through the set list; without one, through the library.
            const auto list = liveSetList();
            if (list.empty())
            {
                stepPreset(a.arg, error);
                break;
            }
            int at = -1;
            for (std::size_t i = 0; i < list.size(); ++i)
                if (midi.programs[static_cast<std::size_t>(list[i])] == preset.id)
                    at = static_cast<int>(i);
            const int n = static_cast<int>(list.size());
            const int next = at < 0 ? (a.arg > 0 ? 0 : n - 1) : ((at + a.arg) % n + n) % n;
            loadPreset(midi.programs[static_cast<std::size_t>(list[static_cast<std::size_t>(next)])], error);
            break;
        }
        case K::Stomp:
        {
            const auto stomps = liveStomps();
            if (a.arg < static_cast<int>(stomps.size()))
                stomps[static_cast<std::size_t>(a.arg)]->setBypassed(
                    !stomps[static_cast<std::size_t>(a.arg)]->isBypassed());
            break;
        }
        case K::Mode:
        {
            const auto m = static_cast<engine::LiveMode>(a.arg);
            // The tuner is up only in Tuner mode.
            if (auto* p = parameters.getParameter("global.tuner");
                p != nullptr && (p->getValue() >= 0.5f) != (m == engine::LiveMode::Tuner))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost(m == engine::LiveMode::Tuner ? 1.0f : 0.0f);
                p->endChangeGesture();
            }
            if (m == engine::LiveMode::Looper)
                enableLooper();
            ++liveRev;
            break;
        }
        case K::TapTempo:
            tapTempo(juce::Time::getMillisecondCounterHiRes());
            break;
        case K::LooperTrack:
            looper.post({engine::Looper::Op::Press, static_cast<std::int8_t>(a.arg)});
            break;
        case K::LooperUndo:
            looper.post({engine::Looper::Op::Undo, static_cast<std::int8_t>(a.arg)});
            break;
        case K::LooperPlayStop:
            looper.post({engine::Looper::Op::PlayStop, 0});
            break;
        }
    }
    syncLiveBank();
}

void OpenRigProcessor::liveSwitchMessage(int sw, int value, double timeMs)
{
    if (!midi.live.momentary)
        return liveApply(live.tap(sw)); // latching: every message is a press
    liveApply(value >= 64 ? live.press(sw, timeMs) : live.release(sw, timeMs));
}

void OpenRigProcessor::startLiveLearn(int what)
{
    liveLearnTarget = std::clamp(what, -1, engine::liveSwitches);
    midiRouter.armLearn(liveLearnTarget >= 0);
    ++liveRev;
}

void OpenRigProcessor::startLiveCalibration()
{
    liveCalibration = std::pair{127, 0};
    ++liveRev;
}

void OpenRigProcessor::finishLiveCalibration(bool keep)
{
    if (keep && liveCalibration && liveCalibration->second - liveCalibration->first >= 8)
    {
        auto setup = midi;
        setup.live.expressionMin = liveCalibration->first;
        setup.live.expressionMax = liveCalibration->second;
        setMidiSetup(std::move(setup));
    }
    liveCalibration.reset();
    ++liveRev;
}

void OpenRigProcessor::handleMidiEvents()
{
    using engine::MidiEvent;
    MidiEvent e;
    while (midiRouter.popEvent(e))
    {
        switch (e.type)
        {
        case MidiEvent::Type::Learned:
        {
            if (liveLearnTarget >= 0)
            {
                auto setup = midi;
                if (liveLearnTarget == engine::liveSwitches)
                    setup.live.expressionCc = e.number;
                else
                    setup.live.switches[static_cast<std::size_t>(liveLearnTarget)] = {engine::LiveProfile::Kind::Cc,
                                                                                      e.number};
                liveLearnTarget = -1;
                ++liveRev;
                setMidiSetup(std::move(setup));
                break;
            }
            if (!learn)
                break;
            auto binding = learn->target;
            binding.cc = e.number;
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
                setMidiSetup(std::move(setup));
            }
            else
            {
                setPresetMidi(add(rigDoc.midiBindings()), "MIDI Learn");
            }
            break;
        }
        case MidiEvent::Type::ProgramChange:
        {
            // Learning a Live switch that sends program changes.
            if (liveLearnTarget >= 0 && liveLearnTarget < engine::liveSwitches)
            {
                auto setup = midi;
                setup.live.switches[static_cast<std::size_t>(liveLearnTarget)] = {engine::LiveProfile::Kind::Program,
                                                                                  e.number};
                liveLearnTarget = -1;
                midiRouter.armLearn(false);
                ++liveRev;
                setMidiSetup(std::move(setup));
                break;
            }
            // A Live switch, while Live Mode is open.
            if (liveOn && (midi.live.channel == 0 || midi.live.channel == e.channel))
            {
                bool isSwitch = false;
                for (int i = 0; i < engine::liveSwitches; ++i)
                {
                    const auto& sw = midi.live.switches[static_cast<std::size_t>(i)];
                    if (sw.kind == engine::LiveProfile::Kind::Program && sw.number == e.number)
                    {
                        liveApply(live.tap(i));
                        isSwitch = true;
                    }
                }
                if (isSwitch)
                    break;
            }
            if (midi.programChannel != 0 && midi.programChannel != e.channel)
                break;
            const auto& id = midi.programs[e.number];
            std::string error;
            if (!id.empty() && id != preset.id)
                loadPreset(id, error);
            break;
        }
        case MidiEvent::Type::Global:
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
        case MidiEvent::Type::Command:
        {
            std::string error;
            // An encoder's turn: one preset per message, either way.
            if (const int turn = engine::midiEncoderDirection(static_cast<engine::MidiCommand>(e.code), e.value);
                turn != 0 || static_cast<engine::MidiCommand>(e.code) >= engine::MidiCommand::PresetBrowse)
            {
                if (turn != 0)
                    stepPreset(turn, error);
                break;
            }
            if (e.value < 64)
                break; // commands act on the press
            switch (static_cast<engine::MidiCommand>(e.code))
            {
            case engine::MidiCommand::PresetNext:
                stepPreset(1, error);
                break;
            case engine::MidiCommand::PresetPrev:
                stepPreset(-1, error);
                break;
            case engine::MidiCommand::AbToggle:
                selectAb(1 - abActive);
                break;
            case engine::MidiCommand::TapTempo:
                tapTempo(e.time);
                break;
            default: // the looper's commands act on the audio thread
                break;
            }
            break;
        }
        case MidiEvent::Type::LiveSwitch:
            if (liveOn)
                liveSwitchMessage(e.code, e.value, e.time);
            break;
        case MidiEvent::Type::LiveExpression:
            liveExpressionValue = e.value;
            if (liveCalibration)
                liveCalibration = std::pair{std::min<int>(liveCalibration->first, e.value),
                                            std::max<int>(liveCalibration->second, e.value)};
            break;
        }
    }
}

} // namespace openrig
