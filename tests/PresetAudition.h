// BABYAGA — shared audition helpers for the preset tests and tools/calibrate_presets.cpp
#pragma once
#include "dsp/BabyagaSynth.h"
#include "dsp/presets/FactoryPresets.h"
#include <vector>

namespace audition
{
using namespace bby;
using namespace bby::presets;
static constexpr double kSR = 48000.0;
static constexpr int kBlock = 512;
static constexpr double kTargetDb = -22.0;   // loudness target: loudest 100 ms window (dBFS RMS)

inline int noteFor (const std::string& cat) { return cat == "BASS" ? 36 : cat == "DRUMS" ? 48 : 60; }

/** Context the bank is auditioned in (other engines muted). */
inline SynthParams context (int bank, const SynthParams& preset)
{
    SynthParams p;
    if (bank == Global) { applyScope (Global, preset, p); return p; }
    if (bank == EngineOne) { p.global.zedOn = false; applyScope (EngineOne, preset, p); p.fx = FxParams {}; return p; }
    if (bank == Hybrid)
    {
        p.global.zedOn = false; for (auto& m : p.em) m.on = false; p.texture.on = false;
        applyScope (Hybrid, preset, p); return p;
    }
    const int k = bank - Durmitor;
    p.global.ejchOn = false; for (auto& z : p.zed) z.on = false;
    applyScope (bank, preset, p);
    p.zedMaster.morph = (float) k; p.zedMaster.spread = 0.0f;
    return p;
}

struct Features { double loudDb = -200, rmsDb = -200, bright = 0, attack = 0, sustain = 0, late = 0; float peak = 0; bool finite = true; };

inline Features audition (const SynthParams& p, int note)
{
    BabyagaSynth s; s.prepare (kSR, kBlock); s.setParams (p);
    Transport t; t.sampleRate = kSR; t.bpm = 120; t.playing = true;
    std::vector<float> L (kBlock), R (kBlock), x;
    const int on = (int) (kSR * 2.5), total = (int) (kSR * 3.1);
    for (int pos = 0; pos < total; pos += kBlock)
    {
        std::vector<MidiEvent> ev;
        auto add = [&] (MidiEvent::Type ty, int n, float v) { MidiEvent m; m.type = ty; m.note = n; m.value = v; ev.push_back (m); };
        if (pos == 0) { add (MidiEvent::NoteOn, note, 0.85f); add (MidiEvent::NoteOn, note + 7, 0.75f); }
        if (pos <= on && on < pos + kBlock) { add (MidiEvent::NoteOff, note, 0); add (MidiEvent::NoteOff, note + 7, 0); }
        t.ppqAtStart = pos * t.ppqPerSample();
        s.process (L.data(), R.data(), kBlock, t, ev.data(), (int) ev.size());
        for (int i = 0; i < kBlock; ++i) x.push_back (0.5f * (L[(size_t) i] + R[(size_t) i]));
    }
    Features f;
    double sum = 0, d = 0; int n = 0;
    for (size_t i = 0; i < x.size(); ++i) { if (! std::isfinite (x[i])) f.finite = false; f.peak = std::max (f.peak, std::abs (x[i])); }
    for (int i = 1; i < on; ++i) { sum += (double) x[(size_t) i] * x[(size_t) i]; const double df = x[(size_t) i] - x[(size_t) (i - 1)]; d += df * df; ++n; }
    const double rms = std::sqrt (sum / n);
    f.rmsDb = 20.0 * std::log10 (rms + 1e-12);
    f.bright = sum > 0 ? d / sum : 0;
    // envelope features (10 ms windows)
    std::vector<double> env;
    for (int a = 0; a + 480 <= on; a += 480) { double e = 0; for (int i = a; i < a + 480; ++i) e += (double) x[(size_t) i] * x[(size_t) i]; env.push_back (std::sqrt (e / 480)); }
    double mx = 0; size_t at = 0; for (size_t i = 0; i < env.size(); ++i) if (env[i] > mx) { mx = env[i]; at = i; }
    double loud = 0;
    for (size_t i = 0; i + 10 <= env.size(); ++i) { double e = 0; for (size_t k = i; k < i + 10; ++k) e += env[k] * env[k]; loud = std::max (loud, std::sqrt (e / 10)); }
    f.loudDb = 20.0 * std::log10 (loud + 1e-12);
    f.attack = (double) at / (double) env.size();
    f.sustain = mx > 0 ? env.back() / mx : 0;
    double lt = 0; for (size_t i = (size_t) on; i < x.size(); ++i) lt += (double) x[i] * x[i];
    f.late = std::sqrt (lt / (double) (x.size() - (size_t) on)) / (rms + 1e-12);
    return f;
}

} // namespace audition
