#pragma once

// The tone circuits the built-in amps are made with.

#include "dsp/ToneStack.h"

namespace openrig::gear::stacks {

// Tone stacks: R1 treble pot, R2 bass pot, R3 mid pot, R4 slope; C1-C3.
// Textbook values, values from well-known circuits, and variations on them. A bigger mid pot scoops less.
using Stack = dsp::ToneStack::Components;
inline constexpr Stack american{250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9};
inline constexpr Stack british{220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9};
inline constexpr Stack modern{250e3, 1e6, 25e3, 47e3, 500e-12, 47e-9, 22e-9};
inline constexpr Stack bassy{250e3, 1e6, 10e3, 100e3, 330e-12, 47e-9, 47e-9};
inline constexpr Stack tweed{250e3, 1e6, 60e3, 56e3, 250e-12, 40e-9, 20e-9};
inline constexpr Stack chime{500e3, 1e6, 15e3, 100e3, 100e-12, 22e-9, 22e-9};
inline constexpr Stack thick{220e3, 1e6, 50e3, 47e3, 560e-12, 47e-9, 22e-9};
inline constexpr Stack even{250e3, 1e6, 120e3, 39e3, 220e-12, 47e-9, 47e-9};
// The scooped American combos of the sixties: a small mid pot and big caps.
inline constexpr Stack blackPanel{250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9};
// A loud British head: a big mid pot and a gentle slope, so little is scooped.
inline constexpr Stack loudClean{220e3, 470e3, 100e3, 100e3, 220e-12, 47e-9, 47e-9};
inline constexpr Stack tweedSmall{1e6, 1e6, 100e3, 47e3, 500e-12, 22e-9, 22e-9};
inline constexpr Stack eighteen{500e3, 1e6, 47e3, 68e3, 220e-12, 22e-9, 22e-9};
inline constexpr Stack express{250e3, 1e6, 10e3, 47e3, 500e-12, 20e-9, 20e-9};
inline constexpr Stack pawnShop{500e3, 500e3, 150e3, 82e3, 330e-12, 22e-9, 10e-9};
inline constexpr Stack doom{250e3, 1e6, 25e3, 100e3, 250e-12, 100e-9, 47e-9};
inline constexpr Stack soloHead{250e3, 1e6, 25e3, 47e3, 470e-12, 20e-9, 20e-9};
inline constexpr Stack blockLetter{250e3, 1e6, 25e3, 39e3, 470e-12, 22e-9, 22e-9};
inline constexpr Stack scooped{220e3, 1e6, 10e3, 33e3, 680e-12, 68e-9, 33e-9};
inline constexpr Stack punchy{250e3, 1e6, 80e3, 56e3, 330e-12, 68e-9, 22e-9};

} // namespace openrig::gear::stacks
