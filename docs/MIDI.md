# BABYAGA — MIDI notes (v0.2)

## Implemented

* Note on/off with velocity, sample-accurate (the block is split at every event).
* Pitch bend: global range 0–24 semitones (`g_bend`), smoothed per engine.
* CC1 mod wheel → ZED vibrato depth (5.5 Hz, up to ±0.6 st).
* CC64 sustain (per voice pool, released voices are held correctly).
* CC120 / CC123 all sound / notes off.
* Matrix Looper: CC80 REC · CC81 PLAY · CC82 STOP · CC83 CLEAR (value ≥ 64). Full MIDI Learn comes in Phase 5.
* DAW sync: tempo, transport state and ppq position are read every block. Module clocks run from the ppq position for
  each sample while the host plays, so tempo changes during playback stay in phase. When the host is stopped they run
  free at the host tempo.
* MIDI out: ch 1 self-oscillator pitch, ch 2 EJCH arpeggiator, ch 3 DURMITOR arp, ch 4 LOVĆEN arp, ch 5 PROKLETIJE arp
  (each enabled by its own MIDI OUT switch). Incoming MIDI is passed through.

## Host limitations

| Host / format | MIDI out from BABYAGA |
|---|---|
| VST3 (Reaper, Bitwig, Cubase, Live 11+) | supported (route the track's MIDI output) |
| Standalone | supported (choose a MIDI output device in Audio/MIDI settings) |
| AU in Logic Pro | **not supported by Logic for instrument plugins** |
| AU in other hosts | host-dependent |

Proposal for Logic Pro (Phase 5): an extra **AU MIDI-FX build target** of the same codebase ("BABYAGA ARP/OSC MIDI"),
placed in the MIDI-FX slot. It produces the arpeggiator / self-oscillator note stream that Logic will then route.

## Planned (Phase 5)

MPE (per-voice pitch, pressure, timbre; lower/upper zones), polyphonic aftertouch, MIDI Learn (including the ribbon),
split zones and arpeggiator MIDI output.
