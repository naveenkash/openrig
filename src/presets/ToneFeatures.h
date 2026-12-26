#pragma once

#include <array>
#include <span>
#include <vector>

namespace openrig::presets {

// What the tone match listens for (ToneMatch.h), a moment at a time.
constexpr int toneBands = 21; // third octaves, 100 Hz to 10 kHz
double toneBandHz(int band) noexcept;

using ToneCurve = std::array<double, toneBands>; // dB

struct ToneMoment
{
    ToneCurve bands{};    // relative to the moment's own level
    double fill = 0.0;    // how flat the spectrum is within a band, dB (0 = noise)
    double level = 0.0;   // dB
    double pitchHz = 0.0; // 0 = none found; only if asked for
};
constexpr int toneMomentSize = 4096, toneMomentHop = 2048;

std::vector<ToneMoment> listen(std::span<const float> audio, bool findPitch);
// The same moments a player would hear as sounding: within 30 dB of the loudest.
std::vector<bool> sounding(std::span<const ToneMoment> moments);

struct ToneSummary
{
    ToneCurve bands{};
    double fill = 0.0;
    double spread = 0.0; // of the level
};
ToneSummary summarise(std::span<const ToneMoment> moments, std::span<const double> weights);

// A response in the same bands, from an impulse response at the match's rate.
ToneCurve bandResponse(std::span<const float> impulse);

} // namespace openrig::presets
