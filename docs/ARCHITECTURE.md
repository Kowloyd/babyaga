# BABYAGA — Architecture (v0.2)

## 1. Principles

* **One codebase.** All synthesis lives in `Source/dsp/` as plain C++17 with no JUCE and no OS headers, so the same
  maths runs on arm64 and x86_64, on macOS, Windows and Linux, and can be unit-tested without a host.
* **Thin wrapper.** `Source/plugin/` converts host data (parameters, MIDI, play-head) into plain structs
  (`SynthParams`, `MidiEvent`, `Transport`) once per block and calls `BabyagaSynth::process`.
* **One parameter table.** `Parameters.cpp` declares every parameter once. That table builds the APVTS layout, the
  lock-free audio-thread copy (`Binder::pull`) and the write-back used by RANDOM (`Binder::push`), so a control
  without DSP behind it, or DSP without a host parameter, cannot exist.
* **Zero-latency synthesis.** No look-ahead anywhere in the signal path. The output safety limiter has instant
  attack and no delay. (Effects that need oversampling — Phase 5 — will report their latency separately.)

## 2. Signal flow

```
MIDI in ──► BabyagaSynth (sample-accurate segmenting between events)
              │  bend · ribbon · mod wheel · sustain
              ├─► EJCH engine ── 10-voice pool ──────────────────────────────┐
              │      each voice: 6 × EmSource  ─► BLEND/MORPH gains (equal-power, pan)
              │                  TextureGenerator (6 generators, 9 macros)    │
              │                  HybridModel (EM exciter → resonant body)     │
              │      + Self-oscillator drone voice (MIDI out of its pitch)    │
              │      module clocks: sample-accurate from host ppq when playing
              ├─► ZED engine                                                   ├─► Σ ─► DC block ─► master vol
              │      PEAK  (10 voices, 2 osc, SVF 12/24)                      │       ─► peak limiter (−1 dBFS)
              │      PROPHET (10 voices, 2 osc, ZDF ladder, hard sync)        │       ─► soft ceiling ─► out L/R
              │      JUNO  (10 voices, DCO+sub+noise, ladder, chorus I/II)     │
              │      BLEND/MORPH across the three modules (equal-power)       │
              └───────────────────────────────────────────────────────────────┘
```

All stages are stereo: decorrelated noise per channel, L/R-detuned resonant bodies, osc1/osc2 stereo placement with
independent L/R filter states, stereo chorus.

## 3. Module map

| Requirement section | File(s) |
|---|---|
| Core primitives (smoothing, ADSR, SVF, ladder, resonator, PolyBLEP) | `dsp/core/*.h` |
| Voice management (10 voices, steal fade, sustain, glide) | `dsp/core/VoicePool.h` |
| EJCH 6 modules · 25 sources · DAW sync · BLEND/MORPH | `dsp/ejch/EmSources.h`, `EjchEngine.h` |
| Self-oscillator | `EjchEngine.h` (`updateDrone`) + MIDI out in `BabyagaSynth.h` |
| Electromagnetic Texture Generator | `dsp/ejch/TextureGenerator.h` |
| Hybrid Physical Modelling | `dsp/ejch/HybridModel.h` |
| ZED · PEAK / PROPHET / JUNO | `dsp/zed/ZedEngine.h` |
| Ribbon (pitch / glide / filter / modulation / morph) | `BabyagaSynth.h` |
| Intelligent RANDOM (per module, per engine, global) | `dsp/Randomizer.h`, `PluginProcessor::randomize` |
| Arpeggiators (EJCH + 3 × ZED) and note routing | `dsp/core/Arpeggiator.h`, `BabyagaSynth::routeBlock` |
| Matrix Looper | `dsp/ejch/MatrixLooper.h`, tap in `EjchEngine::render`, `PluginProcessor::looperCommand` |
| Parameters / state save | `plugin/Parameters.*`, `PluginProcessor.cpp` |
| GUI (two-row 84 HP Eurorack case) | `gui/*` |

