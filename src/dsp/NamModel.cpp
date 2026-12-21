#include "dsp/NamModel.h"

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"

#include <numbers>

// The resampler comes from iPlug2 and expects its PI constant.
namespace iplug {
inline constexpr double PI = std::numbers::pi;
}

#include "dsp/ResamplingContainer/Dependencies/LanczosResampler.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <stdexcept>

namespace openrig::dsp {

namespace {
// Host samples handed to the resampler in one go. Keeps the model's buffers
// small and well inside the resampler's ring.
constexpr int resampleChunk = 256;
} // namespace

// Runs the model at its own sample rate inside a host-rate stream:
// host -> Lanczos -> model -> Lanczos -> host. Unlike NAM's
// ResamplingContainer it never throws or prints on the audio thread.
struct NamModel::Resampler
{
    using Lanczos = ::dsp::LanczosResampler<double, 1, 12>;

    Resampler(double hostRate, double modelRate)
        : up(std::make_unique<Lanczos>(static_cast<float>(hostRate), static_cast<float>(modelRate))),
          down(std::make_unique<Lanczos>(static_cast<float>(modelRate), static_cast<float>(hostRate))),
          maxInner(static_cast<int>(std::ceil(resampleChunk * modelRate / hostRate)) + 16),
          innerIn(static_cast<std::size_t>(maxInner)), innerOut(static_cast<std::size_t>(maxInner)),
          zeros(4096, 0.0)
    {
    }

    // Primes the chain with silence so the first real block yields a full
    // output. Returns the resulting latency in host samples.
    template <typename Fn>
    int warmUp(Fn&& runModel)
    {
        const auto mid = down->GetNumSamplesRequiredFor(1);
        latency = static_cast<int>(up->GetNumSamplesRequiredFor(mid));
        double* z = zeros.data();
        for (int remaining = latency; remaining > 0;)
        {
            const int n = std::min(remaining, static_cast<int>(zeros.size()));
            up->PushBlock(&z, static_cast<std::size_t>(n));
            remaining -= n;
        }
        drainUp(runModel);
        up->RenormalizePhases();
        down->RenormalizePhases();
        return latency;
    }

    template <typename Fn>
    void drainUp(Fn&& runModel) noexcept
    {
        double* in = innerIn.data();
        double* out = innerOut.data();
        while (up->GetNumSamplesRequiredFor(1) == 0)
        {
            const auto got = up->PopBlock(&in, static_cast<std::size_t>(maxInner));
            if (got == 0)
                break;
            runModel(in, out, static_cast<int>(got));
            down->PushBlock(&out, got);
        }
    }

    template <typename Fn>
    void process(double* io, int n, Fn&& runModel) noexcept
    {
        up->PushBlock(&io, static_cast<std::size_t>(n));
        drainUp(runModel);
        const auto got = static_cast<int>(down->PopBlock(&io, static_cast<std::size_t>(n)));
        for (int i = got; i < n; ++i)
            io[i] = got > 0 ? io[got - 1] : 0.0;
        up->RenormalizePhases();
        down->RenormalizePhases();
    }

    void clear() noexcept
    {
        up->ClearBuffer();
        down->ClearBuffer();
    }

