#include "dsp/SpeakerLoad.h"

#include <numbers>

namespace openrig::dsp {

void SpeakerLoad::prepare(const SpeakerParts& parts, double plainOhms, double sampleRate) noexcept
{
    remembering = parts.coilOhms > 0.0 ? 3 : 0;
    perAmp = remembering > 0 ? parts.coilOhms : plainOhms;
    const auto leg = [&](double across, double henries, double farads) {
        Leg made;
        made.coil = static_cast<float>(0.5 / (sampleRate * henries));
        made.cone = static_cast<float>(2.0 * sampleRate * farads);
        made.perVolt = static_cast<float>(1.0 / across) + made.coil + made.cone;
        perAmp += 1.0 / made.perVolt;
        return made;
    };
    if (remembering > 0)
    {
        const double turning = 2.0 * std::numbers::pi * parts.peakHz;
        legs = {
            leg(parts.acrossOhms, parts.henries, 0.0), leg(parts.upperAcrossOhms, parts.upperHenries, 0.0),
            leg(parts.peakOhms, parts.peakOhms / (turning * parts.peakQ), parts.peakQ / (turning * parts.peakOhms))};
    }
    reset();
}

void SpeakerLoad::reset() noexcept
{
    for (Leg& leg : legs)
        leg.coilAmps = leg.coneAmps = leg.volts = 0.0f;
}

float SpeakerLoad::held() const noexcept
{
    float volts = 0.0f;
    for (int i = 0; i < remembering; ++i)
        volts -= legs[static_cast<std::size_t>(i)].carried() / legs[static_cast<std::size_t>(i)].perVolt;
    return volts;
}

void SpeakerLoad::settle(float amps) noexcept
{
    for (int i = 0; i < remembering; ++i)
    {
        Leg& leg = legs[static_cast<std::size_t>(i)];
        const float now = (amps - leg.carried()) / leg.perVolt;
        leg.coilAmps += leg.coil * (leg.volts + now);
        leg.coneAmps = leg.cone * (now - leg.volts) - leg.coneAmps;
        leg.volts = now;
    }
}

} // namespace openrig::dsp
