#pragma once

namespace openrig::dsp {

// A tube's currents from its voltages, all against its cathode. Volts in, amps out. The law is Koren's
// ("Improved vacuum tube models for SPICE simulations", Glass Audio 8/5, 1996), for triodes and for power
// tubes with a screen. Its constants were fitted here to curves read off the makers' data sheets, and so
// was the current a grid takes once it is above its cathode. SOURCES.md, Tubes, has each tube's figures
// beside its sheet.
struct Tube
{
    // Koren's constants: the amplification factor, the exponent, the plate's and the screen's
    // perveance (the screen's is 0 in a triode), and the two that shape cut-off and the knee.
    double mu, exponent, kg1, kg2, kp, kvb;
    // The grid's current: so many amps at one volt above the cathode, rising as this power of the volts.
    // Where someone has measured the corner it starts with, how sharp it is and the trickle below it.
    double gridAmpsAtOneVolt, gridPower, gridSharpness = 0.0, gridTrickle = 0.0;
    // Where the sheet has the screen still drawing with the grid far down: its current then starts as
    // softly as the plate's does, and `kg2` was fitted to that.
    bool softScreen = false;

    // A triode.
    double plateAmps(double plate, double grid) const noexcept;
    double gridAmps(double grid) const noexcept;
    double cathodeAmps(double plate, double grid) const noexcept { return plateAmps(plate, grid) + gridAmps(grid); }

    // A power tube.
    struct Amps
    {
        double plate, screen, grid;
    };
    Amps amps(double plate, double screen, double grid) const noexcept;
    // Its plate's current in two parts: what the grid and screen send on, and the share of it the plate
    // takes at its own voltage (Koren's knee).
    double sentAmps(double screen, double grid) const noexcept;
    double plateShare(double plate) const noexcept;
    double screenAmps(double screen, double grid) const noexcept;
};

// A 12AX7 (ECC83, 7025). Its grid's current is the one Dempwolf and Zölzer measured (DAFx-11, RSD-2).
inline constexpr Tube twelveAX7{99.619, 0.9886, 1081.21, 0.0, 1034.05, 8133.5, 5.911e-4, 1.358, 11.76, 4.527e-8};
// A 12AY7 (6072): the first tube of the tweed amps. No sheet gives its grid's current: the 12AX7's stands in.
inline constexpr Tube twelveAY7{46.735, 1.0095, 977.15, 0.0, 391.12, 2007.0, 5.911e-4, 1.358, 11.76, 4.527e-8};
// A 12AT7 (ECC81): the phase inverter of the American amps.
inline constexpr Tube twelveAT7{119.551, 1.1315, 205.53, 0.0, 176.07, 3804.3, 1.925e-3, 1.391};
// A 6V6GT.
inline constexpr Tube sixV6{10.582, 1.2792, 1618.4, 6627.1, 41.21, 9.44, 2.928e-4, 1.348};
// A KT66, from GEC's sheet, which gives no grid current: the 6L6GC's stands in. Its screen starts drawing as
// softly as its plate, since the sheet has 2.5 mA there at rest.
inline constexpr Tube kt66{11.737, 1.2172, 599.6, 2460.0, 25.94, 19.36, 9.469e-4, 1.251, 0.0, 0.0, true};
// An EL34, from Philips' sheet, which gives no grid current: the 6L6GC's stands in. Its screen draws the 4 mA
// Philips prints for a pair at rest.
inline constexpr Tube el34{14.822, 1.1593, 227.8, 560.0, 50.88, 59.91, 9.469e-4, 1.251, 0.0, 0.0, true};
// An EL84 (6BQ5), from Mullard's sheet, which gives no grid current: the 6L6GC's stands in. Its screen starts
// drawing as softly as its plate, which is how the sheet's own screen curve goes.
inline constexpr Tube el84{27.926, 0.8189, 116.9, 368.0, 144.14, 29.92, 9.469e-4, 1.251, 0.0, 0.0, true};
// A 6550, from Tung-Sol's sheet, whose charts stop short of 500 V on the screen and disagree near cut-off
// (SOURCES.md, Tarpit in volts). Its screen draws what Tung-Sol's and GE's ultra-linear tables print at rest,
// not what the pentode screen chart would give. It gives no grid current: the 6L6GC's stands in.
inline constexpr Tube sixtyFiveFifty{9.812, 1.170, 364.0, 1400.0, 43.34, 41.43, 9.469e-4, 1.251, 0.0, 0.0, true};
// A 6973, from RCA's sheet for the plate and the screen and, below the -20 V its charts stop at, Electro-Harmonix's
// curves of current against grid volts (SOURCES.md, Dustbowl in volts). No sheet gives its grid current: the
// 6L6GC's stands in.
inline constexpr Tube sixtyNineSeventyThree{
    10.292, 1.2369, 1094.3, 5460.0, 52.13, 21.41, 9.469e-4, 1.251, 0.0, 0.0, true};
// A 6L6GC.
inline constexpr Tube sixL6{8.989, 1.2575, 1148.5, 6091.0, 39.56, 6.80, 9.469e-4, 1.251};

} // namespace openrig::dsp
