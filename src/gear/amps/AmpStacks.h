#pragma once

// The tone circuits the built-in amps are made with.

#include "gear/amps/AmpBlock.h"

namespace openrig::gear::stacks {

// A 12-inch, 8 ohm ceramic-magnet guitar speaker as an amp sees it, fitted to the impedance its maker
// publishes as numbers: 7.5 ohms at the bottom, a resonance near 119 Hz, 8 at 300 Hz, 23 at 5 kHz and 52 at
// 20 kHz (SOURCES.md, The speaker).
inline constexpr dsp::SpeakerParts ceramicTwelve{7.4425, 1.0575e-3, 6.535, 0.4611e-3, 54.76, 112.83, 118.63, 15.32};

// A 10-inch, 8 ohm ceramic-magnet guitar speaker, from its maker's numbers the same way: 7.1 ohms at the
// bottom, a resonance near 96 Hz, 7.4 at 270 Hz, 18 at 5 kHz and 37 at 20 kHz.
inline constexpr dsp::SpeakerParts ceramicTen{7.1292, 0.45968e-3, 4.6794, 0.29053e-3, 41.952, 41.084, 95.770, 10.176};

// A 12-inch, 8 ohm alnico speaker of the small tweed combos, from its maker's curve the same way: 6.7 ohms at
// the bottom, a resonance at 80 Hz that reaches 38, 6.9 at 212 Hz, 8.9 at 1 kHz, 16 at 5 kHz and 34 at 20 kHz.
inline constexpr dsp::SpeakerParts alnicoTwelve{
    6.62016, 0.610929e-3, 4.06112, 0.279721e-3, 38.5425, 32.8738, 80.7548, 10.341};

// An 8-inch, 4 ohm alnico speaker of the smallest tweed combos, from its maker's curve the same way: 3.4 ohms
// at the bottom, a resonance at 129 Hz that reaches 16, 4.0 at 1 kHz and 14 at 20 kHz.
inline constexpr dsp::SpeakerParts alnicoEight{
    3.35417, 0.167427e-3, 1.56056, 0.107109e-3, 16.0283, 13.8351, 129.438, 8.00291};

// Four 10-inch, 8 ohm alnico speakers side by side, from their maker's numbers: each 7.2 ohms at the bottom, a
// resonance near 96 Hz that reaches 82, 9.5 at 1 kHz and 36 at 20 kHz, so a quarter of each here.
inline constexpr dsp::SpeakerParts fourAlnicoTens{
    1.80721, 0.122632e-3, 1.20169, 0.0687976e-3, 10.1453, 22.9566, 96.308, 20.505};

// The lamp tremolo of the sixties reverb combos: the 50k Intensity pot, fed from 36.7k (the third tube's plate
// beside the mixing resistors, from the whole circuit), and a lamp and resistor fitted to a published
// oscillogram of such a tremolo (SOURCES.md, Tremolo).
inline constexpr dsp::LampTremoloParts lampTremolo{50e3, 36.7e3, 3790.0, 0.222, 0.035, 0.0092};

// The reverb combos' oscillators, each solved in time from its drawing: a 3M reverse-audio Speed pot and 100k
// (SOURCES.md, Tremolo).
inline constexpr TremoloSpeeds lampSpeeds{
    3e6,
    {{{3e6, 3.72f}, {2e6, 4.13f}, {1.2e6, 4.78f}, {0.6e6, 5.92f}, {0.3e6, 7.20f}, {0.1e6, 9.11f}, {0.0f, 11.33f}}}};
inline constexpr TremoloSpeeds biasSpeeds{
    3e6,
    {{{3e6, 3.68f}, {2e6, 4.03f}, {1.2e6, 4.62f}, {0.6e6, 5.64f}, {0.3e6, 6.81f}, {0.1e6, 8.52f}, {0.0f, 10.39f}}}};
// The smallest one's sways the power tubes' grids, which rest at -34 V.
inline constexpr BiasTremolo biasTremolo{
    {12.34f, 11.75f, 10.76f, 9.24f, 7.86f, 6.39f, 5.24f}, {0.186f, 0.408f, 0.673f, 0.859f}};

// Tone stacks: R1 treble pot, R2 bass pot, R3 mid pot, R4 slope; C1-C3.
// Textbook values, values from well-known circuits, and variations on them. A bigger mid pot scoops less.
using Stack = dsp::ToneStack::Components;
inline constexpr Stack american{250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9};
inline constexpr Stack british{220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9};
inline constexpr Stack modern{250e3, 1e6, 25e3, 47e3, 500e-12, 47e-9, 22e-9};
inline constexpr Stack bassy{250e3, 1e6, 10e3, 100e3, 330e-12, 47e-9, 47e-9};
inline constexpr Stack thick{220e3, 1e6, 50e3, 47e3, 560e-12, 47e-9, 22e-9};
inline constexpr Stack even{250e3, 1e6, 120e3, 39e3, 220e-12, 47e-9, 47e-9};
// The scooped American combos of the sixties, with a 10k mid pot. The smaller
// one has a fixed 6.8k instead, which is where this pot sits at noon.
inline constexpr Stack blackPanel{250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9};
inline constexpr Stack blackPanelSmall{250e3, 250e3, 13.6e3, 100e3, 250e-12, 100e-9, 47e-9};
inline constexpr Stack jazz{250e3, 250e3, 10e3, 100e3, 150e-12, 82e-9, 47e-9};
// The Top Boost unit's sheet: 50 pF, 100k, two 0.022 uF, two 1M pots, the Bass one with its far end at ground
// and its wiper on the 10k. No Middle knob: the 10k is where this pot sits at noon.
inline constexpr Stack chime{1e6, 1e6, 20e3, 100e3, 50e-12, 22e-9, 22e-9, false, 0.0, 0.0, true};
inline constexpr Stack tweedCrunch{250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9, true};
inline constexpr Stack earlyBritish{250e3, 1e6, 25e3, 56e3, 270e-12, 20e-9, 20e-9, true};
inline constexpr Stack superLead{220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9, true};
// The four-input 100 watt lead of 1970, as its drawing prints it.
inline constexpr Stack fourInputLead{250e3, 1e6, 25e3, 33e3, 500e-12, 22e-9, 22e-9, true};
inline constexpr Stack diodeLead{220e3, 1e6, 100e3, 100e3, 220e-12, 100e-9, 10e-9};
inline constexpr Stack darkLead{250e3, 1e6, 25e3, 47e3, 680e-12, 20e-9, 20e-9, true};
inline constexpr Stack deepLead{250e3, 1e6, 20e3, 100e3, 470e-12, 220e-9, 47e-9};
inline constexpr Stack loudClean{220e3, 470e3, 22e3, 100e3, 100e-12, 47e-9, 47e-9};
inline constexpr Stack brightLead{250e3, 250e3, 25e3, 100e3, 500e-12, 22e-9, 22e-9};
inline constexpr Stack doom{250e3, 1e6, 25e3, 56e3, 270e-12, 22e-9, 22e-9, true};
inline constexpr Stack soloHead{250e3, 1e6, 25e3, 47e3, 470e-12, 20e-9, 20e-9};
inline constexpr Stack highGain{250e3, 1e6, 24e3, 47e3, 570e-12, 22e-9, 22e-9};
inline constexpr Stack smoothLead{250e3, 250e3, 100e3, 100e3, 330e-12, 100e-9, 50e-9};
inline constexpr Stack scooped{50e3, 50e3, 2e3, 4.7e3, 2e-9, 220e-9, 200e-9}; // transistor-sized

// Amps whose tone controls are no FMV stack: a shelf at each end and a peak
// between, flat at noon. Hz and dB either way: low, middle, high.
inline constexpr ToneEq tweed{100, 3, 500, 3, 1800, 9};         // one Tone knob: treble cut or treble bypass
inline constexpr ToneEq untouched{120, 4, 500, 3, 2500, 5};     // the real one has none
inline constexpr ToneEq pawnShop{160, 5, 700, 4, 1400, 9};      // a blend between a 3 nF and a 10 nF path
inline constexpr ToneEq wideBaxandall{70, 11, 600, 4, 500, 11}; // solved from its Baxandall network
inline constexpr ToneEq flipTop{80, 12, 500, 4, 1000, 12};      // the same, with 470 pF and 4.7 nF for Treble
inline constexpr ToneEq bassStack{110, 12, 800, 20, 2400, 12};  // its manual: 12 dB at 40 Hz and 4 kHz, 20 at 800 Hz
inline constexpr ToneEq studioBass{50, 14, 400, 12, 710, 12};
inline constexpr ToneEq folded{90, 12, 411, 12.5f, 1500, 12};
inline constexpr ToneEq punch{60, 10, 500, 8, 1400, 13, -5};

// The maker gives this switch as +2 dB at 40 Hz and -10 dB at 500 Hz; the two filters meet those figures.
inline constexpr LowSwitch ultraLow{3.0f, 90.0f, -10.4f, 500.0f};

// The Normal channels of the amps whose two channels meet before the tubes they share, each against
// its bright channel from the parts on its drawing (SOURCES.md says which), both volumes at noon.
// The 5F6-A's two halves are alike but for the capacitor on the bright volume.
inline constexpr SecondInput bassmanNormal{0.0f, 100.0f, 0.0f, 5000.0f, 0.0f};
// 470 pF across the bright mixing resistor; no capacitor on either volume.
// 22 nF into its volume where the Brill channel has 1 nF, and no capacitor under its second tube.
inline constexpr SecondInput loudCleanNormal{0.2f, 126.0f, 16.4f, 4455.0f, -7.4f, true};

// The Normal channel of the two reverb amps: the same first tube, tone controls, volume and second tube as
// the Vibrato channel, then straight to the phase inverter through 220k. It misses the 3.3M and the third
// tube, which leave the Vibrato channel 3.15 dB ahead at 1 kHz (AB763, solved whole), and the reverb and
// tremolo.
inline constexpr SecondChannel blackPanelNormal{-3.15f, &blackPanel, 11000.0f};
inline constexpr SecondChannel blackPanelSmallNormal{-3.15f, &blackPanelSmall, 11000.0f};

// Its Normal channel: the other half of the first tube, a volume knob and a 220k mixing resistor. No
// tone controls and no Top Boost stage, so it is quieter and flat (computed from OS/065 and OS/010).
// 9.8 dB under the Brilliant channel at 1 kHz with every knob at 5, from the whole circuit. Its two low-passes
// stand for its tube's grid (38.2 kHz) and the inverter's (29.5 kHz): two at 33 kHz lose the same below 10 kHz.
inline constexpr SecondChannel chimeNormal{-9.8f, nullptr, 33000.0f};
// Its Vib-Trem channel (OS/065). The oscillator's three speeds are where its three 10 nF capacitors
// and 1M, 1M and the switched 1M, 560k or 330k turn the phase half way round. The pair of tubes is
// followed by 47k with 5 nF across it (a 5.7 dB treble lift from 1.3 kHz) and four 4.7 nF capacitors
// with 1M to ground between them (fitted here as three corners, within 0.1 dB). How far the
// oscillator rocks the pair is a trimmer inside the amp, with no setting on the drawing.
inline constexpr VibratoChannel chimeVibrato{
    -2.8f,
    {330e3, 100e-12, 500e-12, 68e3, 160.4e3, 200e-12}, // 180k to ground beside the 1.47M of the grid's own resistors
    {330e3, 500e-12, 2.2e-9, 68e3, 160.4e3, 750e-12},
    {6.4f, 8.0f, 9.5f},
    0.8f,
    1303.0f,
    5.7f,
    {15.4f, 45.7f, 405.2f}};
// From one power tube's grid lead to the other's, past the coupling capacitors: 4.7 nF and a 250k pot, on the
// maker's sheet. The two leads are 70k apart at 1 kHz, from the whole circuit (SOURCES.md, Chimewood in volts).
inline constexpr ToneCut chimeCut{250e3, 4.7e-9, 70e3};

} // namespace openrig::gear::stacks
