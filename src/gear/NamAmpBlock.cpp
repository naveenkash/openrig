#include "gear/NamAmpBlock.h"

#include "dsp/Level.h"
#include "dsp/Util.h"
#include "engine/BackgroundLoader.h"
#include "engine/FileRef.h"
#include "engine/RetireBin.h"

#include <nlohmann/json.hpp>

namespace openrig::gear {

using engine::ParamSpec;

namespace {
enum Param {
    InputGain,
    OutputLevel,
    Normalise,
    Gate,
    GateThreshold,
    GateRelease,
    GateDepth,
    Comp,
    CompPost,
    CompThreshold,
    CompGain,
    CompAttack,
    EqPost,
    Bass,
    BassFreq,
    Mid,
    MidFreq,
    MidQ,
    Treble,
    TrebleFreq,
    Presence,
    Depth,
    ReverbType,
    ReverbTime,
    ReverbPreDelay,
    ReverbColour,
    ReverbMix,
    Mix
};

constexpr int maxDryDelay = 8192;

std::vector<ParamSpec> namParams()
{
    return {
        engine::continuous("inputGain", "Input", -24.0f, 24.0f, 0.0f, "dB"),
        engine::continuous("outputLevel", "Output", -40.0f, 12.0f, 0.0f, "dB"),
        engine::toggle("normalise", "Normalise", true),
        engine::toggle("gate", "Gate", false),
        engine::continuous("gateThreshold", "Threshold", -100.0f, 0.0f, -60.0f, "dB"),
        engine::continuous("gateRelease", "Release", 20.0f, 500.0f, 100.0f, "ms", 120.0f),
        engine::continuous("gateDepth", "Depth", -100.0f, -20.0f, -80.0f, "dB"),
        engine::toggle("comp", "Compressor", false),
        engine::toggle("compPost", "Comp Post", false),
        engine::continuous("compThreshold", "Threshold", -40.0f, 0.0f, -18.0f, "dB"),
        engine::continuous("compGain", "Gain", -12.0f, 24.0f, 0.0f, "dB"),
        engine::continuous("compAttack", "Attack", 1.0f, 51.0f, 10.0f, "ms"),
        engine::toggle("eqPost", "EQ Post", true),
        engine::continuous("bass", "Bass", -12.0f, 12.0f, 0.0f, "dB"),
        engine::continuous("bassFreq", "Bass Freq", 75.0f, 600.0f, 150.0f, "Hz", 200.0f),
        engine::continuous("mid", "Mid", -12.0f, 12.0f, 0.0f, "dB"),
        engine::continuous("midFreq", "Mid Freq", 150.0f, 5000.0f, 800.0f, "Hz", 800.0f),
        engine::continuous("midQ", "Mid Q", 0.2f, 3.0f, 0.7f),
        engine::continuous("treble", "Treble", -12.0f, 12.0f, 0.0f, "dB"),
        engine::continuous("trebleFreq", "Treble Freq", 1000.0f, 4000.0f, 2500.0f, "Hz"),
        engine::continuous("presence", "Presence", -12.0f, 12.0f, 0.0f, "dB"),
        engine::continuous("depth", "Depth", -12.0f, 12.0f, 0.0f, "dB"),
        engine::choice("reverbType", "Reverb", {"Off", "Spring 1", "Spring 2", "Spring 3", "Room", "Plate"}),
        engine::continuous("reverbTime", "Time", 0.3f, 6.0f, 1.5f, "s", 1.5f),
        engine::continuous("reverbPreDelay", "Pre-delay", 0.0f, 200.0f, 0.0f, "ms"),
        engine::continuous("reverbColour", "Colour", -10.0f, 10.0f, 0.0f),
        engine::continuous("reverbMix", "Reverb Mix", 0.0f, 100.0f, 20.0f, "%"),
        engine::continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")};
}

float loudnessGainFor(const dsp::NamModel& model)
{
    const auto& info = model.info();
    if (!info.hasLoudness)
        return 1.0f;
    return dsp::dbToGain(static_cast<float>(NamAmpBlock::loudnessTargetDb - info.loudnessDb));
}
} // namespace

// State shared with loader jobs, which may outlive the block.
struct NamAmpBlock::Shared
{
    mutable std::mutex mutex;
    engine::PrepareSpec spec;
    bool prepared = false;
    std::uint64_t requestId = 0;
    LoadStatus status = LoadStatus::Empty;
    std::string error;
    std::optional<dsp::NamModelInfo> info;
    juce::File file;
    std::string sha256; // of file, for relocating it (F11)
    engine::Mailbox<Slot> mailbox;

