// BABYAGA — Patch Matrix, MPE and Split tests (no JUCE).
//   c++ -std=c++17 -O2 -ISource tests/patch_tests.cpp -o patch_tests && ./patch_tests
#include "dsp/BabyagaSynth.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace bby;
static constexpr double SR = 48000.0;
static constexpr int BLOCK = 256;
static int failures = 0;

static void check (const std::string& name, bool ok, const std::string& detail = {})
{
    if (! ok) ++failures;
    std::printf ("  %-56s %s %s\n", name.c_str(), ok ? "OK  " : "FAIL", detail.c_str());
}

struct Ev { int at; MidiEvent::Type type; int note; float value; int channel = 1; };

static std::vector<float> run (const SynthParams& p, int samples, std::vector<Ev> evs, std::vector<float>* right = nullptr)
{
    BabyagaSynth s; s.prepare (SR, BLOCK); s.setParams (p);
    Transport t; t.sampleRate = SR; t.bpm = 120; t.playing = true;
    std::vector<float> L (BLOCK), R (BLOCK), out;
    for (int pos = 0; pos < samples; pos += BLOCK)
    {
        std::vector<MidiEvent> ev;
        for (auto& e : evs)
            if (e.at >= pos && e.at < pos + BLOCK)
            { MidiEvent m; m.type = e.type; m.note = e.note; m.value = e.value; m.channel = e.channel; m.sampleOffset = e.at - pos; ev.push_back (m); }
        t.ppqAtStart = pos * t.ppqPerSample();
        s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
        out.insert (out.end(), L.begin(), L.end());
        if (right) right->insert (right->end(), R.begin(), R.end());
    }
    return out;
}

static double rms (const std::vector<float>& x, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / std::max (1, b - a));
}
static float peak (const std::vector<float>& x) { float p = 0; for (float v : x) p = std::max (p, std::abs (v)); return p; }
static bool finite (const std::vector<float>& x) { for (float v : x) if (! std::isfinite (v)) return false; return true; }
/** Energy above ~3 kHz relative to total (first-difference filter). */
static double brightness (const std::vector<float>& x, int a, int b)
{
    double d = 0, t = 0;
    for (int i = a + 1; i < b; ++i) { const double df = x[(size_t) i] - x[(size_t) (i - 1)]; d += df * df; t += (double) x[(size_t) i] * x[(size_t) i]; }
    return t > 0 ? d / t : 0;
}
static double freq (const std::vector<float>& x, int a, int b)
{
    double first = -1, last = -1; int count = 0;
    for (int i = a + 1; i < b; ++i)
        if (x[(size_t) (i - 1)] <= 0.0f && x[(size_t) i] > 0.0f)
        {
            const double t = (i - 1) + x[(size_t) (i - 1)] / (double) (x[(size_t) (i - 1)] - x[(size_t) i]);
            if (first < 0) first = t;
            last = t; ++count;
        }
    return count > 1 ? (count - 1) * SR / (last - first) : 0.0;
}

/** EJCH: only EM 1 (noise-rich CRT flyback), ZED modules present but voiceless (osc off). */
static SynthParams ejchSource()
{
    SynthParams p;
    for (int i = 1; i < 6; ++i) p.em[(size_t) i].on = false;
    p.em[0].on = true; p.em[0].model = 0; p.em[0].level = 0.8f;
    p.ejch.morph = 0.0f; p.ejch.spread = 1.0f;
    for (auto& z : p.zed) { z.osc1 = z.osc2 = false; z.noise = 0.0f; }
    return p;
}

/** DURMITOR clean sine only (no EJCH). */
static SynthParams sineVoice()
{
    SynthParams p; p.global.ejchOn = false;
    for (auto& z : p.zed) z.on = false;
    auto& z = p.zed[0];
    z.on = true; z.osc2 = false; z.wave = 0.0f; z.cutoff = 1.0f; z.resonance = 0.0f; z.envAmt = 0.0f; z.keyTrack = 0.0f; z.velCut = 0.0f;
    z.env = { 0.002f, 0.1f, 1.0f, 0.05f }; z.drive = 0.0f; z.spread = 0.0f;
    p.zedMaster.morph = 0.0f; p.zedMaster.spread = 0.0f;
    p.mpe.pressure.dest = MpeOff; p.mpe.slide.dest = MpeOff;
    return p;
}

