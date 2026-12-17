# BABYAGA — Test Report (v0.2, Phase 1–3 foundation)

**What was actually run:** the platform-independent DSP core (`Source/dsp/`) compiled with GCC 13.3 (`-std=c++17 -O2 -Wall -Wextra`, 0 warnings) and syntax-checked with Clang, on Linux x86_64, 48 kHz, 256-sample blocks. Command: `c++ -std=c++17 -O2 -ISource tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests demos`

**What was NOT run:** the JUCE wrapper and GUI (`Source/plugin/`, `Source/gui/`) were not compiled — JUCE is not available in the build environment used for this delivery. No VST3/AU/Standalone binary has been built or loaded in a host yet. No Logic Pro / Apple Silicon test has been performed. These are the first items of the next session on the Mac Mini (see README).

Pass criteria per test: finite output, peak ≤ 1.0, |DC| < 0.02, RMS above silence. "L/R diff" > 0 shows true stereo (independent channels).

```
EJCH · 25 electromagnetic source models
  CRT Flyback Whine                  OK    peak 0.235  rms 0.0260  dc -0.0000  L/R diff 0.0227
  CRT Degauss Thump                  OK    peak 0.372  rms 0.0749  dc -0.0000  L/R diff 0.0042
  CRT Raster Buzz                    OK    peak 0.498  rms 0.1051  dc +0.0001  L/R diff 0.1062
  HDD Seek Chirp                     OK    peak 0.366  rms 0.0302  dc -0.0000  L/R diff 0.0013
  CPU Load Whine                     OK    peak 0.312  rms 0.0739  dc +0.0000  L/R diff 0.0725
  Data Bus Chatter                   OK    peak 0.365  rms 0.0796  dc +0.0000  L/R diff 0.0734
  SMPS Squeal                        OK    peak 0.428  rms 0.0930  dc -0.0003  L/R diff 0.0815
  Charger Pulse                      OK    peak 0.310  rms 0.0581  dc -0.0000  L/R diff 0.0167
  Single-Coil Hum                    OK    peak 0.256  rms 0.0614  dc -0.0000  L/R diff 0.0120
  Amp Ground Loop                    OK    peak 0.291  rms 0.0949  dc +0.0000  L/R diff 0.0055
  Fluorescent Ballast                OK    peak 0.306  rms 0.0630  dc -0.0000  L/R diff 0.0191
  Flicker Starter                    OK    peak 0.338  rms 0.0615  dc -0.0000  L/R diff 0.0458
  LED PWM Whine                      OK    peak 0.422  rms 0.0979  dc -0.0000  L/R diff 0.1164
  Transformer Hum                    OK    peak 0.333  rms 0.1074  dc -0.0001  L/R diff 0.0090
  Motor Brush Arc                    OK    peak 0.196  rms 0.0410  dc -0.0000  L/R diff 0.0233
  Stepper Motor                      OK    peak 0.381  rms 0.0888  dc -0.0000  L/R diff 0.0514
  GSM Burst                          OK    peak 0.283  rms 0.0787  dc -0.0000  L/R diff 0.0631
  Bluetooth Hop                      OK    peak 0.280  rms 0.0876  dc +0.0000  L/R diff 0.0907
  Wi-Fi Beacon                       OK    peak 0.425  rms 0.0212  dc +0.0000  L/R diff 0.0070
  White Noise                        OK    peak 0.725  rms 0.2490  dc +0.0003  L/R diff 0.2612
  Pink Noise                         OK    peak 0.725  rms 0.2881  dc +0.0001  L/R diff 0.3172
  Brown Noise                        OK    peak 0.725  rms 0.2939  dc -0.0013  L/R diff 0.3189
  Blue Noise                         OK    peak 0.206  rms 0.0461  dc -0.0000  L/R diff 0.0479
  Geiger Counter                     OK    peak 0.337  rms 0.0248  dc -0.0000  L/R diff 0.0197
  Vinyl Surface                      OK    peak 0.299  rms 0.0215  dc -0.0000  L/R diff 0.0136
EJCH · Texture Generator
  EMF NOISE                          OK    peak 0.276  rms 0.0643  dc +0.0000  L/R diff 0.0676
  MAG INTERF                         OK    peak 0.259  rms 0.0609  dc -0.0001  L/R diff 0.0567
  COIL WHINE                         OK    peak 0.173  rms 0.0539  dc +0.0000  L/R diff 0.0571
  DIG BURST                          OK    peak 0.165  rms 0.0208  dc -0.0000  L/R diff 0.0000
  XFMR DRONE                         OK    peak 0.307  rms 0.0995  dc -0.0001  L/R diff 0.0016
  FIELD MOD                          OK    peak 0.229  rms 0.0708  dc -0.0000  L/R diff 0.0744
EJCH · Hybrid Physical Modelling
  CELLO                              OK    peak 0.668  rms 0.2678  dc +0.0000  L/R diff 0.2638
  METAL PLATE                        OK    peak 0.491  rms 0.1822  dc -0.0003  L/R diff 0.2190
  RESONANT TUBE                      OK    peak 0.307  rms 0.0622  dc +0.0000  L/R diff 0.0579
  METAL STRING                       OK    peak 0.298  rms 0.0582  dc -0.0000  L/R diff 0.0572
  WOODEN BODY                        OK    peak 0.526  rms 0.2025  dc -0.0004  L/R diff 0.2314
  INDUSTRIAL                         OK    peak 0.375  rms 0.1272  dc -0.0001  L/R diff 0.1563
EJCH · Self-oscillator (no notes)
  Self-osc drone, synced             OK    peak 0.089  rms 0.0500  dc -0.0000  L/R diff 0.0036
ZED · modules
  PEAK 12dB                          OK    peak 0.404  rms 0.0966  dc -0.0000  L/R diff 0.0307
  PEAK 24dB                          OK    peak 0.395  rms 0.0964  dc -0.0000  L/R diff 0.0307
  PROPHET 12dB                       OK    peak 0.725  rms 0.2160  dc -0.0003  L/R diff 0.0717
  PROPHET 24dB                       OK    peak 0.693  rms 0.2040  dc -0.0004  L/R diff 0.0698
  JUNO 12dB                          OK    peak 0.363  rms 0.0755  dc +0.0004  L/R diff 0.0502
  JUNO 24dB                          OK    peak 0.311  rms 0.0688  dc +0.0004  L/R diff 0.0454
Stress · 100 global randomisations (level safety)
  random patches                     OK    worst peak 0.725
Performance · everything on, 10 voices per pool
  rendered 5.0 s in 1.19 s → 23.8 % of one core (worst case: 10 EJCH + 30 ZED voices + drone)

ALL TESTS PASSED — 0 failure(s)
```

