// BABYAGA — Matrix Looper tests (no JUCE).
//   c++ -std=c++17 -O2 -ISource tests/looper_tests.cpp -o looper_tests && ./looper_tests
#include "dsp/BabyagaSynth.h"
#include "dsp/Randomizer.h"
#include <cstdio>
#include <functional>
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

/** Simple EJCH patch: EM 1 transformer hum, short release. */
static SynthParams basePatch()
{
    SynthParams p; p.global.zedOn = false;
    for (auto& m : p.em) m.on = false;
    p.em[0].on = true; p.em[0].model = TransformerHum; p.ejch.morph = 0; p.ejch.spread = 0;
    p.ejch.env = { 0.005f, 0.1f, 1.0f, 0.01f };
    p.looper.on = true; p.looper.sync = true; p.looper.length = 1;   // 1 bar = 96 000 samples at 120 BPM
    p.looper.source = 0; p.looper.volume = 1.0f; p.looper.feedback = 1.0f;
    return p;
}

struct Rig
{
    BabyagaSynth s; Transport t; std::vector<float> L, R; int pos = 0; bool playing = true;
    std::vector<float> outL;
    Rig() { s.prepare (SR, BLOCK); t.sampleRate = SR; t.bpm = 120; L.resize (BLOCK); R.resize (BLOCK); }
    /** Render `samples`, calling `edit` before each block (sample position, params&) and `notes` for events. */
    void run (SynthParams& p, int samples, std::function<void (int, SynthParams&, std::vector<MidiEvent>&)> edit = {})
    {
        for (int done = 0; done < samples; done += BLOCK)
        {
            std::vector<MidiEvent> ev;
            if (edit) edit (pos, p, ev);
            s.setParams (p);
            t.playing = playing; t.ppqAtStart = pos * t.ppqPerSample();
            s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
            for (int i = 0; i < BLOCK; ++i) outL.push_back (L[(size_t) i]);
            pos += BLOCK;
        }
    }
};

static MidiEvent note (bool on, int n) { MidiEvent m; m.type = on ? MidiEvent::NoteOn : MidiEvent::NoteOff; m.note = n; m.value = 0.9f; return m; }

static double rms (const std::vector<float>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / std::max (1, b - a)); }
static double corr (const std::vector<float>& v, int a, int b, int len)
{
    double sab = 0, saa = 0, sbb = 0;
    for (int i = 0; i < len; ++i) { const double x = v[(size_t) (a + i)], y = v[(size_t) (b + i)]; sab += x * y; saa += x * x; sbb += y * y; }
    return sab / std::sqrt (saa * sbb + 1e-30);
}

