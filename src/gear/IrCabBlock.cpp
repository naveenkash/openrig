#include "gear/IrCabBlock.h"

#include "dsp/Fft.h"
#include "dsp/Util.h"
#include "engine/BackgroundLoader.h"
#include "engine/FileRef.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <nlohmann/json.hpp>

namespace openrig::gear {

namespace {
enum Param { On, LowCut, HighCut, Tilt, Size, Volume, Polarity, DelayMs };

std::vector<engine::ParamSpec> cabParams()
{
    return {engine::toggle("on", "Cab", true),
            engine::continuous("lowCut", "Low Cut", 20.0f, 300.0f, 20.0f, "Hz", 80.0f),
            engine::continuous("highCut", "High Cut", 2000.0f, 20000.0f, 20000.0f, "Hz", 8000.0f),
            engine::continuous("tilt", "Tilt", -6.0f, 6.0f, 0.0f, "dB"),
            engine::continuous("size", "Size", 50.0f, 150.0f, 100.0f, "%"),
            engine::continuous("volume", "Volume", -24.0f, 12.0f, 0.0f, "dB"),
            engine::toggle("polarity", "Invert", false),
            engine::continuous("delay", "Delay", 0.0f, IrCabBlock::maxDelayMs, 0.0f, "ms")};
}

constexpr float tiltPivotHz = 800.0f;
} // namespace

namespace {
// As JUCE's convolver sizes a response it resamples.
int lengthAtRate(int samples, double sourceRate, double processRate) noexcept
{
    if (juce::approximatelyEqual(sourceRate, processRate))
        return samples;
    return juce::roundToInt(std::max(1.0, samples / (sourceRate / processRate)));
}
} // namespace

juce::AudioBuffer<float> IrCabBlock::Stamp::apply(const juce::AudioBuffer<float>& mono, double sourceRate)
{
    count = (count + 1) % 8;
    rate = sourceRate;
    padded = mono.getNumSamples() + padding();
    juce::AudioBuffer<float> out(1, padded);
    out.clear();
    out.copyFrom(0, 0, mono, 0, 0, mono.getNumSamples());
    return out;
}

// Steps of at least four samples at any processing rate from 44.1 kHz up,
// so two stamps never look alike after resampling.
int IrCabBlock::Stamp::padding() const noexcept { return count * static_cast<int>(std::ceil(4.0 * rate / 44100.0)); }

int IrCabBlock::Stamp::lengthAt(double processRate) const noexcept { return lengthAtRate(padded, rate, processRate); }

bool IrCabBlock::Stamp::runs(const juce::dsp::Convolution& c, double processRate) const noexcept
{
    return padded > 0 && std::abs(c.getCurrentIRSize() - lengthAt(processRate)) <= 1;
}

struct IrCabBlock::Shared
{
    explicit Shared(juce::dsp::ConvolutionMessageQueue& queue)
        : left(juce::dsp::Convolution::NonUniform{256}, queue), right(juce::dsp::Convolution::NonUniform{256}, queue)
    {}

    juce::dsp::Convolution left, right;
    std::atomic<bool> hasIr{false};
    // Lives here, not in the block: a load can finish after the block has
    // been removed, and only Shared is kept alive by the load.
    std::atomic<bool> stereo{false};
    // A first IR is being built: the cab stays silent until it arrives.
    std::atomic<bool> firstLoadPending{false};

    mutable std::mutex mutex;
    std::uint64_t requestId = 0;
    LoadStatus status = LoadStatus::Empty;
    std::string error;
    juce::File file;
    std::string sha256; // of file, for relocating it (F11)
    juce::String name;
    juce::AudioBuffer<float> source; // normalised IR before stretching
    double sourceRate = 48000.0;
    int length = 0;
    Stamp stamp;                 // of the response the convolvers were last given
    std::atomic<int> pending{0}; // jobs posted to the loader that haven't run yet