## Pitch accuracy (FFT, 0.18 Hz resolution)

| Model | Note | Expected | Measured fundamental |
|---|---|---|---|
| Hybrid · Cello | G2 / D3 | 98.00 / 146.83 Hz | 98.0 / 146.9 Hz |
| Hybrid · Metal Plate | C3 | 130.81 Hz | 130.7 Hz |
| Hybrid · Resonant Tube | C2 | 65.41 Hz | 65.4 Hz (odd-harmonic series 196 / 327 / 458 Hz) |
| ZED · PROPHET chord | C4 | 261.63 Hz | 261.66 Hz |

An earlier build drove the hybrid exciter with a fixed 100 Hz mains pulse; this added a note-independent 200 Hz component and pulled the cello 20 cents sharp. The exciter now pulses at the body pitch (EBow principle); the table above is after that fix.

## Arpeggiator tests (v0.5)

`c++ -std=c++17 -O2 -ISource tests/arp_tests.cpp -o arp_tests && ./arp_tests` — GCC 0 warnings, Clang syntax-clean.

```
Arpeggiator · directions
  UP  C-E-G                                      OK   60 64 67 60 64 67 60 
  UP  grid: steps every 6000 samples             OK   0 6000 12000 18000 
  gate 50 % → note-off at 3000                 OK   3000
  DOWN                                           OK   67 64 60 67 64 
  UP/DOWN · 2 octaves, ends not repeated        OK   60 64 67 72 76 79 76 72 67 64 60 64 67 
  CHORD · octave alternation                    OK   60 64 67 72 76 79 60 64 67 
  RANDOM · stays in chord × octaves, covers it OK   9 distinct
Arpeggiator · timing
  SWING 0.5 delays off-beat by 1/4 step          OK   0 7500 12000 19500 
  DAW-locked: key mid-step waits for grid        OK   6000 12000 
  DAW-locked: slightly late key still on the beat OK   300 6000 
  free rate 8 Hz: first step immediate, then 6000 OK   1234 7234 13234 
  synced but stopped: runs at host tempo         OK   0 10286 exp 10285
Arpeggiator · HOLD / LATCH
  LATCH keeps pattern, next key replaces         OK   60 64 60 64 60 70 70 
  HOLD accumulates, release drops unheld         OK   1
  release stops pattern, every on has an off     OK   2/2
Synth integration
  EJCH arp → MIDI ch 2                         OK   18 notes
  LOVĆEN arp → MIDI ch 4                      OK   18 notes
  audio finite and safe                          OK   peak 0.416506
  LINK: three ZED arps in lock-step              OK   9 steps each

ALL ARP TESTS PASSED — 0 failure(s)
```

CPU check: the full-load benchmark measured 27–38 % of one core for both v0.4 and v0.5 on this shared machine. The spread comes from machine load; the arpeggiator stage adds no measurable cost.