int main()
{
    const int bar = 96000;

    std::printf ("Matrix Looper · tempo-synced\n");
    {
        // bar 1: hold a note while REC+PLAY; bar 2: note released, REC off → the loop must replay bar 1
        Rig r; auto p = basePatch();
        r.run (p, bar * 3, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == bar - BLOCK * 8) ev.push_back (note (false, 45));
            if (pos == bar) q.looper.rec = false;
        });
        const double dryBar1 = rms (r.outL, 2000, bar - 4000), loopBar2 = rms (r.outL, bar + 2000, 2 * bar - 4000);
        check ("loop replays the recorded bar", loopBar2 > dryBar1 * 0.5, "bar1 " + std::to_string (dryBar1) + "  bar2 " + std::to_string (loopBar2));
        const double c = corr (r.outL, 4000, bar + 4000, bar - 12000);
        check ("replay is phase-locked to the bar (correlation)", c > 0.95, std::to_string (c));
        check ("bar 3 identical to bar 2 (feedback 1, no input)", corr (r.outL, bar + 4000, 2 * bar + 4000, bar - 12000) > 0.99);
        check ("loop length = 1 bar at 120 BPM", r.s.getLooper().loopLengthSamples() == bar, std::to_string (r.s.getLooper().loopLengthSamples()));
    }
    {
        // feedback 0.5: overdub passes with no input → each pass about half as loud
        Rig r; auto p = basePatch(); p.looper.feedback = 0.5f;
        r.run (p, bar * 4, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == bar - BLOCK * 8) ev.push_back (note (false, 45));
        });
        const double p2 = rms (r.outL, bar + 4000, 2 * bar - 4000), p3 = rms (r.outL, 2 * bar + 4000, 3 * bar - 4000);
        check ("FEEDBACK 0.5: each overdub pass ≈ half level", p3 / p2 > 0.35 && p3 / p2 < 0.62, "ratio " + std::to_string (p3 / p2));
    }
    {
        // RESOLUTION 1 BAR: REC pressed mid-bar starts at the next bar line
        Rig r; auto p = basePatch(); p.looper.resolution = 4;
        int stateBefore = -1, stateAfter = -1;
        r.run (p, bar + bar / 2, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) ev.push_back (note (true, 45));
            if (pos == 188 * BLOCK) q.looper.rec = true;          // mid-bar
            if (pos == bar - BLOCK * 2) stateBefore = r.s.getLooper().state.load();
            if (pos == bar + BLOCK * 2) stateAfter = r.s.getLooper().state.load();
        });
        check ("RESOLUTION 1 BAR quantises punch-in", stateBefore == 0 && (stateAfter == 3 || stateAfter == 4), std::to_string (stateBefore) + " → " + std::to_string (stateAfter));
    }

    std::printf ("Matrix Looper · free (first take defines length)\n");
    {
        Rig r; auto p = basePatch(); p.looper.sync = false; r.playing = false;
        r.run (p, 120000, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == 72192) q.looper.rec = false;
        });
        const int len = r.s.getLooper().loopLengthSamples();
        check ("first take length (no grid)", std::abs (len - 72192) <= 1, std::to_string (len));
    }
    {
        Rig r; auto p = basePatch(); p.looper.sync = false; p.looper.resolution = 3; r.playing = false;   // 1/4 grid = 24 000
        r.run (p, 90000, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == 66560) q.looper.rec = false;     // ≈ 2.77 beats
        });
        const int len = r.s.getLooper().loopLengthSamples();
        check ("first take rounded to RESOLUTION grid (1/4)", len % 24000 == 0 && len >= 48000 && len <= 96000, std::to_string (len));
    }

    std::printf ("Matrix Looper · clear, source, safety\n");
    {
        Rig r; auto p = basePatch();
        r.run (p, bar * 3, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == bar - BLOCK * 8) ev.push_back (note (false, 45));
            if (pos == bar) q.looper.rec = false;
            if (pos == 2 * bar) q.looper.clear = true;
            if (pos == 2 * bar + BLOCK * 4) q.looper.clear = false;
        });
        check ("CLEAR empties the loop", r.s.getLooper().state.load() == 0 && ! r.s.getLooper().content()
               && rms (r.outL, 2 * bar + 20000, 3 * bar) < 1e-4, "rms " + std::to_string (rms (r.outL, 2 * bar + 20000, 3 * bar)));
    }
    {
        Rig r; auto p = basePatch(); p.looper.source = 2;   // TEXTURE only; texture is off → nothing to record
        r.run (p, bar * 2, [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { ev.push_back (note (true, 45)); q.looper.rec = true; q.looper.play = true; }
            if (pos == bar - BLOCK * 8) ev.push_back (note (false, 45));
            if (pos == bar) q.looper.rec = false;
        });
        check ("SOURCE select: only the chosen sources are recorded", rms (r.outL, bar + 4000, 2 * bar) < 1e-3, "rms " + std::to_string (rms (r.outL, bar + 4000, 2 * bar)));
    }
    {
        Rig r; SynthParams p; Randomizer rz (99); rz.all (p);
        p.looper = basePatch().looper; p.looper.feedback = 1.0f; p.looper.length = 0;
        r.run (p, (int) (SR * 10), [&] (int pos, SynthParams& q, std::vector<MidiEvent>& ev)
        {
            if (pos == 0) { for (int n : { 36, 48, 55, 60, 64, 67 }) ev.push_back (note (true, n)); q.looper.rec = true; q.looper.play = true; }
        });
        float pk = 0; bool fin = true; for (float x : r.outL) { pk = std::max (pk, std::abs (x)); fin &= std::isfinite (x); }
        check ("10 s overdub at FEEDBACK 1 stays bounded", fin && pk <= 1.0f, "peak " + std::to_string (pk));
    }

    std::printf ("\n%s — %d failure(s)\n", failures ? "LOOPER TESTS FAILED" : "ALL LOOPER TESTS PASSED", failures);
    return failures ? 1 : 0;
}