### The 25 EM source models

| Category | Models |
|---|---|
| CRT | Flyback Whine · Degauss Thump · Raster Buzz |
| Computers / HDD | HDD Seek Chirp · CPU Load Whine · Data Bus Chatter |
| Power supplies | SMPS Squeal · Charger Pulse |
| Guitar / amp | Single-Coil Hum · Amp Ground Loop |
| Lighting | Fluorescent Ballast · Flicker Starter · LED PWM Whine |
| Transformers / motors | Transformer Hum · Motor Brush Arc · Stepper Motor |
| Wireless | GSM Burst · Bluetooth Hop · Wi-Fi Beacon |
| Noise machines | White · Pink · Brown · Blue (all note-pitchable through a tracking resonator) |
| Geiger / vinyl | Geiger Counter (Poisson clicks) · Vinyl Surface |

Every model is synthesised in real time, tracks the played pitch × module TUNE, and reads its module clock
(DAW-locked when SYNC is on, free 0.1–40 Hz otherwise).

## 4. Decisions on ambiguous points (please confirm or correct)

1. **"Individual output control" on each EM module** → implemented as *OUT PAN* (stereo placement on the EJCH bus).
   Real per-module plugin output buses (multi-out) are possible later in VST3/AU; that would change the bus layout.
2. **ZED "Glide −36…+36"** → a semitone *start offset* that the note glides in from, plus a separate *glide time*.
   EJCH "Glide Pitch −24…+24" works the same way; EJCH also has GLIDE on/off and SPEED.
3. **Texture Generator controls** → the nine requested controls are shared macros, and each of the six generators has
   its own level (and its own DSP). Fully separate controls per generator (54 parameters) belong on its EDIT page.
4. **Self-oscillator ON + notes** → the drone runs autonomously and keeps sounding; an incoming note retunes it
   (quantised to semitones if QNT is on), and the normal polyphonic voices still play. With SYNC it re-articulates on a tempo
   division. With MIDI on, its pitch is sent as MIDI notes.
5. **Polyphony** → 10 voices *per pool* (EJCH, PEAK, PROPHET, JUNO). That keeps four independent arpeggiators and the four
   split zones possible. Worst case measured: all pools full + drone = 22.6 % of one x86 core.
6. **Pitch-bend range** is one global parameter (0–24 st) shared by both engines.

## 5. Contradictions and hard parts found in the specification

* **MIDI OUT in Logic Pro.** Logic does not take MIDI out of AU *instruments*. The self-oscillator and (later) arpeggiator
  MIDI output will work in VST3 hosts and the standalone app. For Logic, options are a companion AU MIDI-FX build or
  internal-only routing — see `docs/MIDI.md`.
* **Preset volume.** 100 global + 300 EJCH + 200 hybrid + 3 × 200 ZED = **1 200 factory presets**, each required to be a
  distinct, meaningful sound. That is a sound-design job, not code. Proposal: the preset system first (Phase 5), then
  designing the presets in batches per category, with a scripted helper for levels and naming.
* **"Zero latency" vs. oversampled distortion.** Oversampling adds a small filter delay. Proposal: minimum-phase IIR
  oversampling (≈ 1–3 samples), reported to the host only while distortion/saturation is active.
* **1100 × 760 main window** cannot hold every control of the spec. As the spec says, EDIT, FX, PATCH, MPE and SPLIT will be
  separate windows.
* **True MPE per voice + Split + four arpeggiators** need a per-voice modulation matrix. The voice pools are already
  per module for this reason; the matrix is Phase 5.

## 6. Delivery status

