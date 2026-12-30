// The Presence circuit and whatever else hangs on the point the feedback lands on.
#include "dsp/PowerSection.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {

void PowerSection::setPresence(double share) noexcept
{
    const PowerParts& p = circuit->parts;
    backShare = static_cast<float>(p.feedback);
    inputGain = inputShare;
    perFoot = lagPerSpeakerVolt = lagPerGridVolt = 0.0f;
    if (p.tailFootOhms <= 0.0)
        return;
    if (p.inverterGridVolts > 0.0)
        return setHeldPresence(share);
    // The resistor under the tail in two parts, the capacitor across the lower one. What comes back at once
    // is what the upper part alone would give; the rest follows as the capacitor charges.
    // A pot in series with the capacitor leaves, once the capacitor passes everything, the resistor with
    // what is left of the pot beside it.
    const double pot = p.presencePotOhms * (1.0 - std::clamp(share, 0.0, 1.0));
    const bool inSeries = p.presencePotOhms > 0.0;
    const double upper = inSeries ? p.tailFootOhms * pot / (p.tailFootOhms + pot)
                                  : p.tailFootOhms * (1.0 - std::clamp(share, 0.0, 1.0)),
                 lower = p.tailFootOhms - upper;
    const auto beside = [&](double ohms) { return ohms * p.feedbackOhms / (ohms + p.feedbackOhms); };
    const bool held = lower * p.presenceFarads > 0.0;
    const double inTime = beside(p.tailFootOhms), atOnce = held ? beside(upper) : inTime;
    // The tail's own current lifts that resistor too, by as much as a resistor from the grid to it would.
    inputGain = static_cast<float>(inputShare / (1.0 + inputShare * atOnce / circuit->tailSeenOhms));
    backShare = static_cast<float>(p.feedbackTurns * atOnce / p.feedbackOhms);
    if (!held)
        return;
    const double seconds =
        inSeries ? p.presenceFarads * (pot + inTime)
                 : lower * p.presenceFarads * (upper + p.feedbackOhms) / (p.tailFootOhms + p.feedbackOhms);
    perFoot = static_cast<float>(1.0 - std::exp(-1.0 / (rate * seconds)));
    lagPerSpeakerVolt = static_cast<float>(p.feedbackTurns * (inTime - atOnce) / p.feedbackOhms);
    lagPerGridVolt = static_cast<float>((inTime - atOnce) / circuit->tailSeenOhms);
}

// With the grids held from elsewhere the feedback's point has three things beside the resistor under the tail:
// the feedback's own resistor, the Presence pot's capacitor through what is left of the pot and its stop, and
// a resistor and capacitor that are always there. The two capacitors each hold some volts back and feed each
// other through that point, so the pair of them is carried from sample to sample as one.
void PowerSection::setHeldPresence(double share) noexcept
{
    const PowerParts& p = circuit->parts;
    const double pot = p.presenceStopOhms + p.presencePotOhms * (1.0 - std::clamp(share, 0.0, 1.0)),
                 shunt = p.feedbackShuntOhms;
    const double atOnce = 1.0 / (1.0 / p.tailFootOhms + 1.0 / p.feedbackOhms + 1.0 / pot + 1.0 / shunt);
    // The grid's leak ends on a steady voltage, so the grid doesn't ride on what comes back: all of that
    // is taken from what the lead puts on the grid.
    inputGain = static_cast<float>(inputShare / (1.0 + atOnce / circuit->tailSeenOhms));
    backShare = static_cast<float>(p.feedbackTurns * atOnce / p.feedbackOhms / inputShare);
    // Each capacitor's hold, as volts at that point: it follows its share of the point's own voltage.
    const double shares[2] = {atOnce / pot, atOnce / shunt},
                 rates[2] = {1.0 / (pot * p.presenceFarads), 1.0 / (shunt * p.feedbackShuntFarads)};
    const double a = rates[0] * (shares[0] - 1.0), b = rates[0] * shares[0], c = rates[1] * shares[1],
                 d = rates[1] * (shares[1] - 1.0);
    // What a sample's time does to the two together: both of the pair's own rates are real and die away.
    const double mean = 0.5 * (a + d), apart = std::sqrt(std::max(1.0e-30, 0.25 * (a - d) * (a - d) + b * c));
    const double slow = mean + apart, fast = mean - apart, step = 1.0 / rate;
    const double grown = std::exp(slow * step), shrunk = std::exp(fast * step), over = 1.0 / (slow - fast);
    const double kept[4] = {(grown * (a - fast) - shrunk * (a - slow)) * over, (grown - shrunk) * b * over,
                            (grown - shrunk) * c * over, (grown * (d - fast) - shrunk * (d - slow)) * over};
    // What a steady input adds in that time: (kept - 1) times the inverse of the rates, times what it feeds.
    const double det = a * d - b * c;
    const double fed[2] = {rates[0] * shares[0], rates[1] * shares[1]};
    const double held[2] = {(d * fed[0] - b * fed[1]) / det, (a * fed[1] - c * fed[0]) / det};
    const double adds[2] = {
        (kept[0] - 1.0) * held[0] + kept[1] * held[1], kept[2] * held[0] + (kept[3] - 1.0) * held[1]};
    const double perSpeakerVolt = p.feedbackTurns * atOnce / p.feedbackOhms / inputShare,
                 perGridVolt = atOnce / circuit->tailSeenOhms / inputShare;
    for (std::size_t k = 0; k < 4; ++k)
        lagKept[k] = static_cast<float>(kept[k]);
    // The pot's wiper stands above ground by what its capacitor's branch passes through the stop: that branch
    // has the point's own voltage less what the capacitor holds across it.
    const double perBranchVolt = p.presenceStopOhms / pot / inputShare;
    wiperPer = {static_cast<float>(perBranchVolt * p.feedbackTurns * atOnce / p.feedbackOhms),
                static_cast<float>(perBranchVolt * atOnce / circuit->tailSeenOhms),
                static_cast<float>(perBranchVolt * inputShare * (1.0 - pot / atOnce)),
                static_cast<float>(perBranchVolt * inputShare)};
    lagGained = {static_cast<float>(adds[0] * perSpeakerVolt), static_cast<float>(adds[0] * perGridVolt),
                 static_cast<float>(adds[1] * perSpeakerVolt), static_cast<float>(adds[1] * perGridVolt)};
}

} // namespace openrig::dsp