int main()
{
    const int N = (int) SR;   // 1 s
    std::printf ("\nPatch Matrix\n");
    {
        auto p = ejchSource();
        const auto ref = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        check ("default: EJCH source reaches the output", rms (ref, 4800, N) > 1e-3, "rms " + std::to_string (rms (ref, 4800, N)));
        p.patch.send[PsEm1][PdOut] = 0.0f;
        const auto off = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        check ("EM1 → OUT = 0 silences it", rms (off, 4800, N) < 1e-5, "rms " + std::to_string (rms (off, 4800, N)));

        // EM1 → DURMITOR filter input, dark vs bright cutoff
        p.patch.send[PsEm1][PdZed1] = 1.0f;
        p.zed[0].cutoff = 0.95f; p.zed[0].resonance = 0.0f;
        const auto bright = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        p.zed[0].cutoff = 0.35f;
        const auto dark = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        check ("EM1 → DURMITOR: audible through the ZED filter", rms (bright, 4800, N) > 1e-3, "rms " + std::to_string (rms (bright, 4800, N)));
        check ("  … and the filter cutoff shapes it", brightness (dark, 4800, N) < brightness (bright, 4800, N) * 0.5,
               std::to_string (brightness (dark, 4800, N)) + " vs " + std::to_string (brightness (bright, 4800, N)));
        auto q = p; q.zed[0].on = false;
        const auto zoff = run (q, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        check ("  … silent when DURMITOR is switched off", rms (zoff, 4800, N) < 1e-5);
    }
    {
        auto p = ejchSource();
        p.patch.send[PsEm1][PdOut] = 0.0f;
        p.patch.send[PsEm1][PdField] = 1.0f;
        for (int t = 0; t < FieldTypeCount; ++t)
        {
            p.patch.fieldType = t; p.patch.fieldRes = 0.9f;
            const auto f = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
            const char* nm[] { "LP", "BP", "HP", "COMB" };
            check (std::string ("FIELD ") + nm[t] + ": audible, finite, bounded", rms (f, 4800, N) > 1e-4 && finite (f) && peak (f) <= 0.9f,
                   "rms " + std::to_string (rms (f, 4800, N)) + " peak " + std::to_string (peak (f)));
        }
    }
    {
        // ring modulation EM1 → EM2: EM2 alone vs EM2 ring-modulated by EM1 (EM1 inaudible)
        SynthParams p = ejchSource();
        p.em[1].on = true; p.em[1].model = 2; p.em[1].level = 0.8f;
        p.em[0].level = 0.0f;           // carrier not heard, still computed as ring source
        p.ejch.morph = 0.0f; p.ejch.spread = 1.0f;
        p.em[0].level = 0.0001f;
        const auto plain = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        p.patch.ring[0][1] = 1.0f;
        const auto ring = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        double diff = 0; for (int i = 4800; i < N; ++i) diff += std::abs (plain[(size_t) i] - ring[(size_t) i]);
        check ("ring EM1 → EM2 changes EM2", diff / (N - 4800) > 1e-3, "mean |Δ| " + std::to_string (diff / (N - 4800)));
        p.patch.ring[1][0] = 1.0f; p.patch.ring[0][1] = 0.0f;   // backward link must be ignored (cycle-free)
        const auto back = run (p, N, { { 0, MidiEvent::NoteOn, 48, 0.9f } });
        double d2 = 0; for (int i = 4800; i < N; ++i) d2 += std::abs (plain[(size_t) i] - back[(size_t) i]);
        check ("backward ring EM2 → EM1 is invalid (ignored)", d2 / (N - 4800) < 1e-6);
    }
    {
        // DURMITOR → LOOPER: record one bar, release, playback continues
        auto p = sineVoice();
        p.looper.on = true; p.looper.rec = true; p.looper.play = true; p.looper.sync = true; p.looper.length = 1; p.looper.feedback = 0.0f;
        p.patch.send[PsZed1][PdLoop] = 1.0f;
        p.looper.source = 3;   // HYBRID only (off) → only the ZED send is recorded
        p.global.ejchOn = true; for (auto& m : p.em) m.on = false;
        BabyagaSynth s; s.prepare (SR, BLOCK); s.setParams (p);
        Transport t; t.sampleRate = SR; t.bpm = 120; t.playing = true;
        std::vector<float> L (BLOCK), R (BLOCK), out;
        const int bar = (int) (SR * 2.0);
        for (int pos = 0; pos < bar * 3; pos += BLOCK)
        {
            std::vector<MidiEvent> ev;
            if (pos == 0) { MidiEvent m; m.type = MidiEvent::NoteOn; m.note = 69; m.value = 0.9f; ev.push_back (m); }
            if (pos == bar / 2) { MidiEvent m; m.type = MidiEvent::NoteOff; m.note = 69; ev.push_back (m); }
            if (pos >= bar && p.looper.rec) { p.looper.rec = false; s.setParams (p); }
            t.ppqAtStart = pos * t.ppqPerSample();
            s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
            out.insert (out.end(), L.begin(), L.end());
        }
        const double played = rms (out, bar + 4800, bar + bar / 2 - 4800);
        check ("DURMITOR → LOOP: the note comes back on the next pass", played > 1e-3, "rms " + std::to_string (played));
    }
    {
        // stress: every cell at 1.0, all rings, FIELD comb at max resonance, every module loud
        SynthParams p;
        for (auto& m : p.em) { m.on = true; m.level = 1.0f; }
        p.texture.on = true; p.hybrid.on = true;
        for (int s = 0; s < kPatchSources; ++s) for (int d = 0; d < kPatchDests; ++d) p.patch.send[s][d] = 1.0f;
        for (int a = 0; a < 6; ++a) for (int b = 0; b < 6; ++b) p.patch.ring[a][b] = 1.0f;
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) p.zedRouting.link[a][b] = 1.0f;
        p.patch.fieldType = FieldComb; p.patch.fieldRes = 1.0f; p.patch.fieldLevel = 1.0f;
        p.looper.on = true; p.looper.rec = true; p.looper.play = true; p.looper.feedback = 1.0f;
        for (auto& z : p.zed) { z.resonance = 1.0f; z.volume = 1.0f; }
        std::vector<Ev> evs; for (int k = 0; k < 8; ++k) evs.push_back ({ k * 300, MidiEvent::NoteOn, 36 + k * 5, 1.0f });
        const auto x = run (p, (int) SR * 4, evs);
        check ("stress: all cells/rings/links at 1.0 → finite, ≤ −1 dBFS", finite (x) && peak (x) <= 0.9f, "peak " + std::to_string (peak (x)));
    }

    std::printf ("\nMPE\n");
    {
        auto p = sineVoice();
        p.mpe.on = true; p.mpe.zone = 0; p.mpe.members = 15; p.mpe.bendRange = 48.0f;
        const float f0 = 440.0f;
        // note on member ch 2; bend on ch 3 (another note's channel) must not touch it
        auto a = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 10, MidiEvent::PitchBend, 0, 12.0f / 48.0f, 3 } });
        const double fa = freq (a, 12000, N);
        check ("per-note bend on another channel leaves the note alone", std::abs (fa - f0) < 1.0, std::to_string (fa) + " Hz");
        auto b = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 10, MidiEvent::PitchBend, 0, 12.0f / 48.0f, 2 } });
        const double fb = freq (b, 12000, N);
        check ("per-note bend on its own channel: +12 st (48 st range)", std::abs (fb - 880.0) < 2.0, std::to_string (fb) + " Hz");
        auto c = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 10, MidiEvent::PitchBend, 0, 1.0f, 1 } });
        const double fc = freq (c, 12000, N);
        check ("master-channel bend is global (±2 st)", std::abs (fc - 493.88) < 2.0, std::to_string (fc) + " Hz");
        p.mpe.on = false;
        auto d = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 10, MidiEvent::PitchBend, 0, 1.0f, 3 } });
        check ("MPE off: any channel's bend is global", std::abs (freq (d, 12000, N) - 493.88) < 2.0, std::to_string (freq (d, 12000, N)) + " Hz");
    }
    {
        auto p = sineVoice();
        p.mpe.on = true; p.mpe.pressure = { MpeAmp, 1.0f, 0.0f };
        auto none = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 } });
        auto full = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 5, MidiEvent::ChannelPressure, 0, 1.0f, 2 } });
        auto other = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 2 }, { 5, MidiEvent::ChannelPressure, 0, 1.0f, 3 } });
        check ("pressure → AMP: no pressure = silent", rms (none, 12000, N) < 1e-4, "rms " + std::to_string (rms (none, 12000, N)));
        check ("pressure → AMP: own channel pressure = full level", rms (full, 12000, N) > 0.05, "rms " + std::to_string (rms (full, 12000, N)));
        check ("pressure on another member channel does nothing", rms (other, 12000, N) < 1e-4);
        p.mpe.on = false;
        auto poly = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 1 }, { 5, MidiEvent::PolyPressure, 69, 1.0f, 1 } });
        check ("polyphonic aftertouch drives the note (MPE off)", rms (poly, 12000, N) > 0.05);
        p.mpe.pressure = { MpeCutoff, 1.0f, 0.0f };
        p.zed[0].wave = 1.0f; p.zed[0].cutoff = 0.3f;
        auto dark = run (p, N, { { 0, MidiEvent::NoteOn, 45, 0.9f } });
        auto open = run (p, N, { { 0, MidiEvent::NoteOn, 45, 0.9f }, { 5, MidiEvent::ChannelPressure, 0, 1.0f } });
        check ("pressure → CUTOFF opens the filter", brightness (open, 12000, N) > brightness (dark, 12000, N) * 2.0,
               std::to_string (brightness (dark, 12000, N)) + " → " + std::to_string (brightness (open, 12000, N)));
        p.mpe.slide = { MpePitch, 1.0f, 0.0f }; p.mpe.pressure.dest = MpeOff;
        p.zed[0].wave = 0.0f; p.zed[0].cutoff = 1.0f;
        auto sl = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f }, { 5, MidiEvent::Controller, 74, 1.0f } });
        check ("slide (CC74) → PITCH: +12 st", std::abs (freq (sl, 12000, N) - 880.0) < 2.0, std::to_string (freq (sl, 12000, N)) + " Hz");
    }

    std::printf ("\nSplit\n");
    {
        SynthParams p; for (auto& m : p.em) m.on = false; p.em[0].on = true;
        for (auto& z : p.zed) z.on = true;
        p.split.on = true;
        p.split.zone[0].lo = 60; p.split.zone[0].hi = 127;   // EJCH upper
        p.split.zone[1].lo = 0;  p.split.zone[1].hi = 59;    // DURMITOR lower
        p.split.zone[2].on = false; p.split.zone[3].on = false;
        BabyagaSynth s; s.prepare (SR, BLOCK); s.setParams (p);
        Transport t; t.sampleRate = SR; t.playing = true;
        std::vector<float> L (BLOCK), R (BLOCK);
        MidiEvent lo; lo.type = MidiEvent::NoteOn; lo.note = 48; lo.value = 0.8f;
        s.process (L.data(), R.data(), BLOCK, t, &lo, 1);
        check ("low key starts only DURMITOR", s.activeVoices() == 1, std::to_string (s.activeVoices()) + " voice(s)");
        MidiEvent hi = lo; hi.note = 72;
        s.process (L.data(), R.data(), BLOCK, t, &hi, 1);
        check ("high key adds only EJCH", s.activeVoices() == 2, std::to_string (s.activeVoices()) + " voice(s)");
        // layering: overlap DURMITOR into the upper range
        p.split.zone[1].hi = 127; s.setParams (p);
        MidiEvent h2 = lo; h2.note = 76;
        s.process (L.data(), R.data(), BLOCK, t, &h2, 1);
        check ("overlapping ranges layer (EJCH + DURMITOR)", s.activeVoices() == 4, std::to_string (s.activeVoices()) + " voice(s)");
        // change transpose while notes are held, then release: nothing must hang
        p.split.zone[1].transpose = 7; s.setParams (p);
        for (int k : { 48, 72, 76 }) { MidiEvent off; off.type = MidiEvent::NoteOff; off.note = k; s.process (L.data(), R.data(), BLOCK, t, &off, 1); }
        for (int i = 0; i < 400; ++i) s.process (L.data(), R.data(), BLOCK, t, nullptr, 0);
        check ("transpose changed while held → all notes released", s.activeVoices() == 0, std::to_string (s.activeVoices()) + " voice(s)");
    }
    {
        auto p = sineVoice(); p.split.on = true;
        p.split.zone[1].transpose = 12;
        auto x = run (p, N, { { 0, MidiEvent::NoteOn, 57, 0.9f } });
        check ("transpose +12 on DURMITOR zone", std::abs (freq (x, 12000, N) - 440.0) < 1.0, std::to_string (freq (x, 12000, N)) + " Hz");
        p.split.zone[1].transpose = 0; p.split.zone[1].octave = -1;
        auto o = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f } });
        check ("octave −1", std::abs (freq (o, 12000, N) - 220.0) < 1.0, std::to_string (freq (o, 12000, N)) + " Hz");
        p.split.zone[1].octave = 0; p.split.zone[1].velLo = 100;
        auto v = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.5f } });
        check ("velocity below the zone range is ignored", rms (v, 4800, N) < 1e-5);
        p.split.zone[1].velLo = 1; p.split.zone[1].channel = 5;
        auto c = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 1 } });
        auto c5 = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f, 5 } });
        check ("zone MIDI channel filter", rms (c, 4800, N) < 1e-5 && rms (c5, 4800, N) > 0.05);
        p.split.zone[1].channel = 0; p.split.zone[1].volume = 0.5f;
        auto half = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f } });
        p.split.zone[1].volume = 1.0f;
        auto full = run (p, N, { { 0, MidiEvent::NoteOn, 69, 0.9f } });
        const double ratio = rms (half, 12000, N) / rms (full, 12000, N);
        check ("zone volume 0.5 → −6 dB", std::abs (ratio - 0.5) < 0.03, "ratio " + std::to_string (ratio));
    }

    std::printf (failures == 0 ? "\nALL PATCH/MPE/SPLIT TESTS PASSED — 0 failure(s)\n" : "\n%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