| Area | Status in v0.2 |
|---|---|
| Universal CMake/JUCE project, VST3/AU/Standalone targets, universal macOS | ✅ written · ⏳ first build pending |
| DSP core, voice pools, glide, sustain, pitch-bend, mod-wheel vibrato | ✅ implemented + tested |
| EJCH: 6 modules, 25 sources, DAW sync, BLEND/MORPH + SPREAD | ✅ implemented + tested |
| Self-oscillator (sync, quantise, MIDI out) | ✅ implemented + tested (MIDI out untested in a host) |
| Texture Generator (6 generators) | ✅ implemented + tested |
| Hybrid PM (6 bodies, EM exciter, ADSR) | ✅ implemented + tested (pitch verified) |
| ZED: PEAK / PROPHET / JUNO (2 osc each, filters, ADSR, glide) | ✅ implemented + tested |
| Ribbon controller (5 targets) | ✅ implemented |
| RANDOM per module / per engine / global, level-safe | ✅ implemented + stress-tested (100 patches) |
| Output safety (DC block, limiter, NaN guard) | ✅ implemented + tested |
| Main GUI: Eurorack case, 2 × 84 HP rows, industrial faceplates, all controls attached, 50–150 % scaling | ✅ written · ⏳ compile pending |
| EJCH arpeggiator + 3 ZED arpeggiators (Juno-60 style, DAW-locked, swing, hold/latch, link, MIDI out) | ✅ DSP implemented + tested · ✅ GUI: ARP flip page (v0.5) |
| Matrix Looper (EJCH sources, DAW-locked, feedback, resolution, MIDI CC 80–83) | ✅ DSP + tests + GUI LOOP page (v0.6) |
| Master FX: delay, reverb, distortion, saturation; EJCH + ZED sends; SEND/INSERT; 5 presets each | ✅ DSP + tests + FX panel (v0.8) |
| Global Patch Matrix (12 sources × 11 destinations, FIELD resonator, ring mod, cycle-safe) | ✅ DSP + tests + PATCH window (v0.9) |
| MPE (per-voice pitch / pressure / slide / strike, zones, curves), poly aftertouch | ✅ DSP + tests + MPE window (v0.9) |
| Keyboard split (4 zones: range, channel, transpose, octave, velocity, volume, layering) | ✅ DSP + tests + SPLIT window (v0.9) |
| MIDI Learn (any knob / slider / ribbon, saved with the session) | ✅ right-click menu (v0.9) |
| LOCK (19 sections) honoured by every RANDOM | ✅ + tests + LOCK window (v0.9) |
| ZED EDIT pages + serial/parallel routing (cycle-safe, visual) | ✅ DSP + tests + GUI EDIT/ROUTE pages (v0.7) |
| 1200 factory presets (6 banks), user banks, browser, favourites, module selectors | ✅ + render tests + PRESET window (v0.9) |

No control appears in the GUI before its DSP exists. Since v0.9 every section of the specification is in place
(macOS builds are paused in CI by request; the code base is unchanged for macOS).

## 7. GUI layout — Eurorack case (v0.3)

Every function sits on a Eurorack-style faceplate. The faceplates are arranged in a two-row, 84 HP case with brushed side
cheeks and visible rails between the rows.

| Row | Modules (width in HP) |
|---|---|
| 1 · EJCH | SYSTEM 12 · EM 1–6 7 each · TEXTURE 10 · HYBRID PM 10 · EJCH MASTER 10 |
| 2 · ZED | DURMITOR 20 · LOVĆEN 20 · PROKLETIJE 20 · ZED MASTER 12 · PERFORM 12 |

SYSTEM (top left) carries the BABYAGA logo, the status display, the output meter, the engine switches, MASTER and UI
SCALE. PERFORM (bottom right) carries the vertical ribbon, ribbon target, bend range, GLOBAL RANDOM and the fiftyONE³
mark. No patch jacks are drawn, because routing is not patchable yet. Jacks will appear only once the Patch Matrix
(Phase 5) makes them functional.

### ZED module names (v0.4)

The three ZED modules are named **DURMITOR** (Peak-style: morph oscillators + FM, SVF), **LOVĆEN** (Prophet-style:
saw/pulse + hard sync, ladder) and **PROKLETIJE** (Juno-style: DCO + sub, ladder, chorus). Those are the names in the
GUI and in the host parameter names. The DSP code keeps the internal identifiers `Peak / Prophet / Juno`.
The ZED modules have no VU meters, and their knobs are larger (46–52 px; ADSR 34 px).

