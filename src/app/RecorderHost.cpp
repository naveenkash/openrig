#include "app/RecorderHost.h"

#include "app/AppCore.h"
#include "app/OfflineRig.h"

namespace openrig {

double RecorderHost::sampleRate() const { return core.sampleRate(); }
int RecorderHost::inputChannels() const { return core.inputChannels(); }
int RecorderHost::latencySamples() const { return core.latencySamples(); }
double RecorderHost::tempo() const { return core.session().tempo(); }
void RecorderHost::setTempo(double bpm) { core.session().setTempo(bpm); }
nlohmann::json RecorderHost::captureRig() const { return core.session().captureRig(); }
nlohmann::json RecorderHost::captureTrackRig() const { return core.session().captureTrackRig(); }
bool RecorderHost::restoreTrackRig(const nlohmann::json& trackRig) { return core.session().restoreTrackRig(trackRig); }

std::unique_ptr<recorder::OfflineRig> RecorderHost::makeOfflineRig(double sampleRate, int inputs, int blockSize) const
{
    return std::make_unique<OfflineRig>(sampleRate, inputs, blockSize);
}

} // namespace openrig
