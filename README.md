# BABYAGA — fiftyONE³ · EMF Polyphonic Synth

One universal C++17 / JUCE codebase → **VST3** (macOS · Windows · Linux), **AU** (macOS), **Standalone** (all).
macOS builds are universal binaries (Apple Silicon arm64 + Intel x86_64) by default.

> **Status v0.2 — foundation delivery.** The platform-independent DSP core is implemented and tested
> (see `docs/TEST_REPORT.md`). The JUCE plugin wrapper and the main GUI are written but **have not yet
> been compiled** (no JUCE in the environment where this delivery was made). The first build on your Mac Mini is
> step 1 below. What is in and what is still to come is listed in `docs/ARCHITECTURE.md` §6.

![GUI preview](docs/images/gui_preview_100.png)
*Static preview rendered from the same layout coordinates as `Source/gui/` (not a screenshot of a running plugin).*

[![build](https://github.com/Kowloyd/babyaga/actions/workflows/build.yml/badge.svg)](https://github.com/Kowloyd/babyaga/actions/workflows/build.yml)

Every push is built and tested automatically on macOS (universal), Windows and Linux. The workflow runs ctest, pluginval and auval and uploads the plugins as artifacts (see `.github/workflows/build.yml`).

## Repository layout

```
CMakeLists.txt            one build script for every platform/format
Source/dsp/               platform-independent synthesis core (no JUCE, no OS headers)
  core/                   smoothing, ADSR, ZDF filters, PolyBLEP oscillators, voice pool
  ejch/                   ENGINE ONE: 25 EM source models, texture generator, hybrid PM, engine
  zed/                    ENGINE TWO: PEAK / PROPHET / JUNO modules, Juno chorus, engine
  BabyagaSynth.h          top level: MIDI dispatch, ribbon, master, output safety limiter
  Randomizer.h            musically constrained RANDOM
Source/plugin/            JUCE AudioProcessor + single-table parameter system
Source/gui/               industrial LookAndFeel, widgets, panels, scalable editor
Resources/Fonts/          Montserrat (OFL) static instances
tests/dsp_tests.cpp       DSP test-suite + demo renderer (builds without JUCE)
demos/                    (not in git) WAV demos: ./dsp_tests demos
docs/                     architecture, palette, MIDI notes, test report
```

## Build — macOS (Apple Silicon Mac Mini, primary)

Requirements: Xcode 15+ (command line tools), CMake ≥ 3.22, Git.

```bash
cd BABYAGA
# optional but recommended: pin JUCE locally instead of fetching on every clean configure
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git JUCE

cmake -B build -G Xcode                 # universal arm64 + x86_64 by default
cmake --build build --config Release

# arm64 only (faster while developing):
cmake -B build-arm -G Xcode -DCMAKE_OSX_ARCHITECTURES=arm64
```

Artefacts: `build/BABYAGA_artefacts/Release/{VST3,AU,Standalone}/`.
Install for testing: copy `.vst3` → `~/Library/Audio/Plug-Ins/VST3/`, `.component` → `~/Library/Audio/Plug-Ins/Components/`,
then validate the AU: `auval -v aumu Bbya F51x`. In Logic Pro: *Preferences → Plug-in Manager → Reset & Rescan* if needed.

## Build — Windows

Visual Studio 2022 (Desktop C++), CMake ≥ 3.22.

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
VST3 → `C:\Program Files\Common Files\VST3\`.

## Build — Linux

```bash
sudo apt install build-essential cmake git libasound2-dev libjack-jackd2-dev libcurl4-openssl-dev \
     libfreetype6-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
     libxrandr-dev libxrender-dev libwebkit2gtk-4.1-dev libglu1-mesa-dev mesa-common-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
VST3 → `~/.vst3/`.

## DSP tests (any platform, no JUCE needed)

```bash
c++ -std=c++17 -O2 -ISource tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests demos
c++ -std=c++17 -O2 -ISource tests/patch_tests.cpp -o patch_tests && ./patch_tests          # matrix, MPE, split
c++ -std=c++17 -O2 -ISource -Itests tests/preset_tests.cpp -o preset_tests && ./preset_tests   # renders all 1200 presets, LOCK
# or via CMake/CTest after configuring:  ctest --test-dir build -C Release
```

## Licences

Montserrat is © The Montserrat Project Authors, SIL Open Font License 1.1 (`Resources/Fonts/OFL.txt`).
JUCE is used under its own licence (AGPLv3 or commercial) — choose the JUCE licence that matches how you will distribute BABYAGA.
PEAK / PROPHET / JUNO are sonic references only; no code or assets of those instruments are used.