## 8. Arpeggiators (v0.5)

There are four independent arpeggiators: EJCH, DURMITOR, LOVĆEN and PROKLETIJE. The Juno-60 is the functional
reference; the code is original.

* **Direction:** UP, DOWN, UP/DOWN (the top and bottom notes are not repeated), RANDOM, CHORD. **Octaves:** 1–4.
  **Gate:** 5–100 %. **Swing:** 0–75 %; it delays every second step by up to 3/8 of a step.
* **Timing:** with MIDI SYNC on and the host playing, every step comes from the host ppq position, so it is
  sample-accurate. A key pressed in the middle of a step waits for the next grid point. A key pressed less than 12 % of a
  step late still sounds on the beat (late-key tolerance). When the host is stopped, the arp runs at the host tempo.
  With MIDI SYNC off it uses a free RATE of 0.5–30 Hz, and the first key fires immediately, as on the Juno.
* **HOLD:** notes accumulate. Switching HOLD off drops every note that is not physically held.
  **LATCH:** the pattern continues after the keys are released. The next chord replaces it.
* **EJCH source routing** (dropdown): ALL SOURCES · EM MODULES · TEXTURE · HYBRID PM · EM 1–6. The selected sources
  play the arpeggio. The other sources keep playing the held chord directly, for example a texture pad under an EM
  arpeggio. Arpeggiated and direct notes use separate voice ownership in the same pool, so they never steal each other's
  note identity.
* **LINK:** the DURMITOR arp settings and phase drive all three ZED arps. Without LINK, each ZED arp runs independently;
  with DAW sync they are still on the same grid.
* **MIDI out:** ch 1 self-oscillator · ch 2 EJCH arp · ch 3 DURMITOR · ch 4 LOVĆEN · ch 5 PROKLETIJE.
* **Parameters:** `earp_*`, `earp_target`, `z1arp_*` … `z3arp_*`, `zarp_link`. They are host-automatable and saved with
  the session.
* **GUI:** EJCH MASTER and each ZED module have an **ARP** cap that flips the faceplate to its arpeggiator page. The page
  holds ON, MIDI, DIRECTION, OCTAVES, DIVISION, GATE, SWING, RATE, SYNC, HOLD and LATCH. EJCH also has SOURCES, and
  DURMITOR also has LINK ALL. The module name stays visible on both pages. The page is view state only: it is not a
  parameter and is not saved in presets. See `docs/images/gui_preview_arp_150.png`.

## 9. Matrix Looper (v0.6)

* **Input.** Any EJCH source, selected in the SOURCE dropdown: ALL · EM MODULES · TEXTURE · HYBRID PM · EM 1–6. The
  signal is tapped inside the EJCH voices before the master volume. The looper's own output is added after the engine, so
  it can never reach its own input, which rules out an invalid feedback loop.
* **SYNC on.** The length is 1/2, 1, 2, 4 or 8 bars at the host tempo. While the host plays, the play/record head is
  computed from the host ppq position (rounded, so it never jitters by a sample). With the host stopped, it follows a free
  clock at the host tempo.
* **SYNC off.** The first take sets the length: REC starts it, and REC off or PLAY closes the loop. With a RESOLUTION grid,
  the length is rounded to that grid.
* **RESOLUTION** (OFF · 1/16 · 1/8 · 1/4 · 1 BAR) quantises when recording starts and stops.
* **FEEDBACK.** While overdubbing, the old material is multiplied by FEEDBACK and passes through a tape-like tone that
  darkens as feedback rises. A soft knee (linear up to ±0.8) keeps it bounded, so repeated passes build up evolving
  textures. Tested: at 0.5 each pass is 0.50 × the previous one; at 1.0 a 10 s overdub stays below 1.0.