    std::unique_ptr<Lanczos> up, down;
    int maxInner;
    std::vector<double> innerIn, innerOut, zeros;
    int latency = 0;
};

NamModel::NamModel() = default;
NamModel::~NamModel() = default;

std::unique_ptr<NamModel> NamModel::load(const std::filesystem::path& file)
{
    if (!std::filesystem::exists(file))
        throw std::runtime_error("File not found: " + file.string());

    auto result = std::make_unique<NamModel>();
    try
    {
        nam::DspLoadOptions options;
        options.prewarm = false; // prewarmed in prepare(), at the real rate
        result->model = nam::get_dsp(file, options);
    }
    catch (const std::exception& e)
    {
        throw std::runtime_error("Not a valid NAM capture: " + std::string(e.what()));
    }
    if (result->model == nullptr)
        throw std::runtime_error("Not a valid NAM capture: " + file.filename().string());
    if (result->model->NumInputChannels() != 1 || result->model->NumOutputChannels() != 1)
        throw std::runtime_error("Only mono captures are supported: " + file.filename().string());

    auto& info = result->modelInfo;
    info.fileName = file.filename().string();
    info.name = file.stem().string();
    const double rate = result->model->GetExpectedSampleRate();
    info.expectedSampleRate = rate > 0.0 ? rate : 48000.0;
    info.hasLoudness = result->model->HasLoudness();
    info.loudnessDb = info.hasLoudness ? result->model->GetLoudness() : 0.0;
    info.hasInputLevel = result->model->HasInputLevel();
    info.inputLevelDbu = info.hasInputLevel ? result->model->GetInputLevel() : 0.0;

    // Descriptive metadata isn't exposed by the DSP object; read it from the
    // JSON. Failures here are not fatal.
    try
    {
        std::ifstream stream(file);
        const auto json = nlohmann::json::parse(stream, nullptr, false);
        if (json.is_object())
        {
            info.architecture = json.value("architecture", "");
            if (auto it = json.find("metadata"); it != json.end() && it->is_object())
            {
                auto text = [&](const char* key) {
                    auto v = it->find(key);
                    return v != it->end() && v->is_string() ? v->get<std::string>() : std::string();
                };
                if (auto n = text("name"); !n.empty())
                    info.name = n;
                info.modeledBy = text("modeled_by");
                info.gearType = text("gear_type");
                info.toneType = text("tone_type");
            }
        }
    }
    catch (...)
    {
    }
    return result;
}

void NamModel::prepare(double hostSampleRate, int maxBlockSize)
{
    hostRate = hostSampleRate;
    maxBlock = std::max(1, maxBlockSize);
    const double modelRate = modelInfo.expectedSampleRate;
    const bool needsResampling = std::abs(hostRate - modelRate) > 0.5 && !model->SupportsArbitrarySampleRate();

    inBuf.assign(static_cast<std::size_t>(maxBlock), 0.0);
    outBuf.assign(static_cast<std::size_t>(maxBlock), 0.0);

    if (needsResampling)
    {
        resampler = std::make_unique<Resampler>(hostRate, modelRate);
        model->Reset(modelRate, resampler->maxInner);
        model->prewarm();
        resampler->warmUp([this](double* in, double* out, int n) { runModel(in, out, n); });
    }
    else
    {
        resampler.reset();
        model->Reset(hostRate, std::max(maxBlock, resampleChunk));
        model->prewarm();
    }
}

void NamModel::reset() noexcept
{
    // Clearing the model state would need Reset(), which allocates. Feeding
    // silence through it is enough to settle it and is realtime-safe.
    if (resampler != nullptr)
        resampler->clear();
}

int NamModel::latencySamples() const noexcept { return resampler != nullptr ? resampler->latency : 0; }

void NamModel::runModel(double* in, double* out, int n) noexcept
{
    double* inputs[] = {in};
    double* outputs[] = {out};
    model->process(inputs, outputs, n);
}

void NamModel::process(const float* in, float* out, int numSamples) noexcept
{
    for (int offset = 0; offset < numSamples; offset += resampleChunk)
    {
        const int n = std::min(resampleChunk, numSamples - offset);
        double* buf = inBuf.data();
        for (int i = 0; i < n; ++i)
            buf[i] = static_cast<double>(in[offset + i]);

        if (resampler != nullptr)
        {
            resampler->process(buf, n, [this](double* a, double* b, int k) { runModel(a, b, k); });
            for (int i = 0; i < n; ++i)
                out[offset + i] = static_cast<float>(buf[i]);
        }
        else
        {
            runModel(buf, outBuf.data(), n);
            for (int i = 0; i < n; ++i)
                out[offset + i] = static_cast<float>(outBuf[static_cast<std::size_t>(i)]);
        }
    }
}

} // namespace openrig::dsp
