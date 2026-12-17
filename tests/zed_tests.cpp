// BABYAGA — ZED EDIT-page and routing tests (no JUCE).
//   c++ -std=c++17 -O2 -ISource tests/zed_tests.cpp -o zed_tests && ./zed_tests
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
    std::printf ("  %-50s %s %s\n", name.c_str(), ok ? "OK  " : "FAIL", detail.c_str());
}

/** One clean DURMITOR sine voice: filter open, no master env colouring. */
static SynthParams sineVoice()
{
    SynthParams p; p.global.ejchOn = false;
    for (auto& z : p.zed) z.on = false;
    auto& z = p.zed[0];
    z.on = true; z.osc2 = false; z.wave = 0.0f; z.cutoff = 1.0f; z.resonance = 0.0f; z.envAmt = 0.0f; z.keyTrack = 0.0f; z.velCut = 0.0f;
    z.env = { 0.002f, 0.1f, 1.0f, 0.05f }; z.drive = 0.0f; z.spread = 0.0f;
    p.zedMaster.morph = 0.0f; p.zedMaster.spread = 0.0f;
    return p;
}

static std::vector<float> render (SynthParams p, int samples, int note = 57, float vel = 0.9f, bool playing = true)
{
    BabyagaSynth s; s.prepare (SR, BLOCK); s.setParams (p);
    Transport t; t.sampleRate = SR; t.bpm = 120; t.playing = playing;
    std::vector<float> L (BLOCK), R (BLOCK), out;
    for (int pos = 0; pos < samples; pos += BLOCK)
    {
        std::vector<MidiEvent> ev;
        if (pos == 0 && note >= 0) { MidiEvent m; m.type = MidiEvent::NoteOn; m.note = note; m.value = vel; ev.push_back (m); }
        t.ppqAtStart = pos * t.ppqPerSample();
        s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
        out.insert (out.end(), L.begin(), L.end());
    }
    return out;
}