* **Transport.** REC, PLAY, STOP and CLR work the same from the GUI and from MIDI: CC 80 REC (toggle), CC 81 PLAY
  (toggle), CC 82 STOP, CC 83 CLEAR, each at value ≥ 64. Pressing REC also switches the looper and PLAY on. CLEAR runs in
  chunks of at most 1 MB per audio block.
* **Memory.** Stereo float, up to 64 s and at most 8.4 M samples per channel (≈ 64 MB), allocated in `prepareToPlay`.
  Nothing is allocated on the audio thread.
* **GUI.** The **LOOP** cap on EJCH MASTER (next to RND and ARP) flips the faceplate to the looper page:
  - ON and SYNC
  - an 8 × 4 matrix (recorded cells glow with their level; the playhead cell is bright, and amber while recording)
  - a status line
  - REC, PLAY, STOP and CLR
  - LENGTH, RESOLUTION, FEEDBACK, VOL and SOURCE

  See `docs/images/gui_preview_loop_150.png`.
* **Not yet.** The loop audio is not saved with the session or with presets (only the settings are). Saving it needs a
  decision, because it can add up to 64 MB to a session.

## 10. ZED EDIT pages and routing (v0.7)

**EDIT page** (EDIT cap on each ZED module). Every control is a host parameter:

* **Oscillators:** OSC 1 (WAVE, OCTAVE −2…+2, FINE ±50 ct, LEVEL) and OSC 2 (WAVE, OCTAVE, FINE, LEVEL). Each
  oscillator has its own wave, so the oscillators are tuned and shaped independently. Plus NOISE into the filter and
  filter DRIVE.
* **LFO 1 and LFO 2:** SINE, TRI, SAW, SQUARE or S&H. Free RATE of 0.05–30 Hz, or SYNC to a tempo division (locked to
  the host ppq while it plays). DESTINATION and bipolar AMOUNT.
* **MOD ENV:** its own ADSR, with DESTINATION and bipolar AMOUNT.
* **Destinations:** PITCH (±12 st) · OSC2 PITCH (±24 st, classic sync sweeps on LOVĆEN) · CUTOFF (±6 oct) · RESO ·
  WAVE · COLOR · AMP (tremolo) · PAN. Amounts follow a signed-square curve for fine control near zero.
* **Performance:** VEL > AMP, VEL > CUTOFF, KEY TRACK and stereo SPREAD.
* Modulation is evaluated at control rate (every 8 samples), together with the filter coefficients.

**ROUTE page** (ROUTE cap on ZED MASTER).

* Six link knobs (D>L, D>P, L>D, L>P, P>D, P>L) and three OUT switches.
* A module that feeds another passes through the receiving module's filter section (LPF/HPF, resonance, drive,
  12/24 dB) and into that module's channel. This gives serial chains, parallel layers and mixtures of both. Turning a
  module's OUT off makes it heard only through the modules it feeds.
* Modules are processed in topological order. If the links form a cycle, the backward links are dropped, and the diagram
  shows them as red dashed arrows. Active links glow with their amount.
* Tested: links at maximum and full resonance stay bounded.

**Performance fix found while benchmarking.** The ADSR approached its sustain level asymptotically, so with sustain 0
it produced denormal floats. Without flush-to-zero this made ZED about 70 % slower. The envelope now snaps exactly to
sustain. It also caches its coefficients instead of calling `exp()` every sample. On an identical patch, v0.7 now runs
at the same CPU as v0.6.

## 11. Master effects (v0.8)

The **FX** cap on SYSTEM opens the MASTER EFFECTS panel over the dimmed instrument. Its 84 HP row holds:

| Module | Width |
|---|---|
| FX SENDS | 12 HP |
| DELAY | 18 HP |
| REVERB | 20 HP |
| DISTORTION | 17 HP |
| SATURATION | 17 HP |

* **Signal path.** EJCH (including the looper) and ZED are rendered on separate buses. FX SENDS sets four send levels
  per engine.
