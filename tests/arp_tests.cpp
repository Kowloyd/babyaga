// BABYAGA — arpeggiator tests (no JUCE).
//   c++ -std=c++17 -O2 -ISource tests/arp_tests.cpp -o arp_tests && ./arp_tests
#include "dsp/BabyagaSynth.h"
#include <cstdio>
#include <string>
#include <vector>

using namespace bby;
static constexpr double SR = 48000.0;
static int failures = 0;

struct Ev { int sample; bool on; int note; };

static void check (const std::string& name, bool ok, const std::string& detail = {})
{
    if (! ok) ++failures;
    std::printf ("  %-46s %s %s\n", name.c_str(), ok ? "OK  " : "FAIL", detail.c_str());
}

/** Drive an arp for `samples`; `script` lets the test press/release keys at given samples. */
template <typename Script>
static std::vector<Ev> run (ArpParams p, int samples, bool playing, Script script, double bpm = 120.0, double ppqStart = 0.0)
{
    Arpeggiator a; a.prepare (SR); a.setParams (p);
    std::vector<Ev> out;
    for (int i = 0; i < samples; ++i)
    {
        script (a, i);
        const double q = ppqStart + i * bpm / (60.0 * SR);
        a.tick (q, playing, bpm, [&] (bool on, int note, float) { out.push_back ({ i, on, note }); });
    }
    return out;
}

static std::vector<int> onNotes (const std::vector<Ev>& e, size_t max = 99)
{
    std::vector<int> v; for (auto& x : e) if (x.on && v.size() < max) v.push_back (x.note); return v;
}
static std::vector<int> onTimes (const std::vector<Ev>& e, size_t max = 99)
{
    std::vector<int> v; for (auto& x : e) if (x.on && v.size() < max) v.push_back (x.sample); return v;
}
static std::string str (const std::vector<int>& v) { std::string s; for (int x : v) s += std::to_string (x) + " "; return s; }