## Matrix Looper tests (v0.6)

`c++ -std=c++17 -O2 -ISource tests/looper_tests.cpp -o looper_tests && ./looper_tests` — GCC 0 warnings, Clang syntax-clean.

```
Matrix Looper · tempo-synced
  loop replays the recorded bar                      OK   bar1 0.064726  bar2 0.081081
  replay is phase-locked to the bar (correlation)    OK   0.996916
  bar 3 identical to bar 2 (feedback 1, no input)    OK   
  loop length = 1 bar at 120 BPM                     OK   96000
  FEEDBACK 0.5: each overdub pass ≈ half level     OK   ratio 0.500597
  RESOLUTION 1 BAR quantises punch-in                OK   0 → 4
Matrix Looper · free (first take defines length)
  first take length (no grid)                        OK   72192
  first take rounded to RESOLUTION grid (1/4)        OK   72000
Matrix Looper · clear, source, safety
  CLEAR empties the loop                             OK   rms 0.000000
  SOURCE select: only the chosen sources are recorded OK   rms 0.000001
  10 s overdub at FEEDBACK 1 stays bounded           OK   peak 0.724798

ALL LOOPER TESTS PASSED — 0 failure(s)
```

The first run of these tests found two real defects, both fixed:

1. The play head could jitter by one sample, because the floating-point ppq position was truncated to an index. It is now rounded. Bar-to-bar correlation went from 0.906 to 0.997.
2. The feedback limiter compressed normal levels, which gave a 0.66 per-pass ratio instead of 0.50. It now uses a soft knee that is linear up to ±0.8.

## ZED EDIT + routing tests (v0.7)

```
ZED EDIT · oscillator tuning
  base pitch A3 = 220 Hz                             OK   220.00
  OSC1 OCTAVE +1 → 440 Hz                          OK   440.00
  OSC1 FINE +50 cents → 226.45 Hz                  OK   226.45
  OSC2 independent: +7 st, OCTAVE −1 → 164.8 Hz  OK   164.81
  OSC1 LEVEL 0.25 → quarter amplitude              OK   0.27
ZED EDIT · modulation
  LFO → PITCH (square, amount 0.5 = ±3 st)        OK   6.00 st peak-to-peak
  LFO synced to 1/4 (square flips on the 1/8 grid)   OK   0.08 / 0.00 / 0.08
  MOD ENV → CUTOFF opens the filter at note start  OK   start 3.94x louder, decays to 0.49
  VELOCITY → AMP (full depth)                      OK   0.25
  VELOCITY → AMP off = constant level              OK   1.00
ZED routing · serial / parallel
  serial D→L carries the signal                    OK   0.04 vs 0.00
  serial path is filtered by LOVĆEN (darker)        OK   0.03 vs dry 0.15
  cycle D↔L: L→D dropped, D→L kept             OK   active 2 dropped 8
  cycle D↔L renders finite and bounded             OK   peak 0.17
  all six links at 1.0, resonance 1.0: safe          OK   peak 0.33

ALL ZED TESTS PASSED — 0 failure(s)
```

CPU, identical fixed patch (all modules on, 10 held notes per pool, flush-to-zero as in the plugin): v0.6 18.9–20.3 % · v0.7 19.1–20.0 % of one core.

## Master effects tests (v0.8)

```
DELAY
  synced 1/4 → echo exactly one beat later           OK   at +24000
  feedback 0.5 → second repeat ≈ half              OK   0.42
  PING-PONG alternates L → R                         OK   L1 18.26 R1 0.00 L2 0.00 R2 4.99
REVERB
  RT60 follows DECAY (2.0 s)                           OK   1.82 s
  stereo tail is decorrelated (|corr| < 0.3)           OK   -0.19
  20 s decay, size 1, full diffusion: stable           OK   peak 1.15 late rms 0.03
DISTORTION / SATURATION
  4× oversampling: aliasing below −60 dBc           OK   -87.44 dBc (no oversampling: -61.00 dBc)
  oversampling improves aliasing by > 25 dB            OK   26.44 dB
  6 modes, max drive + full symmetry: finite, DC removed OK   SOFT dc -0.00  HARD dc -0.00  WAVE dc 0.00  TUBE dc -0.00  FUZZ dc -0.00  RECT dc 0.00  
  HARMONICS + BIAS raise the 2nd harmonic              OK   -148.45 → -26.25 dBc
  MIX 0 is transparent                                 OK   0.00 µ
  oversampled path latency at 200 Hz ≤ 3 samples     OK   3 samples
SENDS / RACK
  EJCH send → reverb tail after note-off             OK   1.87m vs 0.00m
  oversized host blocks are chunked safely             OK   max diff 0.00m

ALL FX TESTS PASSED — 0 failure(s)
```
