#pragma once

#include <array>
#include <compare>

namespace openrig::dsp {

// A speaker as the amp feeding it sees it: its coil's resistance, the coil's inductance in two parts each
// with a resistor across it (which is how its impedance climbs with frequency), and the cone's resonance.
struct SpeakerParts
{
    double coilOhms = 0.0;
    double henries = 0.0, acrossOhms = 0.0, upperHenries = 0.0, upperAcrossOhms = 0.0;
    double peakOhms = 0.0, peakHz = 0.0, peakQ = 0.0; // what the resonance adds at its top, where, how narrow

    // Two of them side by side.
    constexpr SpeakerParts paired() const noexcept
    {
        return {coilOhms / 2.0,        henries / 2.0,  acrossOhms / 2.0, upperHenries / 2.0,
                upperAcrossOhms / 2.0, peakOhms / 2.0, peakHz,           peakQ};
    }
    auto operator<=>(const SpeakerParts&) const = default;
};

// That speaker a sample at a time (the trapezoidal rule): each coil and the cone's resonance looks like a
// resistor for one sample, with what it remembers as a voltage in series.
class SpeakerLoad
{
public:
    // `plainOhms` is the resistor that stands in where the parts are left empty.
    void prepare(const SpeakerParts& parts, double plainOhms, double sampleRate) noexcept;
    void reset() noexcept;
    double ohms() const noexcept { return perAmp; } // volts across it for each amp through it, this sample
    float held() const noexcept;                    // and the volts it stands at with none
    void settle(float amps) noexcept;               // what went through it this sample

private:
    struct Leg
    {
        float perVolt = 1.0f, coil = 0.0f, cone = 0.0f; // amps it takes for a volt this sample: in all, and each part's
        float coilAmps = 0.0f, coneAmps = 0.0f, volts = 0.0f;
        // The amps it would pass with no voltage across it, from where the last sample left it.
        float carried() const noexcept { return coilAmps + coil * volts - cone * volts - coneAmps; }
    };
    std::array<Leg, 3> legs;
    int remembering = 0; // how many of them the speaker has: none for a plain resistor
    double perAmp = 0.0;
};

} // namespace openrig::dsp