* **SEND mode (default).** Four parallel aux buses, whose returns are added to the dry mix. For DELAY and REVERB, MIX
  is the return level. For DISTORTION and SATURATION, MIX blends wet and clean inside the bus. Switching an effect off
  fades its return over about 40 ms and then clears its buffers, so the tail is never cut off with a click.
* **INSERT mode.** The full mix runs through DIST → SAT → DLY → REV in series.
* **DELAY.**
  - STEREO / PING-PONG / DUAL (right side at 3/4 of the time) / MONO.
  - TIME in ms, or a synced DIVISION. Time changes glide like tape, but the first block starts at the exact time.
  - FEEDBACK runs through a LOW CUT / HIGH CUT filter and a soft saturator, so it cannot run away.
  - MOD DEPTH and RATE in quadrature between left and right, plus M/S WIDTH and MIX.
* **REVERB.**
  - An 8-line FDN with energy-preserving Hadamard mixing and a per-line RT60 gain (DECAY 0.2–20 s).
  - PRE-DELAY, 8-tap EARLY REFLECTIONS, four input-diffusion all-passes (DIFFUSION), SIZE scaling, DAMPING inside the
    loop.
  - Two modulated lines to avoid a metallic sound, plus M/S WIDTH, LOW and HIGH CUT on the wet signal, and MIX.
* **DISTORTION** (4× oversampled): SOFT, HARD, WAVEFOLD, TUBE, FUZZ or RECTIFY. Controls: DRIVE 0–48 dB, TONE (tilt),
  CHARACTER (shape for each mode), SYMMETRY (bias whose static offset is cancelled, plus a DC blocker), MIX and OUTPUT.
* **SATURATION** (2× oversampled): DRIVE, WARMTH (low-mid emphasis going in, top roll-off coming out), HARMONICS (added
  2nd and 3rd), BIAS, TONE, MIX and OUTPUT, with automatic level compensation for drive.
* **Oversampling.** Elliptic minimum-phase IIR filters with 96 dB rejection, designed by `tools/design_oversampler.py`.
  The group delay at low frequencies is about 2–3 samples, so the plugin reports no latency to the host.
* **Presets.** Five factory presets per effect (20 in total) in `plugin/FxPresets.h`. They are applied through the host
  parameters, so they are undoable and automatable.
* **CPU.** With all four effects on and every send at 0.5, the load rises from about 19–20 % to about 23–24 % of one
  core on the reference patch.
* **Defects found and fixed while testing:**
  1. The delay's time smoother started from its default value, so the first echo arrived about 100 samples early.
  2. The fractional read was off by one sample.

## 12. Global Patch Matrix (v0.9)

`Source/dsp/PatchMatrix.h`, `PatchParams` in `SynthParams.h`, PATCH window (`Source/gui/Windows.cpp`).

* **Sources (rows):** EM 1–6, TEXTURE, HYBRID (EJCH now renders every source into its own stereo bus),
  DURMITOR / LOVĆEN / PROKLETIJE (per-module outputs after the ZED serial routing), LOOPER playback.
