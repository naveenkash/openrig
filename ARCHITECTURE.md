# OpenRig architecture

OpenRig is one C++20 codebase, built with CMake and JUCE 9. It produces VST3, AU, CLAP and a standalone app, with a React UI running inside the plugin window.

## Threads

| Thread | Owns | Talks to the audio thread through |
| --- | --- | --- |
| Audio (host callback) | `processBlock`: reads atomics and runs the current `ProcessSchedule` | – |
| Message (UI) | Editor, web view, parameter changes, preset load/save | APVTS atomics, and an atomic pointer swap of the schedule |
| Loader (background) | Loading `.nam` models and IRs, resampling, compiling rigs into schedules | Lock-free single-producer/single-consumer handoff |
| Tuner (background) | Pitch detection every 20 ms while the tuner is on or its view is open | Lock-free ring buffer written by the audio thread |
| Freezer (standalone, recorder on) | Renders each recorder track through its own rig in a second processor | Finished audio handed to the message thread, then to the audio thread as an immutable snapshot |

**Rules** (PRD hard rule 1, N1):
- `processBlock` never allocates, locks, logs or touches files.
- Anything that needs memory is built on another thread and handed over as a pointer.
- Old objects go back through a retire queue and are freed on the message thread.

## Code layout

```text
src/dsp/       Pure DSP blocks. Uses juce_dsp/juce_audio_basics only, no GUI.
src/engine/    Rig model, schedule compiler, loaders, lock-free utilities.
src/gear/      Gear blocks (amps, cabs, stomps, racks) and the gear catalog.
src/app/       UiController: the UI's command and event protocol.
src/recorder/  The 8-track recorder: project model, audio-thread engine, freezer, session.
src/presets/   Preset files, the preset library, undo history, rig snapshots.
src/plugin/    AudioProcessor, parameters, editor host (web view), plugin entry.
ui/            React + TypeScript + Vite editor.
tests/         Catch2 tests, including the realtime allocation guard.
bench/         CPU benchmark (N3).
tools/render/  openrig_render: offline rendering of a DI through a preset.
packaging/     Installers (macOS pkg, Windows Inno Setup, Linux tarball) and the app icon.
```

`openrig_core` (`cmake/OpenRigSources.cmake`) is an INTERFACE library holding everything except the plugin entry point and editor. The plugin, the test runner and the benchmark each compile it with their own JUCE configuration, so tests drive the real processor without a plugin wrapper.

NeuralAmpModelerCore is compiled into the static library `nam_core` (`cmake/NamCore.cmake`), because upstream ships no library target.

## Engine

- **Block** (`engine/Block.h`): one piece of gear. Each block has a `ParamSet` of atomic values, a bypass flag and a channel mode (Mono, MonoToStereo, Stereo or Any). `prepare()` may allocate; `process()` may not.
- **Schedule** (`engine/Schedule.h`): a compiled rig, made of a flat list of ops over scratch buses (run block, clear, copy, mix with gain/pan, gain, delay). It owns `shared_ptr`s to its blocks, so they stay alive while the audio thread uses them. Splits and merges are ops in the same list (see Routing).
- **Engine** (`engine/Engine.h`):
  - runs the active schedule in chunks no larger than the prepared block size
  - swaps in new schedules from a single-slot mailbox, with a one-block duck
  - sends old schedules to the `RetireBin`, which frees them on the message thread