    // Called with the mutex held.
    void publish(std::unique_ptr<Slot> slot)
    {
        if (prepared && slot->model != nullptr)
            slot->model->prepare(spec.sampleRate, spec.maxBlockSize);
        std::unique_ptr<Slot> superseded(mailbox.publish(slot.release()));
    }
};

NamAmpBlock::NamAmpBlock(engine::Services s, std::string gearType)
    : Block(std::move(gearType), namParams()), services(s), shared(std::make_shared<Shared>())
{}

NamAmpBlock::~NamAmpBlock() { std::unique_ptr<Slot> a(current), b(incoming), c(retiring); }

void NamAmpBlock::prepare(const engine::PrepareSpec& spec)
{
    // Audio is stopped while prepare() runs, so the audio-thread state can be
    // touched here.
    std::lock_guard lock(shared->mutex);
    shared->spec = spec;
    shared->prepared = true;
    sampleRate = spec.sampleRate;
    maxBlock = spec.maxBlockSize;
    scratch.setSize(2, spec.maxBlockSize);
    gate.prepare(spec.sampleRate);
    compressor.prepare(spec.sampleRate);
    eq.prepare(spec.sampleRate);
    reverb.prepare(spec.sampleRate);
    dryDelay.prepare(maxDryDelay);
    mix.prepare(spec.sampleRate, 0.02);
    mix.reset(params().get(Mix) * 0.01f);
    reverbMix.prepare(spec.sampleRate, 0.02);
    reverbMix.reset(params().get(ReverbMix) * 0.01f);
    gateWasOn = compWasOn = eqWasOn = blendWasOn = false;
    fadeLength = std::max(1, static_cast<int>(crossfadeSeconds * spec.sampleRate));

    if (incoming != nullptr)
    {
        std::unique_ptr<Slot> old(current);
        current = incoming;
        incoming = nullptr;
    }
    std::unique_ptr<Slot> oldRetiring(retiring);
    retiring = nullptr;
    if (current != nullptr && current->model != nullptr)
        current->model->prepare(spec.sampleRate, spec.maxBlockSize);
    if (auto* pending = shared->mailbox.take())
        shared->publish(std::unique_ptr<Slot>(pending));

    currentLatency = current != nullptr && current->model != nullptr ? current->model->latencySamples() : 0;
    inputGain.reset(spec.sampleRate, 0.02);
    outputGain.reset(spec.sampleRate, 0.02);
    // Start at the saved levels rather than ramping in from unity.
    inputGain.setCurrentAndTargetValue(dsp::dbToGain(params().get(InputGain)));
    outputGain.setCurrentAndTargetValue(dsp::dbToGain(params().get(OutputLevel), -40.0f));
    busy = false;
}

void NamAmpBlock::reset() noexcept
{
    if (current != nullptr && current->model != nullptr)
        current->model->reset();
    gate.reset();
    compressor.reset();
    eq.reset();
    reverb.reset();
    dryDelay.reset();
}

double NamAmpBlock::tailSeconds() const noexcept
{
    if (static_cast<int>(std::lround(params().get(ReverbType))) == dsp::CaptureReverb::Off)
        return 0.0;
    return params().get(ReverbTime) + params().get(ReverbPreDelay) * 0.001 + 0.1;
}

void NamAmpBlock::runCompressor(float* data, int n) noexcept
{
    if (!params().getBool(Comp))
    {
        compWasOn = false;
        return;
    }
    if (!compWasOn)
        compressor.reset();
    compWasOn = true;
    compressor.set(params().get(CompThreshold), params().get(CompGain), params().get(CompAttack));
    compressor.process(data, n);
}

void NamAmpBlock::runEq(float* data, int n) noexcept
{
    const auto& p = params();
    const bool on = eq.set({p.get(Bass), p.get(BassFreq), p.get(Mid), p.get(MidFreq), p.get(MidQ), p.get(Treble),
                            p.get(TrebleFreq), p.get(Presence), p.get(Depth)});
    if (on && !eqWasOn)
        eq.reset();
    eqWasOn = on;
    if (on)
        eq.process(data, n);
}

void NamAmpBlock::loadModel(const juce::File& file, const std::string& expectedSha256)
{
    std::uint64_t id = 0;
    {
        std::lock_guard lock(shared->mutex);
        id = ++shared->requestId;
        shared->status = LoadStatus::Loading;
        shared->error.clear();
        shared->file = file;
        shared->sha256 = expectedSha256;
    }
    services.loader->post([s = shared, file, id] {
        std::unique_ptr<dsp::NamModel> model;
        std::string error;
        std::string hash;
        try
        {
            model = dsp::NamModel::load(file.getFullPathName().toStdString());
            hash = engine::sha256Of(file);
        }
        catch (const std::exception& e)
        {
            error = e.what();
        }
        std::lock_guard lock(s->mutex);
        if (id != s->requestId)
            return; // a newer request replaced this one
        if (model == nullptr)
        {
            s->status = LoadStatus::Failed;
            s->error = error;
            return;
        }
        auto slot = std::make_unique<Slot>();
        slot->loudnessGain = loudnessGainFor(*model);
        if (model->info().hasInputLevel)
            slot->levelGain = dsp::dbToGain(static_cast<float>(dsp::fullScaleDbu - model->info().inputLevelDbu));
        s->info = model->info();
        s->sha256 = std::move(hash);
        slot->model = std::move(model);
        s->publish(std::move(slot));
        s->status = LoadStatus::Ready;
    });
}

void NamAmpBlock::clearModel()
{
    std::lock_guard lock(shared->mutex);
    ++shared->requestId;
    shared->status = LoadStatus::Empty;
    shared->error.clear();
    shared->info.reset();
    shared->file = juce::File();
    shared->sha256.clear();
    shared->publish(std::make_unique<Slot>());
}

void NamAmpBlock::saveExtra(nlohmann::json& j) const
{
    std::lock_guard lock(shared->mutex);
    if (shared->file == juce::File())
        return;
    j["model"] = shared->file.getFullPathName().toStdString();
    if (!shared->sha256.empty())
        j["modelSha256"] = shared->sha256;
}

void NamAmpBlock::loadExtra(const nlohmann::json& j)
{
    const auto path = j.value("model", std::string());
    if (path.empty())
    {
        if (modelFile() != juce::File())
            clearModel();
        return;
    }
    const auto sha = j.value("modelSha256", std::string());
    const auto file = engine::resolveFile(path, sha);
    {
        // Already playing this capture: don't reload it (undo, A/B).
        std::lock_guard lock(shared->mutex);
        if (shared->file == file && shared->status != LoadStatus::Failed)
            return;
    }
    loadModel(file, sha);
}

const char* statusName(LoadStatus s) noexcept
{
    switch (s)
    {
    case LoadStatus::Empty:
        return "empty";
    case LoadStatus::Loading:
        return "loading";
    case LoadStatus::Ready:
        return "ready";
    case LoadStatus::Failed:
        return "failed";
    }
    return "empty";
}

void NamAmpBlock::describe(nlohmann::json& j) const
{
    std::lock_guard lock(shared->mutex);
    j["status"] = statusName(shared->status);
    j["error"] = shared->error;
    j["file"] = shared->file.getFullPathName().toStdString();
    if (shared->info.has_value())
    {
        const auto& i = *shared->info;
        j["model"] = {{"name", i.name},
                      {"fileName", i.fileName},
                      {"modeledBy", i.modeledBy},
                      {"gearType", i.gearType},
                      {"toneType", i.toneType},
                      {"architecture", i.architecture},
                      {"sampleRate", i.expectedSampleRate},
                      {"loudness", i.hasLoudness ? nlohmann::json(i.loudnessDb) : nlohmann::json()}};
    }
    else
        j["model"] = nullptr; // said, not left out: the window merges updates, so a missing key would keep the old
                              // capture's name

    j["latency"] = latencySamples();
}

LoadStatus NamAmpBlock::status() const
{
    std::lock_guard lock(shared->mutex);
    return shared->status;
}

std::string NamAmpBlock::errorMessage() const
{
    std::lock_guard lock(shared->mutex);
    return shared->error;
}

std::optional<dsp::NamModelInfo> NamAmpBlock::modelInfo() const
{
    std::lock_guard lock(shared->mutex);
    return shared->info;
}

juce::File NamAmpBlock::modelFile() const
{
    std::lock_guard lock(shared->mutex);
    return shared->file;
}

bool NamAmpBlock::isSettled() const noexcept
{
    return !busy.load() && !shared->mailbox.hasPending() && status() != LoadStatus::Loading;
}

void NamAmpBlock::tryRetire() noexcept
{
    if (retiring != nullptr && services.retireBin != nullptr && services.retireBin->retire(retiring))
        retiring = nullptr;
}

void NamAmpBlock::runSlot(Slot* slot, float* data, int n) noexcept
{
    if (slot == nullptr || slot->model == nullptr)
        return; // pass-through
    if (slot->levelGain != 1.0f)
        juce::FloatVectorOperations::multiply(data, slot->levelGain, n);
    slot->model->process(data, data, n);
    const float g = params().getBool(Normalise) ? slot->loudnessGain : 1.0f;
    if (g != 1.0f)
        juce::FloatVectorOperations::multiply(data, g, n);
}

void NamAmpBlock::process(float* const* io, int, int numSamples) noexcept
{
    tryRetire();
    if (incoming == nullptr && retiring == nullptr)
    {
        if (auto* next = shared->mailbox.take())
        {
            incoming = next;
            fadePos = 0;
            busy = true;
        }
    }

    float* x = io[0];
    const auto& p = params();

    // The dry signal for the mix, delayed by what the model takes.
    mix.setTarget(p.get(Mix) * 0.01f);
    const bool blend = mix.isSmoothing() || mix.targetValue() < 1.0f;
    float* dry = scratch.getWritePointer(1);
    // The line is only fed while it's heard: starting again, it holds
    // whatever was playing the last time, so it starts empty.
    if (blend && !blendWasOn)
        dryDelay.reset();
    blendWasOn = blend;
    if (blend)
    {
        const auto delay =
            static_cast<float>(std::min(currentLatency.load(std::memory_order_relaxed), maxDryDelay - 8));
        for (int i = 0; i < numSamples; ++i)
        {
            dryDelay.push(x[i]);
            dry[i] = dryDelay.read(delay);
        }
    }

    if (p.getBool(Gate))
    {
        if (!gateWasOn)
            gate.reset();
        gate.set(p.get(GateThreshold), p.get(GateRelease), p.get(GateDepth));
        gate.process(x, numSamples);
    }
    gateWasOn = p.getBool(Gate);
    const bool compAfter = p.getBool(CompPost), eqAfter = p.getBool(EqPost);
    if (!compAfter)
        runCompressor(x, numSamples);
    if (!eqAfter)
        runEq(x, numSamples);

    inputGain.setTargetValue(dsp::dbToGain(params().get(InputGain)));
    if (inputGain.isSmoothing() || inputGain.getTargetValue() != 1.0f)
        inputGain.applyGain(x, numSamples);

    if (incoming == nullptr)
    {
        runSlot(current, x, numSamples);
    }
    else
    {
        float* y = scratch.getWritePointer(0);
        juce::FloatVectorOperations::copy(y, x, numSamples);
        runSlot(current, x, numSamples);
        runSlot(incoming, y, numSamples);
        const float invLength = 1.0f / static_cast<float>(fadeLength);
        for (int i = 0; i < numSamples; ++i)
        {
            float from = 0.0f, to = 0.0f;
            dsp::raisedCosine(static_cast<float>(fadePos + i) * invLength, from, to);
            x[i] = x[i] * from + y[i] * to;
        }
        fadePos += numSamples;
        if (fadePos >= fadeLength)
        {
            retiring = current;
            current = incoming;
            incoming = nullptr;
            currentLatency = current->model != nullptr ? current->model->latencySamples() : 0;
            tryRetire();
            busy = false;
        }
    }

    if (eqAfter)
        runEq(x, numSamples);
    if (compAfter)
        runCompressor(x, numSamples);

    reverb.set(static_cast<int>(std::lround(p.get(ReverbType))), p.get(ReverbTime), p.get(ReverbPreDelay),
               p.get(ReverbColour));
    reverbMix.setTarget(p.get(ReverbMix) * 0.01f);
    if (reverb.isOn())
        for (int i = 0; i < numSamples; ++i)
            x[i] += reverbMix.next() * reverb.process(x[i]);
    else
        reverbMix.reset(reverbMix.targetValue());

    outputGain.setTargetValue(dsp::dbToGain(params().get(OutputLevel), -40.0f));
    if (outputGain.isSmoothing() || outputGain.getTargetValue() != 1.0f)
        outputGain.applyGain(x, numSamples);

    if (blend)
        for (int i = 0; i < numSamples; ++i)
        {
            const float wet = mix.next();
            x[i] = x[i] * wet + dry[i] * (1.0f - wet);
        }
}

} // namespace openrig::gear