int main()
{
    const int step = 6000;   // 1/16 at 120 BPM, 48 kHz
    auto chordCEG = [] (Arpeggiator& a, int i) { if (i == 0) { a.noteOn (60, 0.9f); a.noteOn (64, 0.9f); a.noteOn (67, 0.9f); } };

    std::printf ("Arpeggiator · directions\n");
    {
        ArpParams p; p.on = true; p.mode = ArpUp;
        auto e = run (p, step * 6 + 10, true, chordCEG);
        check ("UP  C-E-G", onNotes (e) == std::vector<int> { 60, 64, 67, 60, 64, 67, 60 }, str (onNotes (e)));
        check ("UP  grid: steps every 6000 samples", onTimes (e, 4) == std::vector<int> { 0, 6000, 12000, 18000 }, str (onTimes (e, 4)));
        int firstOff = -1; for (auto& x : e) if (! x.on) { firstOff = x.sample; break; }
        check ("gate 50 % → note-off at 3000", firstOff == 3000, std::to_string (firstOff));
    }
    {
        ArpParams p; p.on = true; p.mode = ArpDown;
        auto e = run (p, step * 4 + 10, true, chordCEG);
        check ("DOWN", onNotes (e) == std::vector<int> { 67, 64, 60, 67, 64 }, str (onNotes (e)));
    }
    {
        ArpParams p; p.on = true; p.mode = ArpUpDown; p.octaves = 2;
        auto e = run (p, step * 12 + 10, true, chordCEG);
        check ("UP/DOWN · 2 octaves, ends not repeated",
               onNotes (e) == std::vector<int> { 60, 64, 67, 72, 76, 79, 76, 72, 67, 64, 60, 64, 67 }, str (onNotes (e)));
    }
    {
        ArpParams p; p.on = true; p.mode = ArpChord; p.octaves = 2;
        auto e = run (p, step * 2 + 10, true, chordCEG);
        check ("CHORD · octave alternation", onNotes (e) == std::vector<int> { 60, 64, 67, 72, 76, 79, 60, 64, 67 }, str (onNotes (e)));
    }
    {
        ArpParams p; p.on = true; p.mode = ArpRandom; p.octaves = 3;
        auto e = run (p, step * 200, true, chordCEG);
        bool inSet = true; int distinct = 0; bool seen[128] {};
        for (int n : onNotes (e, 1000)) { inSet &= (n % 12 == 0 || n % 12 == 4 || n % 12 == 7) && n >= 60 && n <= 91; if (! seen[n]) { seen[n] = true; ++distinct; } }
        check ("RANDOM · stays in chord × octaves, covers it", inSet && distinct == 9, std::to_string (distinct) + " distinct");
    }

    std::printf ("Arpeggiator · timing\n");
    {
        ArpParams p; p.on = true; p.swing = 0.5f;
        auto e = run (p, step * 4 + 10, true, chordCEG);
        check ("SWING 0.5 delays off-beat by 1/4 step", onTimes (e, 4) == std::vector<int> { 0, 7500, 12000, 19500 }, str (onTimes (e, 4)));
    }
    {
        ArpParams p; p.on = true;
        auto late = [] (Arpeggiator& a, int i) { if (i == 2000) a.noteOn (60, 0.9f); };
        auto e = run (p, step * 2 + 10, true, late);
        check ("DAW-locked: key mid-step waits for grid", ! onTimes (e).empty() && onTimes (e)[0] == 6000, str (onTimes (e)));
        auto justLate = [] (Arpeggiator& a, int i) { if (i == 300) a.noteOn (60, 0.9f); };
        e = run (p, step + 10, true, justLate);
        check ("DAW-locked: slightly late key still on the beat", ! onTimes (e).empty() && onTimes (e)[0] == 300, str (onTimes (e)));
    }
    {
        ArpParams p; p.on = true; p.sync = false; p.rate = 8.0f;
        auto key = [] (Arpeggiator& a, int i) { if (i == 1234) a.noteOn (60, 0.9f); };
        auto e = run (p, 1234 + step * 2 + 10, false, key);
        check ("free rate 8 Hz: first step immediate, then 6000",
               onTimes (e) == std::vector<int> { 1234, 1234 + 6000, 1234 + 12000 }, str (onTimes (e)));
    }
    {
        ArpParams p; p.on = true; p.division = 4;   // 1/8 at 140 BPM, stopped transport → host tempo
        auto e = run (p, 30000, false, chordCEG, 140.0);
        const int expect = (int) (0.5 * 60.0 / 140.0 * SR);
        const auto t = onTimes (e, 2);
        check ("synced but stopped: runs at host tempo", t.size() == 2 && std::abs (t[1] - expect) <= 1, str (t) + "exp " + std::to_string (expect));
    }

    std::printf ("Arpeggiator · HOLD / LATCH\n");
    {
        ArpParams p; p.on = true; p.latch = true;
        auto script = [] (Arpeggiator& a, int i)
        {
            if (i == 0) { a.noteOn (60, 1); a.noteOn (64, 1); }
            if (i == 1000) { a.noteOff (60); a.noteOff (64); }                 // released → keeps going
            if (i == 6000 * 4 + 1500) a.noteOn (70, 1);                        // new key after full release replaces
        };
        auto e = run (p, step * 7, true, script);
        check ("LATCH keeps pattern, next key replaces", onNotes (e) == std::vector<int> { 60, 64, 60, 64, 60, 70, 70 }, str (onNotes (e)));
    }
    {
        ArpParams p; p.on = true; p.hold = true;
        Arpeggiator a; a.prepare (SR); a.setParams (p);
        std::vector<Ev> e;
        auto tick = [&] (int i) { a.tick (i * 120.0 / (60.0 * SR), true, 120.0, [&] (bool on, int n, float) { e.push_back ({ i, on, n }); }); };
        a.noteOn (60, 1); for (int i = 0; i < 100; ++i) tick (i);
        a.noteOff (60); a.noteOn (67, 1); for (int i = 100; i < 200; ++i) tick (i);
        const bool accumulated = a.heldCount() == 2;
        p.hold = false; a.setParams (p); tick (200);                            // HOLD off: only physically held 67 remains
        check ("HOLD accumulates, release drops unheld", accumulated && a.heldCount() == 1, std::to_string (a.heldCount()));
    }
    {
        ArpParams p; p.on = true;
        auto script = [] (Arpeggiator& a, int i) { if (i == 0) a.noteOn (60, 1); if (i == 7000) a.noteOff (60); };
        auto e = run (p, step * 3, true, script);
        int ons = 0, offs = 0; for (auto& x : e) (x.on ? ons : offs)++;
        check ("release stops pattern, every on has an off", ons == 2 && offs == 2, std::to_string (ons) + "/" + std::to_string (offs));
    }

    std::printf ("Synth integration\n");
    {
        BabyagaSynth s; s.prepare (SR, 512);
        SynthParams p;
        for (auto& m : p.em) m.on = false;
        p.em[0].on = true; p.texture.on = true; p.texture.gen = { 0.8f, 0, 0, 0, 0, 0 };
        p.ejchArp.on = true; p.ejchArp.midiOut = true; p.ejchArpTarget = 1;   // EM modules arpeggiated, texture played directly
        p.zedArp[1].on = true; p.zedArp[1].midiOut = true; p.zedArp[1].mode = ArpDown;
        s.setParams (p);
        Transport t; t.sampleRate = SR; t.bpm = 120; t.playing = true;
        std::vector<float> L (512), R (512); std::vector<OutMidiEvent> mo; mo.reserve (1024);
        int ch2 = 0, ch4 = 0; float peak = 0; bool finite = true;
        for (int b = 0; b < 200; ++b)
        {
            std::vector<MidiEvent> ev;
            if (b == 0) for (int n : { 48, 55, 60 }) { MidiEvent m; m.sampleOffset = 0; m.type = MidiEvent::NoteOn; m.note = n; m.value = 0.9f; ev.push_back (m); }
            t.ppqAtStart = b * 512 * t.ppqPerSample();
            mo.clear();
            s.process (L.data(), R.data(), 512, t, ev.data(), (int) ev.size(), &mo);
            for (auto& o : mo) if (o.noteOn) { ch2 += o.channel == 2; ch4 += o.channel == 4; }
            for (int i = 0; i < 512; ++i) { peak = std::max (peak, std::abs (L[(size_t) i])); finite &= std::isfinite (L[(size_t) i]); }
        }
        // 200 blocks × 512 = 102 400 samples ≈ 17 sixteenths
        check ("EJCH arp → MIDI ch 2", ch2 >= 16 && ch2 <= 18, std::to_string (ch2) + " notes");
        check ("LOVĆEN arp → MIDI ch 4", ch4 >= 16 && ch4 <= 18, std::to_string (ch4) + " notes");
        check ("audio finite and safe", finite && peak > 0.01f && peak <= 1.0f, "peak " + std::to_string (peak));
    }
    {
        // LINK: DURMITOR settings drive LOVĆEN and PROKLETIJE → identical note streams
        BabyagaSynth s; s.prepare (SR, 512);
        SynthParams p; p.global.ejchOn = false;
        for (int k = 0; k < 3; ++k) { p.zedArp[(size_t) k].on = true; p.zedArp[(size_t) k].midiOut = true; }
        p.zedArp[0].mode = ArpUpDown; p.zedArp[1].mode = ArpRandom; p.zedArp[2].mode = ArpDown;
        p.zedArpLink = true;
        s.setParams (p);
        Transport t; t.sampleRate = SR; t.playing = true;
        std::vector<float> L (512), R (512); std::vector<OutMidiEvent> mo; mo.reserve (1024);
        std::vector<int> c[3];
        for (int b = 0; b < 100; ++b)
        {
            std::vector<MidiEvent> ev;
            if (b == 0) for (int n : { 50, 57, 62 }) { MidiEvent m; m.type = MidiEvent::NoteOn; m.note = n; m.value = 0.8f; ev.push_back (m); }
            t.ppqAtStart = b * 512 * t.ppqPerSample(); mo.clear();
            s.process (L.data(), R.data(), 512, t, ev.data(), (int) ev.size(), &mo);
            for (auto& o : mo) if (o.noteOn) c[o.channel - 3].push_back (o.note * 1000000 + o.sampleOffset + b * 512);
        }
        check ("LINK: three ZED arps in lock-step", ! c[0].empty() && c[0] == c[1] && c[1] == c[2], std::to_string (c[0].size()) + " steps each");
    }

    std::printf ("\n%s — %d failure(s)\n", failures ? "ARP TESTS FAILED" : "ALL ARP TESTS PASSED", failures);
    return failures ? 1 : 0;
}
