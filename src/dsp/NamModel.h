#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nam {
class DSP;
}

namespace openrig::dsp {

// Facts about a loaded .nam capture, shown in the UI (F5).
struct NamModelInfo
{
    std::string fileName;
    std::string name;
    std::string modeledBy;
    std::string gearType; // "amp", "pedal", "amp_cab"...
    std::string toneType;
    std::string architecture;
    double expectedSampleRate = 48000.0;
    bool hasLoudness = false;
    double loudnessDb = 0.0;
    bool hasInputLevel = false;
    double inputLevelDbu = 0.0;
};

// One loaded Neural Amp Modeler capture, ready to run at the host sample
// rate. load() and prepare() allocate and may take a while: call them off the
// audio thread. process() is realtime-safe.
class NamModel
{
public:
    NamModel();
    ~NamModel();

    // Throws std::runtime_error with a readable message on failure.
    static std::unique_ptr<NamModel> load(const std::filesystem::path& file);

    void prepare(double hostSampleRate, int maxBlockSize);
    void reset() noexcept;

    // Mono in, mono out; in and out may alias. numSamples <= maxBlockSize.
    void process(const float* in, float* out, int numSamples) noexcept;

    const NamModelInfo& info() const noexcept { return modelInfo; }
    int latencySamples() const noexcept;
    bool isResampling() const noexcept { return resampler != nullptr; }
    double preparedSampleRate() const noexcept { return hostRate; }
    int preparedBlockSize() const noexcept { return maxBlock; }

private:
    struct Resampler;

    void runModel(double* in, double* out, int n) noexcept;

    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<Resampler> resampler;
    NamModelInfo modelInfo;
    std::vector<double> inBuf, outBuf;
    double hostRate = 0.0;
    int maxBlock = 0;
};

} // namespace openrig::dsp