- **Loading**: blocks that load files (`gear/NamAmpBlock`, `gear/IrCabBlock`) post jobs to the `BackgroundLoader`. A job holds a `shared_ptr` to the block's shared state and captures nothing else from the block (no `this`, no pointers to members), so destroying a block during a load is safe. Anything a load writes lives in the shared state. The test "A cab removed while its IR loads is safe" checks this under ASan. Finished objects are published through a mailbox and crossfaded in on the audio thread.
- **Cab room** (`gear/cabs/BuiltInCab`, `dsp/CabSynth`, `dsp/RoomSynth`): a built-in cab is a cab room.
  - It has a speaker per cone, two close mics and an overhead pair in one of 8 rooms.
  - Everything folds into one stereo IR, which plays through the IR cab's convolver:
    - each mic, normalised to unity gain over the guitar band, then set by its level, pan and polarity
    - the room, also normalised, then set by its width (M/S), pre-delay and level
  - A mic's IR is synthesised at its exact position, not interpolated from a measured grid:
    - the cone it faces, with the cone's own speaker
    - the other cones, with their speakers, as bleed: the gain comes from the path lengths and the mic's cardioid pattern, and the delay from the extra distance
    - a floor reflection and a short ambience tail
  - The direct sound's onset delay is fractional (a phase ramp in the frequency domain). Small moves make small changes, and two mics at different distances comb-filter as real ones do.
  - Rooms come from an image-source model of a shoebox room for the early reflections, plus a three-band late tail. The tail's level follows the room's critical distance. The room IR is convolved with the cab heard from about half a metre (`dsp::convolve`) and cached, since it changes rarely.
  - Builds run on the loader thread (`IrCabBlock::loadGenerated`), at most 25 a second while a control moves. Each new IR crossfades in through JUCE's convolution. The convolver takes a response on a thread of its own and reports only the length it is running, so each response handed over ends in a few samples of silence whose count changes every time (`IrCabBlock::Stamp`): `isSettled()` is true once the convolvers report the latest stamp, no build is queued, and (built-in cabs) no mic or room change still waits for the 25-a-second limit. `BuiltInCabBlock::metersSettled()` says the same of the metered channels.
  - A cab is silent while its first IR is being built, then fades in over 10 ms. Passing the amp's sound through dry would blare.
  - Parameters that one gesture moves together (a mic's cone, offset and height) share a `ParamSpec::editGroup`, so a mic drag is one undo step.
  - v0.5 presets' `mic`, `position` and `distance` are renamed on load (`Block::migrateParams`).
- **Gear registry** (`gear/Registry.h`, `gear/GearCatalog.cpp`): every model, with its category and factory. Presets refer to gear by its stable `type` string.
- **Amps and cabs** (`gear/amps/AmpBlock`, `gear/cabs/BuiltInCab`): built-in amps are a table of models, each with triode stages, a tone stack (`dsp/ToneStack`, fitted from a circuit solve; the bass pot bottoms out at 100 ohms, because fully shorted the network loses an order and the fit's cancelling pole can be unstable, and `set()` keeps the last coefficients if a new set fails a stability test) and a power stage. Built-in cabs extend `IrCabBlock`. They synthesise their impulse response (`dsp/CabSynth`) from the cab design and mic settings in `prepare`/`serviceMessageThread`, never in the constructor, and load it through the same crossfade path as a user IR.
- **Stomps** (`gear/stomps/`): plain `Block`s with no file loading. Shared DSP pieces live in `dsp/` (`Biquad`, `DelayLine`, and `Smooth.h` for ramps, one-poles, envelope followers, the state-variable filter and the dry/wet law). Parameters are read once per audio block and ramped per sample where a jump would click.

## Routing

- **Zones** (`Rig::zonesFor`): each chain type is a fixed list of zones. A `ZoneSpec` has an id, role, capacity, `stage` (pre, split, branch, DI or master) and `lane`.
  - Ids: `pre` (`inL`/`inR` in Parallel), `di`, `split`, then `bN.pre`, `bN.amp`, `bN.loop`, `bN.cab` and `bN.post` for each branch, and `master`.
  - Totals: Single 31, two-way split 45, three-way split 57, Parallel 49.
  - Single's cab zone holds two cabs. With two, `Rig::compile` runs them side by side on the amp's output and a `CabPairStep` sums them, taking out the dry signal each one passes while it's off (`Block::activeAmount`), so one cab off leaves the other alone and both off leaves the amp.
- **Signal flow** (`Rig::compile`):
  - The stereo FX zone feeds the branches: in a two-way split its left goes to A and its right to B.
  - In the three-way split (wet/dry/wet), A gets the FX left, B the dry signal from before the FX, and C the FX right.
  - Parallel runs the left and right inputs through their own stomps, joins them into the stereo FX, then sends left to A and right to B.
- **DI**: in Single and the two-way split, a DI path taps the input before or after the first stomps (`di.tap`), runs its 2 inserts, and joins at the mixer.
- **Mixer** (`engine/Mixer`, `sys.mixer`, node id 1000000): a block outside the zones, reached through `Rig::mixer()`. It has level (−60 to +12 dB, where −60 is off), pan, mute, solo and polarity for each branch and the DI, plus the DI's delay (0 to 20 ms) and tap. It uses a balance pan law, with gain ramps per op.
  - Solo is in place: `gainOf` silences channels that aren't soloed while any channel the rig has (`setPresentChannels`, set by `Rig::compile`) is soloed.
  - Each Mix op raises a per-strip post-fader peak (`notePeak`, a CAS max on an atomic). `UiController::poll` takes them into the `meters` event.
  - The cab room's own channels (two mics and the room) solo within the cab, in `buildCabRoom`. The three play as one impulse response, but each meter (`BuiltInCabBlock::takeChannelPeaks`) is a measurement of its own channel: with more than one channel on, `BuiltInCabBlock::Taps` convolves the cab's input with each channel's response separately (same Size stretch, filters and volume as the cab) and takes its peak. The taps aren't heard and only run while the UI is polling the meters.
  - **DI auto-align** (`OpenRigProcessor::measureDiAlignment`): plays a noise burst through a private copy of the rig, once down the DI and once down the amp path, and sets `di.delay` to the lag where the two match best.
- **Audio & MIDI settings** (`app/AudioSetup`, standalone only): a JSON layer over the standalone holder's `AudioDeviceManager`, attached to the processor in `PluginEntry.cpp` and reached by `getAudio` / `setAudio`. `state()` reads everything back from the open device; `apply()` takes one change at a time and returns the driver's error. Tests drive it with a fake `AudioIODeviceType`.
- **Preferences** (settings.json, read by the processor at start-up and set through `setSetting`): `cabBypass` holds every cab off through `Block::forcedOff` without touching the presets' own on/off; `cabLink` makes `UiController::linkCab` swap in an amp's `defaultCab`; `tempoSource` "preset" makes presets store and set the tempo.
- **Alignment**: `Schedule` groups the paths that meet at the mixer, adds the latency of each path's blocks, and delays the shorter paths to match the longest. The pads are sized in `Schedule::allocate()`. If a block's latency or the DI tap changes later, `Schedule::stale()` reports it and the processor recompiles from `serviceMessageThread`. The plugin reports the schedule's total latency.
- **Changing the chain type** (`presets::convertChainType`): a pure JSON transform.
  - The main path keeps its blocks, and new branches are copies of branch A without ids.
  - Stomps that don't fit the new shared zone move to the start of each branch, and rack effects that don't fit go to the master zone.
  - Pans go hard left and right when switching to Parallel, and back to centre when leaving it.

  `presets::loadRig(..., reuse)` then builds the result, reusing live blocks with a matching id and type. The change is one undo step. The browser mock has a TypeScript port of the zones and the transform (`ui/src/bridge/routing.ts`, unit-tested against the same capacities).

- **Rack effects** (`gear/racks/`, Category::Rack): 33 ordinary blocks, any of which can go in a rack, FX loop, bus, DI or master slot. They use the stereo channel mode, so a stereo master stays stereo. `racks::rackTypes()` lists them for tests and benches. Five of them (`RackCreative.cpp`: Bit Crusher, Transient Shaper, Rhythm Gate, Noise Floor, Resonator) were added so that imported racks using such effects have somewhere to land; they are OpenRig's own designs, and each knob is a real quantity that its test measures (the crusher's rate is the number of new values a second, the noise level is its RMS, the resonator's Decay is the time its note takes to fall 60 dB and its voices are within 5 cents of their notes). The Rhythm Gate follows the tempo through `setContext`. Four more in the same file play the recent past again from a `Tape` (the last few seconds of both sides, allocated in `prepare`): Grain Delay (repeats cut into overlapping grains; two grains half a grain apart add up to exactly 1, so with pitch and spray at zero it is a plain delay of exactly Time), Grain Scrub (Hold freezes the last moment and plays it backwards or forwards), Slicer (each of a bar's eight steps is either the playing or an earlier step again, read at a whole number of steps of delay) and Stutter (Catch records the next beat and repeats it). The last three pass the sound through bit for bit until they are switched on or given a pattern, and all of them take their step lengths from the tempo. With these, every effect component of the other program has a counterpart.
  - Four reverbs share `dsp::FdnReverb` (8 lines, Householder matrix, input diffusers, a separate decay below 250 Hz, slow modulation, and an `inject` input the shimmer uses for its pitch-shifted feedback). Each passes its own `FdnDesign` of line and diffuser lengths.
  - `dsp::PitchShifter` is a two-grain shifter with Hann windows that sum to one.
  - The tape machine oversamples 2x, and its dry path is delayed to match, so Mix doesn't comb-filter.

## UI

- **Rig document** (`engine/Rig.h`): the chain type and the blocks in each zone, with a revision number that bumps on every structural change. The processor turns it into a schedule. Zone acceptance rules live in `UiController::accepts()`, mirrored in `ui/src/state/dnd.ts`.
- **Bridge** (ADR 0004): one native function, `invoke(command, json)`, handled by `app/UiController`. The editor polls the controller at 30 Hz and emits `rig`, `values`, `meters` and `midi` events.
- **Editor** (`plugin/PluginEditor`): a `WebBrowserComponent` that serves the embedded `index.html` from memory. It's resizable from 900×600 to 1800×1200, and the size is saved with the plugin state.
- **Settings** (`app/Settings`): user preferences (browser tab, grouping, favourites) in `settings.json` in the user's application data folder. They're re-read on every `getSettings`, so plugin instances share them, and written through a temporary file. `OPENRIG_SETTINGS_DIR` overrides the folder for tests.
- **Gear catalog**: each entry carries its parameters and `traits`, the `describe()` output of a fresh block (a cab's cone count, for example). The browser draws models from it before they're added.
- **React app** (`ui/src/`):
  - `bridge/`: native backend and browser mock
  - `state/`: rig store, meters, drag-and-drop rules, settings, preset filtering (`presets.ts`, pure and unit-tested)
  - `components/`: knobs, switches, menus. `KnobArt.tsx` holds the SVG drawings of the five knob finishes and the flip switch; their shared gradients (`KnobDefs`) are mounted once in `App`. `Tooltips.tsx` is the one tooltip for the window: it shows any element's `title` (and an icon-only button's `aria-label`) in the app's own style, so a control explains itself by having a `title`
  - `gear/`: faceplates (`Faceplates.tsx`), miniatures for the chain and browser (`Mini.tsx`), per-model looks (`looks.ts`), and procedural textures (`textures.ts`). The textures are drawn into canvases at start-up and exposed as `--tex-*` CSS variables. Every material is a texture blended with the model's colour, so a new model only needs a look entry.
  - `views/`: the Top Bar, Gear View, Chain View, Gear Selector and Bottom Bar, laid out as in the reference app, plus the Preset Browser and the Save Preset dialog
  - `gear/ModuleRack.tsx`: how the FX loop, rack, DI and master slots look in the Gear View. Units stand side by side as vertical modules in a frame (`RackModule`, built from the parameter list like every faceplate: knobs two to a row, a wider panel for sliders or many knobs); an empty slot is a vented blank panel that takes dropped gear; a pedal or capture in such a slot rides in a `CarrierModule` whose Edit opens its own controls; the end plate names the section and its rocker switch bypasses everything in it; under each module is a strip with its power, name and previous/next model. Clicking the name opens the slot menu (`views/SlotMenu.tsx`): Type or Collection, Empty, and every model the slot takes, one list per kind. The layout follows the reference app; the drawing is OpenRig's own.
  - The Chain View draws the main path on one straight yellow cable. Split branches hang below it in orange lanes, the DI runs in blue underneath, and the lanes meet at the mixer icon. Selecting the mixer shows the studio mixer (`views/MixerView.tsx`, `components/Fader.tsx`) in the Gear View. It has the selected cab's mic and room strips, a bus strip per branch and the DI with their insert slots, and the master. Each strip has a meter on its fader's scale.

## Tuner

- **Pitch detection** (`dsp/PitchDetector`): the McLeod pitch method (normalised square difference, then the first key maximum above 0.9 of the highest peak) with parabolic interpolation. `dsp/PitchTracker` smooths it: a median of five, 80 ms log-frequency smoothing, two frames in agreement to change note, and a 0.5 s hold through unclear frames.
- **Engine** (`engine/Tuner`): the audio thread copies the input (after the input trim, as (L+R)/2) into a ring buffer, lock-free. The tuner thread analyses the newest window (about 85 ms) every 20 ms and keeps the latest reading behind a mutex for the UI. It runs at normal priority; at low priority a busy machine starved it and the display lagged.
- **Parameters**: `global.tuner` and `global.tunerMute` are host parameters (version 2). Mute is a 5 ms ramp, applied only while the tuner is on. `setTunerView` analyses without muting while the tuner view is open.
- **Advanced settings** (`engine::TunerSettings`): reference A4 (415–466 Hz), transposition (−12 to +12 semitones), temperament and root. `dsp::temperedNoteFor()` finds the nearest note in the temperament (cent tables for a root of C, rotated to the root and shifted so A stays at the reference) and names it transposed. The settings are saved with the plugin state and as a user preference.
- **View** (`views/TunerView.tsx`): a rack unit in a flight case. A row of bars on a canvas is the cents scale in Easy mode and the strobe in Advanced; Advanced adds a second unit with the settings, a pitch history and the exact figures. Live Mode keeps the LED-arc `TunerDisplay`. The chain strip (`views/ChainView.tsx`) draws every line in one SVG layer under the gear (`Wires`): it measures where the input, output, lanes, DI box, mixer, amp and loop zones are and routes rounded paths between them (main line, each extra lane leaving and rejoining, the effects loop dipping under its gear, the DI line from its box into the mixer). It measures again when the strip resizes or its contents change.
- **Strobe**: with each pitched reading, the tuner thread folds the newest audio (up to 8 target periods) into 64 bins over two periods of the target pitch, by absolute sample time. So the shape stands still when the string is in tune and moves by the pitch difference. It's stored mirrored so a sharp string drifts right. The UI draws it into two strobe bands and keeps a 5 s pitch history itself.

## MIDI

- **What it responds to**: Control Change and Program Change, as the reference app does.
- **Bindings** (`engine/Midi.h`): `{target, cc, channel, min, max, curve, latch}`. The targets are a block's parameter or on/off (by node id), a global parameter, a command (next or previous preset, A/B), a stomp slot by position (1–12, whatever is in it) and the first wah or volume pedal. `min`/`max` are percentages of the target's range (reversed if min > max). The curve (0–10, 5 linear) is an exponent on the CC value. Latch makes a footswitch flip on each press and ignore the release.
- **Where they live**: the preset's own bindings are part of the rig (`Rig::midiBindings()`), saved in presets as `rig.midi` and restored by undo, A/B and value-only reloads. The global bindings, the program-change table (128 slots, program number to preset id) and its channel are `engine::MidiSetup`. That's saved with the plugin state and as a user preference, so a new instance starts with the user's map.
- **Audio thread** (`engine::MidiRouter`): the message thread compiles both sets of bindings against the rig into a CC-indexed table of resolved targets (`ParamSet*` and index, or `Block*`), which keeps the blocks alive with shared pointers. It's published through a `Mailbox`. At the start of each block the audio thread takes the newest table, retires the old one, and applies CCs straight to parameters and bypasses, so a pedal moves with no extra latency. Global parameters, commands, program changes and learned CCs go to the message thread through a lock-free queue. They're handled in `serviceMessageThread()`, because they set host parameters or load presets.
- **Learn**: `startMidiLearn(global, target)` arms the router, which hands the next CC to the message thread instead of applying it. The binding is added to the global or preset map, replacing any binding to the same target. Learning an on/off target makes a toggle.
- **Looper and tempo commands**: footswitches for the looper's tracks, stop, undo, play/stop and clear all, and the metronome, act on the audio thread when pressed. Tap tempo goes to the message thread with the time it arrived.
- **Recompiling**: `refreshMidiMap()` runs on every service tick and recompiles when the rig's revision or either set of bindings changed.
- **Host automation** (`engine/Automation.h`): the host sees sixteen fixed parameters, `auto.1` to `auto.16` ("Param 1" to "Param 16"). What each drives (a block's parameter or its on/off) is a table in the rig (`Rig::hostBindings()`, saved as `rig.automation`, so it travels with the session, presets and undo). `HostAutomation::process` runs once per block and applies a parameter only when the host changed it, so a knob turned in the window isn't pulled back. "Changed" is measured from a baseline the message thread sets whenever a slot is assigned or a session loads (`refreshHostAutomation` gives the parameter its control's value and passes that value to the audio thread with the map), not from whatever the first block happens to see: a curve already holding the parameter somewhere else is then a change, and is applied in its first block. `OpenRigProcessor::syncHostAutomation` (service tick) does the other direction: a control moved in the window, by MIDI, a preset or undo is written to its host parameter inside a gesture so the host can record it, and a host value that no audio block picked up is applied there. The panel is the Automation tab of `views/MidiPanel.tsx`, shown only in a host.
- **Standalone**: the app switches on each MIDI input when it first appears (`PluginEntry.cpp`), since JUCE only does that on mobile.
- **UI**: right-click a knob or fader (`components/MidiLearn.tsx`) or open a unit's menu for MIDI Learn. Controls know their node through a React context set around each faceplate and mixer strip. `state/midi.ts` holds the setup; the MIDI panel (`views/MidiPanel.tsx`) edits both maps and the program table. The Bottom Bar's MIDI light flashes on the `meters` event's message count.

## Looper and tempo

- **Where it runs** (`engine/Looper`): after the rig and before the output level and tuner mute, so it records the processed sound and plays loops back through the output level. It's off until the UI first opens it. Then the message thread allocates its buffers (2 tracks, each a current and an undo copy, stereo, 3 minutes by default: about 276 MB at 48 kHz) and hands them over through a `Mailbox`. Changing the longest loop swaps in new buffers, which clears both tracks.
- **Commands**: from the UI through a lock-free queue (`post`), and from MIDI footswitches straight on the audio thread (`apply`). Both take effect at the start of the next block.
- **Tracks**: Press steps through record, then overdub or play (two orders, per track), with stop, undo, redo and clear. The first loop sets the cycle. A second loop is a whole number of cycles: a late press within an eighth of a cycle folds the extra onto the start, otherwise it records on to the next whole cycle.
- **Undo**: overdubs write to the current copy while the undo copy holds the previous take, copied in 64k-sample blocks as playback passes them, so starting an overdub costs nothing. Undo and redo swap the two. Undoing the first take empties the track (redo brings it back).
- **Metronome**: clicks at the tempo, a higher pitch on the downbeat; mute leaves only the lights. With it on, the first loop is snapped to whole beats and then locks the click to the loop, and recording can wait for a one or two-bar count-in.
- **Starts and stops** ramp over 5 ms. Stop at end waits for the loop to come round; Now stops at once.
- **Tempo**: the app's tempo (40–300 BPM, saved with the plugin state) is used unless the host sends one. Tap tempo averages the last taps once there are four; a gap over 2 s starts again.
- **UI**: the Looper mode (standalone only) shows `views/LooperView.tsx` in place of the chain. The `meters` event carries the looper's state while it's on. Export writes a loop, or both mixed until they line up, as a 24-bit WAV or AIFF (`app/AudioFiles`).

## Recorder

The 8-track recorder (F22) is in the standalone app's Recorder mode. It's off until the UI first opens it (`recorderEnable`). Four parts in `src/recorder/`:

- **`Project`** (message thread): 8 tracks of clips, plus loop and punch regions, tempo, time signature and settings. A clip is a window (start, offset, length, gain, fades and fade curve) onto an immutable source of audio, so edits never copy audio. Placing a clip carves out whatever it covers on its track: the newest clip wins. Undo and redo are snapshots of the clip lists, taken by `checkpoint` before each edit (`discardCheckpoint` when an edit turns out to do nothing). It saves as JSON (`openrig-project`, version 1).
- **`Recorder`** (audio thread): in `processBlock` it captures the dry input after the input level (`beginBlock`), runs the live rig (skipped while the recorder is open and the selected track's rig is off, so you hear what that track will play), captures the wet output (`afterRig`), and after the looper mixes in the tracks and the metronome (`endBlock`), before the output level. Blocks are split at the loop end and the punch points, so both are sample-accurate. Recording writes into 32k-frame chunks from a pool (48 kept ready). A single SPSC event queue carries take start, segment start and end, take end, chunks and lost chunks, so the message thread rebuilds each take in order. Armed tracks are silent where they're being recorded over. Clip edges always ramp over at least 96 samples. Each track has a strip: a 120 Hz low shelf, a 1 kHz peak, a 6 kHz high shelf, balance pan and volume, with gains ramped per block. Count-in is in bars before recording starts. Practice mode (speed other than 1 or pitch other than 0) runs the mix through Signalsmith Stretch and turns recording off.
- **`Freezer`** (worker thread): every track keeps its own rig and plays frozen. A second `OpenRigProcessor`, with the track's rig loaded on the message thread, renders the dry take on its own input channel (the other one silent, because the amp sums stereo as 0.5(L+R)), with the rig's latency taken out. The result is cached by (source, rig hash). Until it's ready, the newest render stands in. Rendering starts 800 ms after the last rig change.
- **`Session`** (message thread): ties the three together. The selected track's rig is the live rig: `selectTrack` loads it with `restoreTrackRig`, and `followLiveRig` (every 10 ticks) saves the live rig back to the track with `captureTrackRig`. A new take's wet sound is the recorded rig output shifted by the rig latency, so it plays at once without a render. The project's tempo follows the app tempo. Importing a file onto an empty track turns its rig off and names the track after the file. Bounce renders the loop region if it's on, otherwise the whole project, without practice changes or the click; it refuses while tracks are still rendering. Projects save as a folder with `project.json` and `audio/<id>.wav` (32-bit float). Opening drops clips whose audio is missing, with a message. Waveform overviews are one byte per 256 samples (the square root of the peak, times 255).

**UI**: `views/RecorderView.tsx` (transport, project menu, the selected track's strip) and `views/RecTimeline.tsx` (ruler with the loop and punch regions, track heads, lanes and clips). The project arrives whole in a `recorder` event whenever its revision changes; the transport's state rides on `meters.recorder` at 30 Hz. Files dropped on a lane are sent in base64 pieces (`recorderUploadBegin/Chunk/End`) and imported from a temporary file. MIDI can trigger play/stop, record, stop and rewind on the audio thread.

## Live Mode

Live Mode (F23) is a stage view in the standalone app (`views/LiveView.tsx`) driven by a footswitch controller.

- **Profile** (`engine/LiveProfile`, saved as `live` in the MIDI setup): what each of the four switches sends (a CC or a program change), the channel, whether the switches are momentary, hold gestures and their time, and the expression pedal's CC, calibrated travel and target (the first wah or volume pedal, either of them, or nothing).
- **Routing**: while Live Mode is open, `MidiRouter::compile` gives the profile's CCs to Live Mode and drops other bindings on them. Switch CCs become `LiveSwitch` events for the message thread. The expression CC drives its pedal's parameter on the audio thread, through the calibrated range (`MidiBinding::inMin/inMax`), and also reports its raw value for the screen and calibration. Program-change switches are picked out of `ProgramChange` events before the program table sees them.
- **Gestures** (`engine/LiveController`, message thread): taps, holds (timed on the processor's 30 Hz timer from the time each message arrived) and two-switch holds, in five modes: Preset, Stomp, Tuner, Tap and Looper. With hold gestures on, a tap acts on release. Without them, every press acts at once. The controller returns actions, and `OpenRigProcessor::liveApply` carries them out: loading a bank slot, changing bank, stepping through the set list, flipping a stomp's bypass, the tuner parameter, tap tempo and the looper's buttons.
- **Set list**: the program change table. Bank *n* is programs 4*n* to 4*n*+3. The bank follows the loaded preset however it was loaded.
- **UI**: a `live` event carries the whole state whenever it changes, and `meters.live` carries the switches' up/down state and the raw expression value. `setFullScreen` asks the editor to put its window in full screen (the size limit is lifted meanwhile).

## Capture amp

`gear/NamAmpBlock` wraps the NAM model with `dsp/CaptureStrip.h` (F25): a gate, a 4:1 compressor and a five-band tone EQ that each sit before or after the model, a reverb (three spring tanks built from dispersive allpass loops, plus a room and a plate on `FdnReverb`), and a dry/wet mix whose dry path is delayed by the model's latency. At their defaults they do nothing and the block is bit-exact with the model alone. When the user loads a capture whose `gear_type` includes a cab, `UiController::checkCaptureCab` bypasses that branch's cabs once the file has been read.

One model's settings can be copied and pasted (`copyNode`, `pasteNode`) or saved as that model's presets (`modelPreset*`, files in `Presets/Models/<type>/*.openrigmodel`).

## Presets

- **Snapshots** (`presets/RigState`): `captureRig()` writes the rig as JSON: the chain type, and for each zone its blocks with node id, type, bypass, parameter values and anything a block saves itself (`saveExtra`, such as a capture's path and hash). `applyRigValues()` restores a snapshot in place when the structure matches: the same zones, the same node ids and types. Only when it doesn't is the rig rebuilt (`loadRig`) and a new schedule compiled. Undo, A/B and presets all restore through this path, so changing a knob value never interrupts the audio.
- **Preset files** (`presets/Preset`): the format and schema version, tag vocabulary, and parsing that accepts bare rigs and refuses newer schemas.
- **Library** (`presets/PresetLibrary`): factory presets from binary data (`OpenRigPresetData`, from `assets/presets/factory/`), and user presets as `.openrig` files in `Documents/OpenRig/Presets` (`OPENRIG_PRESETS_DIR` overrides it). It handles listing, reading, saving (with rename and collision rules), import, export and delete. It's used on the message thread only.
- **Racks from another program** (`presets/NgrrImport`): `PresetLibrary::importFile` also takes a Guitar Rig `.ngrr`. Up to version 5 the file is an `-in-` container whose `prst` chunk is zlib-compressed XML; versions 6 and 7 nest `hsin` items and store the same ` LMX` block uncompressed. Either way the rack is a flat list of components with parameters as knob positions (0 to 1), and a split written as three markers (`Split`, `Split B`, `Split Mix`). `ngrrToRig` maps each component by name to OpenRig's nearest gear (the table `kGear`; a name that isn't in it is reported as left out, never guessed), puts it in the zone its place in the chain calls for, and carries across only knobs that do the same job, by position (`carriesFor`); times, frequencies and thresholds stay at OpenRig's defaults because the file gives positions, not values. A convolution component that holds its own impulse response and passes no dry signal is the cab: the IR is written to `Documents/OpenRig/IRs/Imported` as a float `.wav` and loaded in the IR Loader. The result is saved as a normal user preset, and an `ImportReport` (what became what: each line as a sentence and also in parts, the name in the file, the OpenRig gear, the settings copied and not copied, so the window can show the two side by side) reaches the window once through `session.imported`, as errors do through `session.error`. Containers are flattened in place, and the by-frequency and mid/side splits become a plain split. What the fixed "Global FX" section (called "Master FX" in version 5) holds goes to the master zone, and the metronome's tempo, the one setting the file stores as a plain number, becomes the preset's. An amp's gain comes from whichever knob drives it: the channel its switch selects, or the louder of two channels that are both always on. The older cabinet component is written as one unit plus a panel per cabinet and becomes one cab. Times, frequencies and thresholds are mostly not carried: the file has only positions, and the program's manual gives no ranges for them (its graphic EQ's range is itself a knob). The exceptions are in `carryMeasured`: knobs whose value at each position someone measured by rendering through the program (github.com/IamP5/tubamp, `docs/research/fx`, no licence, so only the figures are used). Those are the two-band parametric EQ's gain (40 dB across the knob) and centre (20 Hz x 1000^position), placed by frequency into OpenRig's two bell bands, and the tremolo's rate (0.2555 Hz x 64^position). A band or rate that has no place here is named in the report, not bent to fit. The same function also holds laws that source read out of the program's code without measuring, at the owner's decision: the noise gate's threshold and release, the noise reduction's threshold, the ensemble's speed (its Intensity knob is a rate, so no depth is carried in chorus mode), and the rates of one phaser and one vibrato. The comment above the function says which figure is which kind. Only a full law is used, never the two ends of a range, which is why the shelving and graphic EQs, the compressors and every delay time still stay at defaults. The version 5 layout was worked out from two user files; the newer container and the 147 component names come from the catalogue in github.com/aleivag/ngrr (MIT). Twenty public presets (two in the version 5 container, eighteen in the newer one, all but one with gear in them) were imported and rendered to audio as a check; they are not in the repository. This is the one place another product's component names appear in the code. Tests build their own files in that layout: none of that program's presets are in the repository.
- **AmpliTube 5 presets** (`presets/At5pImport`): `importFile` takes `.at5p` the same way and reports through the same `ImportReport` (`presets/ImportReport.h`). The file is plain XML: `<Chain Preset>` names one of four layouts (`Chain11` single, `Chain12` and `Chain13` two- and three-way splits, `Chain22` two in parallel, plus `Chain11Split`, one amp into two cabs), which are the four chain types here, so each section maps to one zone (`StompA1`+`StompB1` are the single chain's stomps; `StompA1`/`StompA2` the parallel chain's two inputs; `StompStereo` the split zone; `StompB1..3`, `LoopFxA..C`, `RackA..C` each path's). A slot names its model by GUID (`kUnits`, 154 models) and an amp by GUID or, failing that, by the model name its own settings carry as a suffix; the amp's name picks one of the five amps by keyword, and an amp nobody can place gets a stand-in and says so. Unlike `.ngrr`, settings are real values, so they are carried where the unit is the same on both sides: 0-10 knobs (left alone if out of range, which means the control isn't one), ms, Hz, dB and % (clamped), and gain factors converted to dB (the gate's threshold, the parametric EQ's bands). The path faders, pans and mutes go to the mixer. Units in sections the layout doesn't use are counted in a note. The earlier program's layout (`Format="at4p"`) is refused. The section-to-zone mapping was inferred from which sections hold units in 640 public presets, not from the program itself; 586 of those import and render to finite, audible audio, three in ten of them over full scale, which the report warns about.
- **File references** (`engine/FileRef`): SHA-256 of captures and IRs (hashed on the loader thread), and `resolveFile()`, which finds a moved file by name and then by hash under the search roots.
- **History** (`presets/History`): undo and redo stacks of session snapshots (rig plus A/B slots) with labels. Edits with the same merge key within 1.5 s fold into one step. The processor's `beginEdit(key, label)` records a step before a parameter edit. `recordEdit(before, …)` records a structural edit after it succeeds, so failures leave nothing behind.
- **Session** (`OpenRigProcessor`): the current preset (id, info, modified), the A/B slots and the history. The plugin state stores everything except the history. `UiController` sends it to the UI as `session` in `rig` and `values` events. Values events carry only what changed, so the UI deep-merges `session`. The same merge applies to a block's `status`, so something that goes away (a cleared capture) is sent as `null`, not left out. A value the window itself set is not sent back to it (`setParam` updates `lastValues`) unless the block changed it: an echo arriving mid-drag would pull the control back.

## Tools and packaging

- **openrig_render** (`tools/render/`): plays a WAV/AIFF/FLAC/OGG DI, or a synthesised performance (`DemoDi.cpp`: Karplus-Strong strings with pick and pickup position, palm mutes, bends and vibrato), through a preset, offline. It runs the real processor at 256-sample blocks and writes WAV, FLAC or OGG. `scripts/make-demos.sh` renders `media/audio/`, and ctest's `render_demo` checks that a factory preset comes out audible and finite.
- **Installers**:
  - macOS: `packaging/macos/make-pkg.sh` builds one productbuild package with a choice per format. It ad-hoc signs the bundles unless `OPENRIG_CODESIGN_IDENTITY` and `OPENRIG_SIGN_IDENTITY` are set.
  - Windows: `packaging/windows/OpenRig.iss` (Inno Setup) installs VST3 and CLAP into Common Files and checks for the WebView2 runtime.
  - Linux: `packaging/linux/make-tarball.sh` builds a tarball with `install.sh` (per user, `--system` or `--uninstall`).
  - `.github/workflows/release.yml` builds all three on a `v*` tag and drafts a release.
- **Icon** (`packaging/icon/`): an original SVG (the front of a guitar amp) rendered to PNG with headless Chrome, used as the plugin's ICON_BIG/ICON_SMALL.

## Realtime checks

- **AllocationGuard** (`tests/support/AllocationGuard.*`): the test runner replaces global `operator new`/`delete` and counts allocations made on the audio thread while a guard is alive. `TestHost` wraps every `processBlock` call in a guard. A self-test proves that a deliberate allocation is caught.
- **RealtimeSanitizer:** the CI job `rtsan` builds the tests with clang 20 and `-fsanitize=realtime`. `processRealtime()` is marked `[[clang::nonblocking]]`, so any allocation, lock or blocking syscall reached from `processBlock` aborts the test. Apple clang doesn't ship RTSan, so on macOS the guard alone covers this.
- **AddressSanitizer and UBSan:** `-DOPENRIG_ASAN=ON` builds with both. The CI job `asan` runs every test that way, which covers the loader, tuner and UI threads as well as the audio path.

## Validation

`scripts/validate.sh` runs three validators:
- pluginval at strictness 10 on the VST3
- clap-validator on the CLAP
- `auval -strict` on the AU (macOS). This installs the component into `~/Library/Audio/Plug-Ins/Components`, because `auval` only sees installed components.

`scripts/ui-selftest.sh` opens the real editor in `openrig_uihost`. It checks the UI round trip in both directions, then loads a preset from the Preset Browser and undoes the load with the keyboard. After that it opens the MIDI panel, records and closes a loop in the looper, and records a take on track 1 of the recorder.

`scripts/bench.sh` runs the CPU benchmark on an optimised build.
