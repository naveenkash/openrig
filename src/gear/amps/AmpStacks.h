#pragma once

// The tone circuits the built-in amps are made with.

#include "gear/amps/AmpBlock.h"

namespace openrig::gear::stacks {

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
// No Middle knob on the real one: 10k, which is where this pot sits at noon.
inline constexpr Stack chime{1e6, 1e6, 20e3, 100e3, 47e-12, 22e-9, 22e-9};
inline constexpr Stack tweedCrunch{250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9, true};
inline constexpr Stack earlyBritish{250e3, 1e6, 25e3, 56e3, 270e-12, 20e-9, 20e-9, true};
inline constexpr Stack superLead{220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9, true};
inline constexpr Stack diodeLead{220e3, 1e6, 100e3, 100e3, 220e-12, 100e-9, 10e-9};
inline constexpr Stack darkLead{250e3, 1e6, 25e3, 47e3, 680e-12, 20e-9, 20e-9, true};
inline constexpr Stack deepLead{250e3, 1e6, 20e3, 100e3, 470e-12, 220e-9, 47e-9};
inline constexpr Stack loudClean{220e3, 470e3, 22e3, 100e3, 100e-12, 47e-9, 47e-9};
inline constexpr Stack brightLead{250e3, 250e3, 25e3, 100e3, 500e-12, 22e-9, 22e-9};
inline constexpr Stack doom{250e3, 1e6, 25e3, 56e3, 270e-12, 22e-9, 22e-9};
inline constexpr Stack soloHead{250e3, 1e6, 25e3, 47e3, 470e-12, 20e-9, 20e-9};
inline constexpr Stack highGain{250e3, 1e6, 24e3, 47e3, 570e-12, 22e-9, 22e-9};
inline constexpr Stack smoothLead{250e3, 250e3, 100e3, 100e3, 330e-12, 100e-9, 50e-9};
inline constexpr Stack scooped{50e3, 50e3, 2e3, 4.7e3, 2e-9, 220e-9, 200e-9}; // transistor-sized

// Amps whose tone controls are no FMV stack: a shelf at each end and a peak
// between, flat at noon. Hz and dB either way: low, middle, high.
inline constexpr ToneEq tweed{100, 3, 500, 3, 1800, 9};         // one Tone knob: treble cut or treble bypass
inline constexpr ToneEq oneKnob{110, 4, 500, 3, 2200, 8};       // the same idea, smaller
inline constexpr ToneEq untouched{120, 4, 500, 3, 2500, 5};     // the real one has none
inline constexpr ToneEq pawnShop{160, 5, 700, 4, 1400, 9};      // a blend between a 3 nF and a 10 nF path
inline constexpr ToneEq wideBaxandall{70, 11, 600, 4, 500, 11}; // solved from its Baxandall network
inline constexpr ToneEq flipTop{80, 12, 500, 4, 1000, 12};      // the same, with 470 pF and 4.7 nF for Treble
inline constexpr ToneEq bassStack{110, 12, 800, 20, 2400, 12};  // its manual: 12 dB at 40 Hz and 4 kHz, 20 at 800 Hz
inline constexpr ToneEq studioBass{50, 14, 400, 12, 710, 12};
inline constexpr ToneEq folded{90, 12, 411, 12.5f, 1500, 12};
inline constexpr ToneEq punch{60, 10, 500, 8, 1400, 13, -5};

} // namespace openrig::gear::stacks
