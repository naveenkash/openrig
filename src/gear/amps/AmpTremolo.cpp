// The amp block's tremolo: how fast it goes round and how far it sways.
#include "gear/amps/AmpBlock.h"

#include <numbers>

namespace openrig::gear {

void AmpBlock::setTremolo() noexcept
{
    // With a lamp, what sways is how much of the Intensity pot stands between the signal and the lamp's
    // resistor: the pot is wired backwards, so all of it at 0 and none at 10.
    if (at[Speed] < 0)
        return;
    // Speed's pot is reverse audio and wired backwards, all of it in at 0 (the layouts: 3.0M-RA).
    const TremoloSpeeds& speeds = *amp.speeds;
    const float left = speeds.speedPotOhms * potTaper(1.0f - knob(Speed), Taper::audio10);
    std::size_t k = 1;
    while (k + 1 < speeds.at.size() && speeds.at[k].potOhms > left)
        ++k;
    const auto &from = speeds.at[k - 1], &to = speeds.at[k];
    const float along = (from.potOhms - left) / (from.potOhms - to.potOhms);
    const double hz = from.hz + (to.hz - from.hz) * along;
    if (const BiasTremolo* sway = amp.biasTremolo)
    {
        // Intensity's pot is linear (the AA1164 layout: 250K-L).
        static constexpr std::array<float, 6> track{0.0f, 0.1f, 0.25f, 0.5f, 0.75f, 1.0f};
        const std::array<float, 6> share{
            0.0f, sway->shares[0], sway->shares[1], sway->shares[2], sway->shares[3], 1.0f};
        const float behind = knob(Intensity);
        std::size_t t = 1;
        while (t + 1 < track.size() && track[t] < behind)
            ++t;
        const float part =
            share[t - 1] + (share[t] - share[t - 1]) * (behind - track[t - 1]) / (track[t] - track[t - 1]);
        swayDepth.setTarget((sway->volts[k - 1] + (sway->volts[k] - sway->volts[k - 1]) * along) * part);
    }
    else
        swayDepth.setTarget(potTaper(1.0f - knob(Intensity), Taper::audio30));
    const double turn = 2.0 * std::numbers::pi * hz / osRate;
    swayStepCos = static_cast<float>(std::cos(turn));
    swayStepSin = static_cast<float>(std::sin(turn));
}

} // namespace openrig::gear