/** Frequency from interpolated positive zero crossings in [a, b). */
static double freq (const std::vector<float>& x, int a, int b)
{
    double first = -1, last = -1; int count = 0;
    for (int i = a + 1; i < b; ++i)
        if (x[(size_t) (i - 1)] <= 0.0f && x[(size_t) i] > 0.0f)
        {
            const double t = (i - 1) + x[(size_t) (i - 1)] / (double) (x[(size_t) (i - 1)] - x[(size_t) i]);
            if (first < 0) first = t;
            last = t;
            ++count;
        }
    return count > 1 ? (count - 1) * SR / (last - first) : 0.0;
}
static double rms (const std::vector<float>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
/** Crude brightness: RMS of the first difference relative to RMS. */
static double bright (const std::vector<float>& v, int a, int b) { double d = 0; for (int i = a + 1; i < b; ++i) { const double x = v[(size_t) i] - v[(size_t) (i - 1)]; d += x * x; } return std::sqrt (d / (b - a)) / (rms (v, a, b) + 1e-12); }
static std::string f2 (double x) { char b[32]; std::snprintf (b, 32, "%.2f", x); return b; }

int main()
{
    std::printf ("ZED EDIT · oscillator tuning\n");
    {
        auto x = render (sineVoice(), 24000);
        const double f = freq (x, 4800, 24000);
        check ("base pitch A3 = 220 Hz", std::abs (f - 220.0) < 0.5, f2 (f));
        auto p = sineVoice(); p.zed[0].o1Oct = 1;
        const double f1 = freq (render (p, 24000), 4800, 24000);
        check ("OSC1 OCTAVE +1 → 440 Hz", std::abs (f1 - 440.0) < 1.0, f2 (f1));
        p = sineVoice(); p.zed[0].o1Fine = 50.0f;
        const double f3 = freq (render (p, 24000), 4800, 24000);
        check ("OSC1 FINE +50 cents → 226.45 Hz", std::abs (f3 - 220.0 * std::pow (2.0, 50.0 / 1200.0)) < 0.5, f2 (f3));
        p = sineVoice(); p.zed[0].osc1 = false; p.zed[0].osc2 = true; p.zed[0].o2Wave = 0.0f; p.zed[0].detune = 7.0f; p.zed[0].o2Oct = -1;
        const double f4 = freq (render (p, 24000), 4800, 24000);
        check ("OSC2 independent: +7 st, OCTAVE −1 → 164.8 Hz", std::abs (f4 - 220.0 * std::pow (2.0, -5.0 / 12.0)) < 0.5, f2 (f4));
        p = sineVoice(); p.zed[0].o1Level = 0.25f;
        const double r = rms (render (p, 24000), 4800, 24000) / rms (x, 4800, 24000);
        check ("OSC1 LEVEL 0.25 → quarter amplitude", std::abs (r - 0.25) < 0.03, f2 (r));
    }

    std::printf ("ZED EDIT · modulation\n");
    {
        auto p = sineVoice(); p.zed[0].lfo[0] = { LfoSquare, 2.0f, false, 4, ModPitch, 0.5f };   // ±3 st square at 2 Hz
        auto x = render (p, 48000);
        const double hi = freq (x, 1000, 11000), lo = freq (x, 13000, 23000);
        const double semis = 12.0 * std::log2 (hi / lo);
        check ("LFO → PITCH (square, amount 0.5 = ±3 st)", std::abs (std::abs (semis) - 6.0) < 0.2, f2 (semis) + " st peak-to-peak");
    }
    {
        // DAW-locked LFO: square on AMP at 1/4 → level changes exactly on the beat (24 000 samples)
        auto p = sineVoice(); p.zed[0].lfo[0] = { LfoSquare, 1.0f, true, 2, ModAmp, 1.0f };
        auto x = render (p, 96000);
        // 1/4 division = one LFO cycle per beat: loud first eighth, silent second eighth
        const double a = rms (x, 1000, 11000), b = rms (x, 13000, 23000), c = rms (x, 25000, 35000);
        check ("LFO synced to 1/4 (square flips on the 1/8 grid)", a > b * 1.6 && c > b * 1.6, f2 (a) + " / " + f2 (b) + " / " + f2 (c));
    }
    {
        auto p = sineVoice(); p.zed[0].wave = 0.67f; p.zed[0].cutoff = 0.35f;   // saw into a closed filter
        p.zed[0].modEnv = { 0.001f, 0.25f, 0.0f, 0.1f }; p.zed[0].modEnvDest = ModCutoff;
        const double off = rms (render (p, 6000), 500, 3000);
        p.zed[0].modEnvAmt = 1.0f;
        auto x = render (p, 48000);
        const double on = rms (x, 500, 3000), late = rms (x, 30000, 40000);
        check ("MOD ENV → CUTOFF opens the filter at note start", on > off * 2.5 && on > late * 1.5,
               "start " + f2 (on / off) + "x louder, decays to " + f2 (late / on));
    }
    {
        auto p = sineVoice(); p.zed[0].velAmp = 1.0f;
        const double loud = rms (render (p, 12000, 57, 1.0f), 2400, 12000), soft = rms (render (p, 12000, 57, 0.25f), 2400, 12000);
        check ("VELOCITY → AMP (full depth)", std::abs (soft / loud - 0.25) < 0.03, f2 (soft / loud));
        p.zed[0].velAmp = 0.0f;
        const double soft0 = rms (render (p, 12000, 57, 0.25f), 2400, 12000);
        check ("VELOCITY → AMP off = constant level", std::abs (soft0 / loud - 1.0) < 0.03, f2 (soft0 / loud));
    }

    std::printf ("ZED routing · serial / parallel\n");
    {
        // DURMITOR → LOVĆEN only: DURMITOR not in the mix, LOVĆEN's own oscillators off → we hear DURMITOR through LOVĆEN's filter
        auto p = sineVoice(); p.zed[0].wave = 0.67f;
        p.zed[1].on = true; p.zed[1].osc1 = p.zed[1].osc2 = false; p.zed[1].cutoff = 0.45f; p.zed[1].resonance = 0.3f;
        p.zedMaster.morph = 1.0f; p.zedMaster.spread = 1.0f;
        p.zedRouting.out[0] = false; p.zedRouting.link[0][1] = 1.0f;
        auto serial = render (p, 24000);
        p.zedRouting.link[0][1] = 0.0f;
        auto none = render (p, 24000);
        auto direct = sineVoice(); direct.zed[0].wave = 0.67f;
        auto dry = render (direct, 24000);
        check ("serial D→L carries the signal", rms (serial, 4800, 24000) > 0.01 && rms (none, 4800, 24000) < 1e-4,
               f2 (rms (serial, 4800, 24000)) + " vs " + f2 (rms (none, 4800, 24000)));
        check ("serial path is filtered by LOVĆEN (darker)", bright (serial, 4800, 24000) < bright (dry, 4800, 24000) * 0.8,
               f2 (bright (serial, 4800, 24000)) + " vs dry " + f2 (bright (dry, 4800, 24000)));
    }
    {
        // cycle D→L→D: backward link L→D must be dropped, D→L kept
        BabyagaSynth s; s.prepare (SR, BLOCK);
        SynthParams p; p.global.ejchOn = false;
        p.zedRouting.link[0][1] = 0.8f; p.zedRouting.link[1][0] = 0.8f;
        s.setParams (p);
        const int active = s.getZed().activeLinks.load(), dropped = s.getZed().droppedLinks.load();
        check ("cycle D↔L: L→D dropped, D→L kept", (active & (1 << 1)) && (dropped & (1 << 3)) && ! (active & (1 << 3)),
               "active " + std::to_string (active) + " dropped " + std::to_string (dropped));
        auto x = render (p, 48000);
        bool fin = true; float pk = 0; for (float v : x) { fin &= std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        check ("cycle D↔L renders finite and bounded", fin && pk <= 1.0f, "peak " + f2 (pk));
    }
    {
        // every link at 1.0 + all outputs: stress
        SynthParams p; p.global.ejchOn = false;
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) p.zedRouting.link[a][b] = a == b ? 0.0f : 1.0f;
        for (auto& zz : p.zed) zz.resonance = 1.0f;
        auto x = render (p, 96000);
        bool fin = true; float pk = 0; for (float v : x) { fin &= std::isfinite (v); pk = std::max (pk, std::abs (v)); }
        check ("all six links at 1.0, resonance 1.0: safe", fin && pk <= 1.0f, "peak " + f2 (pk));
    }

    std::printf ("\n%s — %d failure(s)\n", failures ? "ZED TESTS FAILED" : "ALL ZED TESTS PASSED", failures);
    return failures ? 1 : 0;
}
