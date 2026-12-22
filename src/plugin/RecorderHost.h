#pragma once

#include "recorder/Host.h"

namespace openrig {

class OpenRigProcessor;

// The processor as the recorder sees it.
class RecorderHost final : public recorder::Host
{
public:
    explicit RecorderHost(OpenRigProcessor& p) : processor(p) {}

    double sampleRate() const override;
    int inputChannels() const override;
    int latencySamples() const override;
    double tempo() const override;
    void setTempo(double bpm) override;
    nlohmann::json captureRig() const override;
    nlohmann::json captureTrackRig() const override;
    bool restoreTrackRig(const nlohmann::json& trackRig) override;
    std::unique_ptr<recorder::OfflineRig> makeOfflineRig(double sampleRate, int inputs, int blockSize) const override;

private:
    OpenRigProcessor& processor;
};

} // namespace openrig