* **Destinations (columns):** RING MOD into EM 2–6 (per voice, only from a lower-numbered module → feed-forward),
  ZED module inputs (through that module's own filter section, separate filter state), FIELD resonator
  (LP / BP / HP state-variable or tuned comb, output joins the EJCH bus so EJCH FX sends apply), LOOPER input,
  OUTPUT.
* ZED→ZED cells are the existing serial links (`zr_*`, topological order, backward links dropped and shown red);
  ZED→OUT is `zr_out*`; EJCH→LOOPER is the looper source selector.
* **Feedback protection by construction:** everything routed *into* a destination is processed there and goes
  to the output only — it is never re-sent into the matrix, so no audio loop can be closed. Destination inputs
  are soft-limited (unity below 0.7, smooth ceiling 1.5); gains are ramped per block (click-free).
* Stress test: every cell, ring and link at 1.0, comb FIELD at max resonance, looper feedback 1.0 → peak 0.72.

## 13. MPE, polyphonic aftertouch and the keyboard split (v0.9)

* `Source/dsp/core/Mpe.h`: one `MpeState` (per-channel bend, pressure, slide; poly aftertouch per key). Every
  EJCH and ZED voice owns a `VoiceMpe` that follows **its own** channel/note, smoothed (1–40 ms).
* Zones: LOWER (master ch 1, members 2…) or UPPER (master ch 16, members 15…), 1–15 members, per-note bend
  range 0–96 st (default 48). Master-channel bend stays global (± bend range).
* Three assignable dimensions — PRESSURE (channel pressure / poly AT), SLIDE (CC 74), STRIKE (velocity) —
  each with destination (AMP, CUTOFF, PITCH, VIBRATO, WAVE, RESO), amount ±1 and a response curve.
  On EJCH, CUTOFF is a per-voice tone tilt (EJCH has no filter); WAVE/RESO act on the ZED voices.
* Voice keys include the expression slot, so the same note on two MPE channels sounds twice and releases correctly.
* Split: zone 0 = EJCH, 1–3 = ZED modules; range, MIDI channel, transpose, octave, velocity window, volume.
  Overlapping ranges layer. Each zone remembers the note it started per (channel, key), so note-offs are correct
  even if transpose or range changes while keys are held.

## 14. MIDI Learn and LOCK (v0.9)

* Right-click any knob, slider or the ribbon → MIDI LEARN / FORGET / RESET. The next CC (any channel) is bound;
  one CC per parameter and one parameter per CC. CC 64, 80–83 (looper) and 120–127 keep their fixed meaning.
  The map is saved with the session.
* 19 LOCK sections (EM 1–6, texture, hybrid, EJCH master, EJCH arp, looper, the three ZED modules, ZED master
  incl. routing, ZED arps, effects, patch matrix, MPE + split). A locked section is skipped by its own RND button
  and by GLOBAL RANDOM. Global random now covers every section (arps, looper settings, FX, matrix, MPE dims) with
  musical constraints; 50 random instruments rendered: all finite, peak ≤ −1 dBFS.

## 15. Presets (v0.9)

| Bank | Factory | User | Scope |
|---|---|---|---|
| GLOBAL | 100 | 100 | whole instrument (engines, matrix, MPE, split, FX, arps, looper settings) |
| ENGINE ONE | 300 | 300 | EM 1–6, texture, hybrid, EJCH master + arp, ring mods, looper settings |
| HYBRID PM | 200 | 200 | hybrid generator |
| DURMITOR / LOVĆEN / PROKLETIJE | 200 each | 200 each | the module + its arpeggiator |

* Factory sounds are generated by `Source/dsp/presets/FactoryPresets.h`: hand-written sound-design recipes per
  category and engine (e.g. ZED drums: kick / snare / hat / tom / zap with pitch envelopes; hybrid brass: tube body,
  high excitation; EJCH pads: wide morph window + texture field) with deterministic, constrained variation.
  Names come from the sound (a ZED "Kick" is a kick), unique per bank, sorted A–Z inside each category.
* **Level matching:** `tools/calibrate_presets.cpp` renders every preset and writes `FactoryPresetGains.h`
  (correction per preset; sounds that cannot reach the level within their volume range are redesigned).
  Result: loudness (loudest 100 ms) −22 dBFS for ≥ 90 % of every bank within ±3 dB (DURMITOR 100 %, ENGINE ONE 99.7 %), none below −32 dBFS, none at the limiter. The generator makes one RNG call per statement, so the presets are identical with GCC, Clang and MSVC.
* User presets: `<user app data>/BABYAGA/Presets/<bank>/<name>.bbypreset` (XML, full parameter set; loading
  applies the bank scope only). Favourites: `favourites.xml`. LOCKs and looper transport are never changed by a preset.
* Host programs = the 100 GLOBAL factory presets.
