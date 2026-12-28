<div align="center">

<img src="packaging/icon/openrig.svg" width="128" alt="OpenRig logo">

# OpenRig

**A free, open-source guitar and bass rig: amps, cabinets, pedals and studio effects in one window.**

Plugin (VST3, AU, CLAP) and standalone app for macOS, Windows and Linux.

**[Website](https://naveenkash.github.io/openrig/)** · **[Download for macOS](https://github.com/naveenkash/openrig/releases/latest)**

[![License: AGPL-3.0](https://img.shields.io/badge/license-AGPL--3.0-blue)](LICENSE)

[Listen](#listen) · [Install](#install) · [Quick start](#quick-start) · [More sounds](#more-sounds-captures-and-irs) · [Build](#build-from-source) · [Built with](#built-with)

![OpenRig playing the Arena Lead preset](media/images/rig.jpg)

</div>

## What it is

Plug in a guitar or bass, pick a preset, and play. OpenRig gives you a whole signal chain on screen (pedals, amp, cabinet with microphones, studio effects and a mixer) and lets you drag gear in and out of it.

- **Its own gear.** Amps, cabinets, pedals and studio effects, all original designs. Nothing to download.
- **Amps that work like the ones they follow.** Each amp has the controls of the amp its circuit follows, in the same order: two volumes where the original has two channels, a vibrato channel, a Cut knob. On three of them you move the guitar lead between the input sockets. [SOURCES.md](SOURCES.md) says what each one was read from, and what could not be checked.
- **Other people's gear too.** It plays community [Neural Amp Modeler](https://www.neuralampmodeler.com) captures of real amps and standard cabinet impulse responses.
- **For practising and playing live.** A looper, an 8-track recorder that can slow a song down, a strobe tuner, and a Live Mode you play from a MIDI pedalboard.
- **Free to use and to change.** The code is under the AGPL-3.0 licence.

> **Status: v1.0 is out for macOS, Windows and Linux.** Windows and Linux arrived in 1.0.3 and have had less testing. 1.1 gives each amp the controls of the amp it follows. What comes next is content: more gear and more presets.

| Preset Browser | Tuner |
| --- | --- |
| ![Preset Browser](media/images/presets.jpg) | ![Tuner](media/images/tuner.jpg) |

## Listen

A real electric guitar, played by a professional guitarist and recorded dry, then run through OpenRig with `openrig_render` (see [Demo clips](#demo-clips)). These are the clips on the landing page. The only other change is that every clip is set to the same loudness, so you compare the sound and not the volume.

| Preset | Through OpenRig | The dry guitar | Try it |
| --- | --- | --- | --- |
| Amber Crunch: straight into a 4x12 | [listen](site/public/audio/amber-crunch-rig.mp3) | [listen](site/public/audio/amber-crunch-dry.mp3) | factory preset |
| Tape Slap: twang, one quick repeat | [listen](site/public/audio/tape-slap-rig.mp3) | [listen](site/public/audio/tape-slap-dry.mp3) | [preset](site/public/presets/tape-slap.openrig) |
| Velvet Tremolo: clean, slow pulse | [listen](site/public/audio/velvet-tremolo-rig.mp3) | [listen](site/public/audio/velvet-tremolo-dry.mp3) | [preset](site/public/presets/velvet-tremolo.openrig) |
| Sunday Rotary: a spinning speaker | [listen](site/public/audio/sunday-rotary-rig.mp3) | [listen](site/public/audio/sunday-rotary-dry.mp3) | [preset](site/public/presets/sunday-rotary.openrig) |
| Jet Stream: crunch through a phaser | [listen](site/public/audio/jet-stream-rig.mp3) | [listen](site/public/audio/jet-stream-dry.mp3) | [preset](site/public/presets/jet-stream.openrig) |
| Black Iron: two high-gain amps, wide | [listen](site/public/audio/black-iron-rig.mp3) | [listen](site/public/audio/black-iron-dry.mp3) | [preset](site/public/presets/black-iron.openrig) |
| Last Encore: lead, stereo delay | [listen](site/public/audio/last-encore-rig.mp3) | [listen](site/public/audio/last-encore-dry.mp3) | [preset](site/public/presets/last-encore.openrig) |
| Northern Lights: clean into shimmer | [listen](site/public/audio/northern-lights-rig.mp3) | [listen](site/public/audio/northern-lights-dry.mp3) | [preset](site/public/presets/northern-lights.openrig) |

To try a preset, download its file and choose **Import** in the Preset Browser.

The guitar recordings are 16-second excerpts from [Guitar-TECHS](https://zenodo.org/records/14963133) (Pedroza, Abreu, Corey and Roman, ICASSP 2025), used under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). They were cut to length, faded, set to a common level and made mono; the playing is theirs.

## Install

Download the installer for your system from the [Releases page](https://github.com/naveenkash/openrig/releases/latest).

Or install from a terminal. On macOS or Linux, this downloads the latest release and runs its installer:

```sh
curl -fsSL https://naveenkash.github.io/openrig/install.sh | bash
```

On macOS with [Homebrew](https://brew.sh):

```sh
brew tap naveenkash/tap
brew trust naveenkash/tap   # Homebrew 7 and later ask for this before using a tap
brew install --cask openrig
```

<details open>
<summary><b>macOS</b> (12 or later, Apple Silicon and Intel)</summary>

1. Open `OpenRig-<version>-macOS.pkg`. The installer lets you choose the formats:
   - VST3, AU and CLAP install to `/Library/Audio/Plug-Ins/`
   - the standalone app installs to `/Applications`
2. The package isn't signed by Apple yet, so macOS will refuse to open it the first time. To allow it:
   1. Right-click (or Control-click) the `.pkg` and choose **Open**, then confirm.
   2. If there's no Open button, go to **System Settings → Privacy & Security**, scroll down to the message about OpenRig, and click **Open Anyway**.
3. Rescan plugins in your DAW. For Logic Pro and GarageBand, OpenRig is under **Audio Units → OpenRig**.

To remove OpenRig, open **Uninstall OpenRig** in Applications. It removes the app and all three plugins and keeps your presets in `Documents/OpenRig`. Moving the app to the Bin does not remove the plugins.

On first launch the standalone app asks for microphone access. That's how macOS asks for audio input, so allow it to hear your guitar.

</details>

<details>
<summary><b>Windows</b> (10 or 11, 64-bit)</summary>

1. Run `OpenRig-<version>-Windows.exe`.
   - The VST3 and CLAP plugins go to `C:\Program Files\Common Files\VST3` and `...\CLAP`.
   - The standalone app goes to `C:\Program Files\OpenRig`.
2. The installer isn't code-signed yet, so SmartScreen may warn you. Click **More info → Run anyway**.
3. The editor needs the Microsoft Edge WebView2 Runtime. Windows 11 already has it. On Windows 10 the installer checks for it and gives you the download link if it's missing.

For low latency in the standalone app, open **Preferences → Audio & MIDI** and choose **Windows Audio (Exclusive Mode)** or **Windows Audio (Low Latency Mode)**. ASIO isn't supported in the app yet; in a DAW, use the DAW's ASIO settings.

</details>

<details>
<summary><b>Linux</b> (x86-64)</summary>

You need Ubuntu 24.04, Debian 13 or another Linux with glibc 2.38 or newer. Install the runtime libraries first. On Debian and Ubuntu:

```sh
sudo apt install libgtk-3-0t64 libwebkit2gtk-4.1-0 libasound2t64
```

Then unpack `OpenRig-<version>-Linux-x86_64.tar.gz` and run the install script:

```sh
./install.sh               # for you only: ~/.vst3, ~/.clap, ~/.local/bin
sudo ./install.sh --system # for everyone: /usr/local/lib/vst3, /usr/local/lib/clap
./install.sh --uninstall   # add --system to remove a system install
```

The one-line install runs the same script, and takes the same options after `bash -s --`: for everyone, `curl -fsSL https://naveenkash.github.io/openrig/install.sh | sudo bash -s -- --system`.

</details>

## Quick start

1. **Connect your guitar** to your audio interface.
   - In the standalone app, click the **Preferences** button at the top right, open **Audio & MIDI**, and choose your interface and its input.
   - In a DAW, put OpenRig on a mono or stereo track with input monitoring on.
2. **Set your input level.** Play hard and turn the **Input** knob at the bottom left until the meter peaks around −6 dB without reaching the red.
3. **Tune.** Click the tuner icon at the start of the chain and play a string. Press **Power**, with **Mute** lit, to silence the output while you tune.
4. **Pick a preset.** Use the arrows next to the preset name, or open the Preset Browser (the folder icon) to filter by style and character. Double-click a preset to load it.
5. **Shape it.** Click any block in the chain to bring it up at full size, and turn its knobs. Drag pedals from the Gear Selector on the right into the chain.
   - **Combo amps.** A combo stands whole on the floor. Click its grille cloth to bring the panel close up, and again to step back.
   - **Input sockets.** On Silverbell, Porchlight and Lamplight, click a socket to plug the lead into it. Only that channel is heard, and socket 2 is half as loud as socket 1.
   - **See it.** Press **Scope** in the bottom bar to watch your guitar and your sound as a wave or a spectrum while you turn the knobs.
6. **Keep what you just played.** In the standalone app, press **Keep that!** after playing something good. It saves what you just played as a take, though nothing was recording, and you can change the amp and pedals afterwards. It remembers up to the last three minutes, in memory only.
7. **Match a recording.** Have a recording of an electric guitar on its own? Press the **Match a recording** button in the top bar and choose the file. OpenRig tries its amps and cabs, all on your computer, and sets up the closest one. In the standalone app, play the same part first and it gets closer still. It's a starting point to finish by ear: echo and reverb aren't matched, and a full song with drums or singing throws it off.
8. **Compare and keep it.**
   - Press **B**, change something, and switch between **A** and **B** to compare.
   - **Cmd/Ctrl+Z** undoes any step.
   - **Cmd/Ctrl+S** saves to your presets in `Documents/OpenRig/Presets`.

**Reading the chain:** the yellow line is your signal through the pedals, amp and cab. A blue line is the DI path, the clean guitar going around the amp; it is dark while muted. Orange lines are the extra amps in a split rig.

## More sounds: captures and IRs

OpenRig's own amps and cabs need nothing extra. To play a real amp that someone has captured, use the **Capture Amp** (Amps tab) and the **IR Loader** (Cabs tab).

| You want | File type | Where to get it |
| --- | --- | --- |
| A real amp or pedal | `.nam` | [TONE3000](https://www.tone3000.com) hosts thousands of free community captures. |
| To capture your own amp | `.nam` | The [Neural Amp Modeler trainer](https://github.com/sdatkinson/neural-amp-modeler) is free and open source. |
| A real cabinet | `.wav`, `.aiff`, `.flac` | Free impulse responses are on TONE3000 and from many cab makers. |

Standard and Lite captures run comfortably; larger ones use more CPU.

Keep the files in `Documents/OpenRig` (for example `Documents/OpenRig/Captures` and `Documents/OpenRig/IRs`). If a preset refers to a file that has moved, OpenRig searches that folder for it by name and by content.

Guitar Rig rack presets (`.ngrr`, from version 5, 6 or 7) and AmpliTube 5 presets (`.at5p`) can be imported from the Preset Browser. OpenRig rebuilds the preset from its own gear, in the same order, and tells you what each part became. It is a starting point, not the same sound: the amps and effects themselves are different, and the result can be louder or quieter than the original. An impulse response stored inside a `.ngrr` file is kept and loaded as the cab. Presets from other apps can't be imported.

## Build from source

You need:

- [CMake](https://cmake.org) 3.25 or later and [Ninja](https://ninja-build.org)
- a C++20 compiler: Xcode 15+, Visual Studio 2022+, or clang/gcc on Linux
- [Node.js](https://nodejs.org) 22.12 or later (for the UI)
- on Linux, the JUCE dependencies: `libasound2-dev libgtk-3-dev libwebkit2gtk-4.1-dev libcurl4-openssl-dev libfreetype-dev libfontconfig1-dev`

```sh
git clone --recurse-submodules https://github.com/naveenkash/openrig.git
cd openrig
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

- Plugins are written to `build/src/OpenRig_artefacts/<Config>/`. To copy them into your user plugin folders after each build, configure with `-DOPENRIG_COPY_PLUGINS=ON`.
- To work on the UI in a browser against a mock engine, run `npm ci && npm run dev:ui`.
- To load the UI from that dev server inside the real plugin, set `OPENRIG_UI_DEV_URL=http://localhost:5173`.
- To work on the landing page, run `npm ci && npm run dev:site`.

### Where things are

```text
src/        the app: the C++ in layers (dsp, engine, gear, presets, recorder, app, plugin) and its interface in ui/
site/       the landing page, separate from the app
assets/     factory presets, built into the app
tests/      C++ tests
bench/      CPU benchmark
tools/      openrig_render, for playing a recording through a preset, and the scripts that render the gear's pictures
scripts/    checks, validation and demo clips
packaging/  installers
external/   libraries, as git submodules
```

<details>
<summary><b>Validation, benchmark and installers</b></summary>

```sh
scripts/validate.sh build Release   # pluginval, clap-validator, auval
scripts/bench.sh build Release      # CPU benchmark
```

```sh
packaging/macos/make-pkg.sh build Release dist        # dist/OpenRig-<version>-macOS.pkg
packaging/linux/make-tarball.sh build Release dist    # dist/OpenRig-<version>-Linux-<arch>.tar.gz
iscc /DVersion=1.0.3 /DArtefacts=%CD%\build\src\OpenRig_artefacts\Release packaging\windows\OpenRig.iss   # Windows, Inno Setup 6
```

The macOS package is ad-hoc signed. To sign it properly, set `OPENRIG_CODESIGN_IDENTITY` (a Developer ID Application identity) and `OPENRIG_SIGN_IDENTITY` (a Developer ID Installer identity). Pushing a `v*` tag runs `.github/workflows/release.yml`, which builds all three installers and drafts a release. After publishing a release, run `scripts/update-cask.sh`: it puts the new version and the installer's hash in the Homebrew cask ([naveenkash/homebrew-tap](https://github.com/naveenkash/homebrew-tap)). The one-line install script finds the latest release by itself.

</details>

### Demo clips

`openrig_render` plays a recording through any preset, offline:

```sh
build/tools/render/openrig_render --list
build/tools/render/openrig_render --preset factory/amber-crunch --input my-di.wav --output crunch.wav
build/tools/render/openrig_render --preset my-tone.openrig --demo auto --output demo.ogg
```

- `--input` takes WAV, AIFF, FLAC or OGG. `--demo` uses a synthesised performance instead (`rock`, `clean`, `lead`, `bass`, or `auto` to match the preset's tags).
- The output format follows the extension: `.wav`, `.flac` or `.ogg`.
- `scripts/make-demos.sh` makes the clips above again, in `site/public/audio/`, and the waveforms the landing page draws, from the dry recordings in `media/audio/`. It needs ffmpeg and Node.

## Built with

OpenRig stands on these open-source projects:

| Project | What OpenRig uses it for | Licence |
| --- | --- | --- |
| [JUCE](https://github.com/juce-framework/JUCE) | Plugin formats, audio and MIDI devices, the app window | AGPL-3.0 |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | Playing `.nam` captures | MIT |
| [Eigen](https://gitlab.com/libeigen/eigen) | Maths behind the captures | MPL-2.0 |
| [CLAP](https://github.com/free-audio/clap) and [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) | The CLAP plugin format | MIT |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) | Practice speed and pitch in the recorder | MIT |
| [nlohmann/json](https://github.com/nlohmann/json) | Presets and settings | MIT |
| [React](https://github.com/facebook/react) and [Vite](https://github.com/vitejs/vite) | The user interface and its build | MIT |
| [Tailwind CSS](https://github.com/tailwindlabs/tailwindcss) | Styling the interface | MIT |
| [Inter](https://github.com/rsms/inter) | The interface typeface | OFL-1.1 |
| [Catch2](https://github.com/catchorg/Catch2) | Tests | BSL-1.0 |
| [pluginval](https://github.com/Tracktion/pluginval) and [clap-validator](https://github.com/free-audio/clap-validator) | Checking the plugins against the formats | GPL-3.0, MIT |

The full list, with licence texts, is in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). All artwork and code for the amps, cabinets and effects is OpenRig's own. Many follow the published circuits of well-known gear: [SOURCES.md](SOURCES.md) says which, and what is an estimate. Those product names are trademarks of their owners, who have no connection with OpenRig ([TRADEMARKS.md](TRADEMARKS.md)).

## Contributing

Bug reports, presets and new gear are welcome.

- Read [ARCHITECTURE.md](ARCHITECTURE.md) first: it explains how the engine, the gear and the interface fit together.
- New gear is a C++ block, one catalogue entry and one line describing how it is drawn. `src/gear/stomps/DriveEq.cpp` is a short, complete example.
- Before sending a change, run `scripts/check.sh` (formatting, structure, lint, types and the interface's tests, in seconds; it needs `npm ci` once and clang-format 21), then `ctest --test-dir build` if you changed C++. Audio code needs a test showing it doesn't allocate on the audio thread.
- No brand names in a model's name or artwork, and no code, models or artwork from commercial products. The product a circuit follows goes in `src/gear/BasedOn.cpp`, and its sources in [SOURCES.md](SOURCES.md); see [TRADEMARKS.md](TRADEMARKS.md).

## Licence

[AGPL-3.0](LICENSE). You can use, study, change and share OpenRig; if you distribute a changed version, or run one as a network service, you must share its source under the same licence.