    // Loader thread or message thread, with the mutex held. Only one thread
    // ever calls this at a time, as Convolution requires.
    void install(float sizePercent)
    {
        auto ir = IrCabBlock::stretch(source, sizePercent / 100.0, sourceRate);
        length = ir.getNumSamples();
        const bool twoSided = ir.getNumChannels() > 1;
        juce::AudioBuffer<float> l(1, ir.getNumSamples());
        l.copyFrom(0, 0, ir, 0, 0, ir.getNumSamples());
        l = stamp.apply(l, sourceRate);
        const int total = l.getNumSamples();
        left.loadImpulseResponse(std::move(l), sourceRate, juce::dsp::Convolution::Stereo::no,
                                 juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        if (twoSided)
        {
            juce::AudioBuffer<float> r(1, total); // the same padding as the left
            r.clear();
            r.copyFrom(0, 0, ir, 1, 0, ir.getNumSamples());
            right.loadImpulseResponse(std::move(r), sourceRate, juce::dsp::Convolution::Stereo::no,
                                      juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        }
        this->stereo = twoSided;
        hasIr = true;
        firstLoadPending = false;
    }
};

IrCabBlock::IrCabBlock(engine::Services s)
    : Block(typeName, cabParams()), services(s), shared(std::make_shared<Shared>(*s.convolutionQueue))
{}

namespace {
std::vector<engine::ParamSpec> withExtra(std::vector<engine::ParamSpec> extra)
{
    auto all = cabParams();
    all.insert(all.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
    return all;
}
} // namespace

IrCabBlock::IrCabBlock(engine::Services s, std::string gearType, std::vector<engine::ParamSpec> extraParams)
    : Block(std::move(gearType), withExtra(std::move(extraParams))), services(s),
      shared(std::make_shared<Shared>(*s.convolutionQueue))
{}

IrCabBlock::~IrCabBlock() = default;

juce::AudioBuffer<float> IrCabBlock::readIrFile(const juce::File& file, double& sampleRate)
{
    if (!file.existsAsFile())
        throw std::runtime_error("File not found: " + file.getFullPathName().toStdString());
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr)
        throw std::runtime_error("Not a readable audio file: " + file.getFileName().toStdString());
    if (reader->numChannels < 1 || reader->numChannels > 2)
        throw std::runtime_error("IRs must be mono or stereo: " + file.getFileName().toStdString());
    if (reader->sampleRate < 8000.0 || reader->lengthInSamples < 1)
        throw std::runtime_error("The IR is empty or has an invalid sample rate.");

    sampleRate = reader->sampleRate;
    const auto maxLength = static_cast<juce::int64>(maxIrSeconds * sampleRate);
    const int length = static_cast<int>(std::min(reader->lengthInSamples, maxLength));
    juce::AudioBuffer<float> ir(static_cast<int>(reader->numChannels), length);
    reader->read(&ir, 0, length, 0, true, true);

    // A stereo file with identical channels is a mono IR.
    if (ir.getNumChannels() == 2)
    {
        bool same = true;
        for (int i = 0; i < length && same; ++i)
            same = std::abs(ir.getSample(0, i) - ir.getSample(1, i)) < 1.0e-6f;
        if (same)
            ir.setSize(1, length, true);
    }
    normaliseLevel(ir, sampleRate);
    return ir;
}

double IrCabBlock::bandPower(const juce::AudioBuffer<float>& ir, double sampleRate)
{
    // Unity average power gain over the guitar band, measured at log-spaced
    // frequencies. Plain energy normalisation would be unity for white
    // noise, but a cab removes most of the spectrum above 5 kHz, so its
    // passband (where a guitar is) would come out 7-10 dB hot.
    constexpr double lowHz = 100.0, highHz = 4000.0;
    constexpr int points = 96;
    std::size_t n = 4096;
    while (n < static_cast<std::size_t>(ir.getNumSamples()))
        n <<= 1;
    double maxPower = 0.0;
    std::vector<std::complex<double>> spectrum(n);
    for (int ch = 0; ch < ir.getNumChannels(); ++ch)
    {
        std::fill(spectrum.begin(), spectrum.end(), std::complex<double>());
        const float* d = ir.getReadPointer(ch);
        for (int i = 0; i < ir.getNumSamples(); ++i)
            spectrum[static_cast<std::size_t>(i)] = d[i];
        dsp::fft(spectrum);
        double power = 0.0;
        for (int k = 0; k < points; ++k)
        {
            const double hz = lowHz * std::pow(highHz / lowHz, k / static_cast<double>(points - 1));
            const auto bin = static_cast<std::size_t>(std::lround(hz / sampleRate * static_cast<double>(n)));
            power += std::norm(spectrum[std::min(bin, n / 2)]);
        }
        maxPower = std::max(maxPower, power / points);
    }
    return maxPower;
}

void IrCabBlock::normaliseLevel(juce::AudioBuffer<float>& ir, double sampleRate)
{
    const double power = bandPower(ir, sampleRate);
    if (power < 1.0e-12)
        throw std::runtime_error("The IR is silent.");
    ir.applyGain(static_cast<float>(1.0 / std::sqrt(power)));
}

juce::AudioBuffer<float> IrCabBlock::stretch(const juce::AudioBuffer<float>& ir, double factor, double sampleRate)
{
    if (std::abs(factor - 1.0) < 1.0e-3)
        return ir;
    auto out = stretchShape(ir, factor);
    // Keep the level: stretching moves the response, not the volume.
    const double before = bandPower(ir, sampleRate), after = bandPower(out, sampleRate);
    if (before > 1.0e-12 && after > 1.0e-12)
        out.applyGain(static_cast<float>(std::sqrt(before / after)));
    return out;
}

double IrCabBlock::stretchGain(const juce::AudioBuffer<float>& ir, double factor, double sampleRate)
{
    if (std::abs(factor - 1.0) < 1.0e-3)
        return 1.0;
    const double before = bandPower(ir, sampleRate), after = bandPower(stretchShape(ir, factor), sampleRate);
    // As stretch() applies it: through a float.
    return before > 1.0e-12 && after > 1.0e-12 ? static_cast<double>(static_cast<float>(std::sqrt(before / after)))
                                               : 1.0;
}

juce::AudioBuffer<float> IrCabBlock::stretchShape(const juce::AudioBuffer<float>& ir, double factor)
{
    if (std::abs(factor - 1.0) < 1.0e-3)
        return ir;
    const int outLength = std::max(1, static_cast<int>(std::lround(ir.getNumSamples() * factor)));
    juce::AudioBuffer<float> out(ir.getNumChannels(), outLength);
    for (int ch = 0; ch < ir.getNumChannels(); ++ch)
    {
        juce::WindowedSincInterpolator interp;
        // Pad the input so the interpolator can read past the end.
        std::vector<float> padded(static_cast<std::size_t>(ir.getNumSamples() + 256), 0.0f);
        std::copy(ir.getReadPointer(ch), ir.getReadPointer(ch) + ir.getNumSamples(), padded.begin());
        interp.process(1.0 / factor, padded.data(), out.getWritePointer(ch), outLength);
    }
    return out;
}

void IrCabBlock::postToLoader(std::function<void()> job)
{
    // Counted, so "settled" can't be true while a build is still waiting
    // its turn: until it runs, the convolvers hold the response before.
    shared->pending.fetch_add(1, std::memory_order_acq_rel);
    services.loader->post([s = shared, work = std::move(job)] {
        work();
        s->pending.fetch_sub(1, std::memory_order_acq_rel);
    });
}

float IrCabBlock::sizePercent() const noexcept { return params().get(Size); }

void IrCabBlock::applyTone(Tone& tone, float* data, int numSamples) const noexcept
{
    if (tone.version != toneVersion)
    {
        tone.version = toneVersion;
        tone.filters[0].copyCoefficients(hpf[0]);
        tone.filters[1].copyCoefficients(lpf[0]);
        tone.filters[2].copyCoefficients(lowShelf[0]);
        tone.filters[3].copyCoefficients(highShelf[0]);
    }
    if (hpfActive)
        tone.filters[0].process(data, numSamples);
    if (lpfActive)
        tone.filters[1].process(data, numSamples);
    if (tiltActive)
    {
        tone.filters[2].process(data, numSamples);
        tone.filters[3].process(data, numSamples);
    }
}

float IrCabBlock::outputGain() const noexcept { return std::abs(volume.getCurrentValue()) * onMix * arrival; }

void IrCabBlock::prepare(const engine::PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    maxBlock = spec.maxBlockSize;
    const juce::dsp::ProcessSpec ps{spec.sampleRate, static_cast<juce::uint32>(spec.maxBlockSize), 1};
    shared->left.prepare(ps);
    shared->right.prepare(ps);
    delay.prepare(static_cast<int>(std::ceil(maxDelayMs * 0.001 * sampleRate)) + 4);
    dryCopy.setSize(2, spec.maxBlockSize);
    volume.reset(spec.sampleRate, 0.02);
    // Start at the saved level: a block made for a preset mustn't ramp in
    // from unity (a jump in level on load).
    volume.setCurrentAndTargetValue(dsp::dbToGain(params().get(Volume)) * (params().getBool(Polarity) ? -1.0f : 1.0f));
    lastHpf = lastLpf = -1.0f;
    lastTilt = -100.0f;
    onMix = params().getBool(On) ? 1.0f : 0.0f;
    arrival = shared->hasIr.load() ? 1.0f : 0.0f;
    reset();
}

void IrCabBlock::reset() noexcept
{
    shared->left.reset();
    shared->right.reset();
    for (auto* set : {&hpf, &lpf, &lowShelf, &highShelf})
        for (auto& f : *set)
            f.reset();
    delay.reset();
}

void IrCabBlock::postLoad(float size)
{
    std::uint64_t id = 0;
    {
        std::lock_guard lock(shared->mutex);
        id = shared->requestId;
    }
    loadedSize = size;
    postToLoader([s = shared, id, size] {
        std::lock_guard lock(s->mutex);
        if (id != s->requestId || s->source.getNumSamples() == 0)
            return;
        s->install(size);
    });
}

void IrCabBlock::loadIr(const juce::File& file, const std::string& expectedSha256)
{
    std::uint64_t id = 0;
    {
        std::lock_guard lock(shared->mutex);
        id = ++shared->requestId;
        shared->status = LoadStatus::Loading;
        shared->error.clear();
        shared->file = file;
        shared->sha256 = expectedSha256;
        shared->name = file.getFileNameWithoutExtension();
        shared->firstLoadPending = !shared->hasIr.load();
    }
    const float size = params().get(Size);
    loadedSize = size;
    postToLoader([s = shared, file, id, size] {
        double rate = 48000.0;
        juce::AudioBuffer<float> ir;
        std::string error;
        std::string hash;
        try
        {
            ir = readIrFile(file, rate);
            hash = engine::sha256Of(file);
        }
        catch (const std::exception& e)
        {
            error = e.what();
        }
        std::lock_guard lock(s->mutex);
        if (id != s->requestId)
            return;
        if (ir.getNumSamples() == 0)
        {
            s->status = LoadStatus::Failed;
            s->error = error;
            s->firstLoadPending = false;
            return;
        }
        s->source = std::move(ir);
        s->sourceRate = rate;
        s->sha256 = std::move(hash);
        s->install(size);
        s->status = LoadStatus::Ready;
    });
}

void IrCabBlock::loadIr(juce::AudioBuffer<float> ir, double irSampleRate, juce::String displayName)
{
    std::uint64_t id = 0;
    {
        std::lock_guard lock(shared->mutex);
        id = ++shared->requestId;
        shared->status = LoadStatus::Loading;
        shared->error.clear();
        shared->file = juce::File();
        shared->sha256.clear();
        shared->name = displayName;
        shared->firstLoadPending = !shared->hasIr.load();
    }
    const float size = params().get(Size);
    loadedSize = size;
    postToLoader([s = shared, ir = std::move(ir), irSampleRate, id, size]() mutable {
        std::lock_guard lock(s->mutex);
        if (id != s->requestId)
            return;
        try
        {
            normaliseLevel(ir, irSampleRate);
        }
        catch (const std::exception& e)
        {
            s->status = LoadStatus::Failed;
            s->error = e.what();
            s->firstLoadPending = false;
            return;
        }
        s->source = std::move(ir);
        s->sourceRate = irSampleRate;
        s->install(size);
        s->status = LoadStatus::Ready;
    });
}

void IrCabBlock::loadGenerated(std::function<juce::AudioBuffer<float>()> make, double irSampleRate)
{
    std::uint64_t id = 0;
    {
        std::lock_guard lock(shared->mutex);
        id = ++shared->requestId;
        if (!shared->hasIr)
        {
            shared->status = LoadStatus::Loading;
            shared->firstLoadPending = true;
        }
        shared->error.clear();
        shared->file = juce::File();
        shared->sha256.clear();
        shared->name.clear();
    }
    const float size = params().get(Size);
    loadedSize = size;
    postToLoader([s = shared, make = std::move(make), irSampleRate, id, size] {
        {
            std::lock_guard lock(s->mutex);
            if (id != s->requestId) // a newer request is queued: skip the work
                return;
        }
        auto ir = make();
        std::lock_guard lock(s->mutex);
        if (id != s->requestId)
            return;
        s->source = std::move(ir);
        s->sourceRate = irSampleRate;
        s->install(size);
        s->status = LoadStatus::Ready;
    });
}

bool IrCabBlock::isStereoIr() const noexcept { return shared->stereo.load(); }

void IrCabBlock::clearIr()
{
    std::lock_guard lock(shared->mutex);
    ++shared->requestId;
    shared->status = LoadStatus::Empty;
    shared->error.clear();
    shared->file = juce::File();
    shared->sha256.clear();
    shared->name.clear();
    shared->source.setSize(0, 0);
    shared->hasIr = false;
    shared->firstLoadPending = false;
}

void IrCabBlock::saveExtra(nlohmann::json& j) const
{
    std::lock_guard lock(shared->mutex);
    if (shared->file == juce::File())
        return;
    j["ir"] = shared->file.getFullPathName().toStdString();
    if (!shared->sha256.empty())
        j["irSha256"] = shared->sha256;
}

void IrCabBlock::loadExtra(const nlohmann::json& j)
{
    const auto path = j.value("ir", std::string());
    if (path.empty())
    {
        if (irFile() != juce::File())
            clearIr();
        return;
    }
    const auto file = engine::resolveFile(path, j.value("irSha256", std::string()));
    {
        // Already showing this file: don't reload it (undo, A/B, presets
        // that share a cab).
        std::lock_guard lock(shared->mutex);
        if (shared->file == file && shared->status != LoadStatus::Failed)
            return;
    }
    loadIr(file, j.value("irSha256", std::string()));
}

void IrCabBlock::describe(nlohmann::json& j) const
{
    std::lock_guard lock(shared->mutex);
    j["status"] = statusName(shared->status);
    j["error"] = shared->error;
    j["file"] = shared->file.getFullPathName().toStdString();
    j["irName"] = shared->name.toStdString();
    j["irLength"] = shared->length;
    j["irSampleRate"] = shared->sourceRate;
    j["stereo"] = shared->stereo.load();
}

LoadStatus IrCabBlock::status() const
{
    std::lock_guard lock(shared->mutex);
    return shared->status;
}

std::string IrCabBlock::errorMessage() const
{
    std::lock_guard lock(shared->mutex);
    return shared->error;
}

juce::File IrCabBlock::irFile() const
{
    std::lock_guard lock(shared->mutex);
    return shared->file;
}

juce::String IrCabBlock::irName() const
{
    std::lock_guard lock(shared->mutex);
    return shared->name;
}

int IrCabBlock::activeIrLength() const
{
    std::lock_guard lock(shared->mutex);
    if (!shared->hasIr)
        return 0;
    // Without the stamp's padding (see Stamp).
    const int padding =
        shared->stamp.lengthAt(sampleRate) - lengthAtRate(shared->length, shared->sourceRate, sampleRate);
    return std::max(0, shared->left.getCurrentIRSize() - padding);
}

bool IrCabBlock::isSettled() const noexcept
{
    if (shared->pending.load(std::memory_order_acquire) > 0)
        return false;
    std::lock_guard lock(shared->mutex);
    if (shared->status == LoadStatus::Loading || shared->firstLoadPending.load())
        return false;
    if (!shared->hasIr.load() || !params().getBool(On)) // off, the convolver isn't run and takes nothing
        return true;
    // The convolver takes a new response on its own thread; its stamp
    // tells this one from the one before.
    return shared->stamp.runs(shared->left, sampleRate) &&
           (!shared->stereo.load() || shared->stamp.runs(shared->right, sampleRate));
}

int IrCabBlock::loadedIrLength() const
{
    std::lock_guard lock(shared->mutex);
    return shared->length;
}

void IrCabBlock::serviceMessageThread()
{
    // Size changes need the IR re-stretched, which allocates: do it here,
    // once the knob has stopped moving for a moment.
    const float size = params().get(Size);
    if (std::abs(size - loadedSize) > 0.05f && shared->hasIr.load())
        postLoad(size);
}

void IrCabBlock::updateFilters() noexcept
{
    const float hp = params().get(LowCut);
    if (hp != lastHpf)
    {
        ++toneVersion;
        lastHpf = hp;
        hpfActive = hp > 20.5f;
        for (auto& f : hpf)
            f.set(dsp::Biquad::Type::HighPass, sampleRate, hp, 0.707);
    }
    const float lp = params().get(HighCut);
    if (lp != lastLpf)
    {
        ++toneVersion;
        lastLpf = lp;
        lpfActive = lp < 19900.0f && lp < sampleRate * 0.45;
        for (auto& f : lpf)
            f.set(dsp::Biquad::Type::LowPass, sampleRate, lp, 0.707);
    }
    const float tilt = params().get(Tilt);
    if (tilt != lastTilt)
    {
        ++toneVersion;
        lastTilt = tilt;
        tiltActive = std::abs(tilt) > 0.01f;
        for (auto& f : lowShelf)
            f.set(dsp::Biquad::Type::LowShelf, sampleRate, tiltPivotHz, 0.5, -tilt * 0.5);
        for (auto& f : highShelf)
            f.set(dsp::Biquad::Type::HighShelf, sampleRate, tiltPivotHz, 0.5, tilt * 0.5);
    }
}

void IrCabBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    float* l = io[0];
    float* r = numChannels > 1 ? io[1] : nullptr;

    // While the first IR is on its way the cab is silent: an amp without
    // its cab would blare. Once it arrives it fades in (below).
    const bool convolve = shared->hasIr.load(std::memory_order_acquire);
    if (!convolve && shared->firstLoadPending.load(std::memory_order_acquire) && params().getBool(On))
    {
        juce::FloatVectorOperations::clear(l, numSamples);
        if (r != nullptr)
            juce::FloatVectorOperations::clear(r, numSamples);
        arrival = 0.0f;
        return;
    }

    // The cab switch crossfades over ~10 ms; fully off is bit-exact dry.
    const float onTarget = params().getBool(On) ? 1.0f : 0.0f;
    if (onTarget == 0.0f && onMix == 0.0f)
    {
        if (r != nullptr)
            juce::FloatVectorOperations::copy(r, l, numSamples);
        return;
    }
    const bool switching = onMix != onTarget;
    if (switching)
        dryCopy.copyFrom(0, 0, l, numSamples);

    updateFilters();
    const int delaySamples = static_cast<int>(std::lround(params().get(DelayMs) * 0.001 * sampleRate));
    if (delaySamples > 0)
        for (int i = 0; i < numSamples; ++i)
        {
            delay.push(l[i]);
            l[i] = delay.readInteger(delaySamples);
        }
    else
        for (int i = 0; i < numSamples; ++i)
            delay.push(l[i]);

    const bool stereo = convolve && shared->stereo.load(std::memory_order_relaxed) && r != nullptr;
    if (stereo)
        juce::FloatVectorOperations::copy(r, l, numSamples);
    if (convolve)
    {
        float* chans[] = {l};
        juce::dsp::AudioBlock<float> block(chans, 1, static_cast<std::size_t>(numSamples));
        shared->left.process(juce::dsp::ProcessContextReplacing<float>(block));
        if (stereo)
        {
            float* rchans[] = {r};
            juce::dsp::AudioBlock<float> rblock(rchans, 1, static_cast<std::size_t>(numSamples));
            shared->right.process(juce::dsp::ProcessContextReplacing<float>(rblock));
        }
    }

    const int chans = stereo ? 2 : 1;
    for (int ch = 0; ch < chans; ++ch)
    {
        float* d = io[ch];
        const auto c = static_cast<std::size_t>(ch);
        if (hpfActive)
            hpf[c].process(d, numSamples);
        if (lpfActive)
            lpf[c].process(d, numSamples);
        if (tiltActive)
        {
            lowShelf[c].process(d, numSamples);
            highShelf[c].process(d, numSamples);
        }
    }

    const float polarity = params().getBool(Polarity) ? -1.0f : 1.0f;
    volume.setTargetValue(dsp::dbToGain(params().get(Volume)) * polarity);
    for (int ch = 0; ch < chans; ++ch)
    {
        auto v = volume;
        v.applyGain(io[ch], numSamples);
        if (ch == chans - 1)
            volume = v;
    }

    if (switching)
    {
        const float step = 1.0f / static_cast<float>(std::max(1.0, 0.01 * sampleRate));
        for (int i = 0; i < numSamples; ++i)
        {
            onMix = onTarget > onMix ? std::min(onTarget, onMix + step) : std::max(onTarget, onMix - step);
            const float dry = dryCopy.getSample(0, i);
            l[i] = dry + (l[i] - dry) * onMix;
            if (stereo)
                r[i] = dry + (r[i] - dry) * onMix;
        }
    }
    if (r != nullptr && !stereo)
        juce::FloatVectorOperations::copy(r, l, numSamples);

    if (arrival < 1.0f && convolve) // the first IR fading in from silence
    {
        const float step = 1.0f / static_cast<float>(std::max(1.0, 0.01 * sampleRate));
        const int outputs = r != nullptr ? 2 : 1;
        float g = arrival;
        for (int i = 0; i < numSamples; ++i)
        {
            g = std::min(1.0f, g + step);
            for (int ch = 0; ch < outputs; ++ch)
                io[ch][i] *= g;
        }
        arrival = g;
    }
}

} // namespace openrig::gear
