// BABYAGA — demo renderer: contrasting showcase patches rendered with the real DSP core.
//   c++ -std=c++17 -O2 -ISource tools/render_demos.cpp -o render_demos && ./render_demos outdir
#include "dsp/BabyagaSynth.h"
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace bby;
static constexpr double SR = 48000.0;
static constexpr int BLOCK = 256;

struct Note { double start, len; int note; float vel; };

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), bytes = n * 4, sr = (uint32_t) SR;
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16); std::fwrite ("data", 1, 4, f); w32 (bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) std::lrint (clampf (L[i], -1, 1) * 32767), b = (int16_t) std::lrint (clampf (R[i], -1, 1) * 32767);
        std::fwrite (&a, 2, 1, f); std::fwrite (&b, 2, 1, f);
    }
    std::fclose (f);
}

/** Render `seconds` of `notes` at `bpm`; `automate (t, params)` runs every block. */
static void render (const std::string& path, SynthParams p, double seconds, double bpm, std::vector<Note> notes,
                    std::function<void (double, SynthParams&)> automate = {})
{
    BabyagaSynth s; s.prepare (SR, BLOCK);
    Transport t; t.sampleRate = SR; t.bpm = bpm; t.playing = true;
    std::vector<float> L (BLOCK), R (BLOCK), outL, outR;
    std::vector<MidiEvent> ev;
    const int total = (int) (seconds * SR);
    for (int pos = 0; pos < total; pos += BLOCK)
    {
        if (automate) automate (pos / SR, p);
        s.setParams (p);
        ev.clear();
        for (auto& n : notes)
        {
            const int on = (int) (n.start * SR), off = (int) ((n.start + n.len) * SR);
            if (on >= pos && on < pos + BLOCK) { MidiEvent m; m.type = MidiEvent::NoteOn; m.note = n.note; m.value = n.vel; m.sampleOffset = on - pos; ev.push_back (m); }
            if (off >= pos && off < pos + BLOCK) { MidiEvent m; m.type = MidiEvent::NoteOff; m.note = n.note; m.sampleOffset = off - pos; ev.push_back (m); }
        }
        std::sort (ev.begin(), ev.end(), [] (const MidiEvent& a, const MidiEvent& b) { return a.sampleOffset < b.sampleOffset; });
        t.ppqAtStart = pos * t.ppqPerSample();
        s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
        outL.insert (outL.end(), L.begin(), L.end()); outR.insert (outR.end(), R.begin(), R.end());
    }
    // gentle fade-in / fade-out so every demo starts and ends cleanly
    const size_t fi = (size_t) (0.005 * SR), fo = (size_t) (0.8 * SR);
    for (size_t i = 0; i < fi && i < outL.size(); ++i) { const float g = (float) i / (float) fi; outL[i] *= g; outR[i] *= g; }
    for (size_t i = 0; i < fo && i < outL.size(); ++i) { const size_t k = outL.size() - 1 - i; const float g = (float) i / (float) fo; outL[k] *= g; outR[k] *= g; }
    writeWav (path, outL, outR);
    std::printf ("  %s  (%.1f s)\n", path.c_str(), seconds);
}

static SynthParams silent()
{
    SynthParams p;
    for (auto& m : p.em) m.on = false;
    p.texture.on = false; p.hybrid.on = false;
    for (auto& z : p.zed) z.on = false;
    return p;
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : ".";
    auto beat = [] (double bpm, double b) { return b * 60.0 / bpm; };

    // ---------------------------------------------------------------- 1 · EMF storm
    {
        auto p = silent(); p.global.zedOn = false;
        const int models[] { CrtFlyback, GsmBurst, GeigerCounter, TransformerHum, HddSeek, VinylSurface };
        const float rates[] { 0.55f, 0.45f, 0.5f, 0.3f, 0.7f, 0.4f };
        for (int i = 0; i < 6; ++i) { auto& m = p.em[(size_t) i]; m.on = true; m.model = models[i]; m.rate = rates[i]; m.pan = -0.75f + 0.3f * (float) i; m.level = 0.75f; }
        p.em[0].tune = 12; p.em[4].tune = 7;
        p.ejch.spread = 0.25f; p.ejch.env = { 0.4f, 1.0f, 0.9f, 2.5f }; p.global.masterVolume = 0.55f;
        p.fx.reverb = { true, 3.2f, 25, 0.7f, 0.35f, 0.75f, 1.0f, 0.35f, 80, 12000, 0.35f };
        p.fx.delay.on = true; p.fx.delay.mode = DelayPingPong; p.fx.delay.division = 3; p.fx.delay.feedback = 0.45f; p.fx.delay.mix = 0.35f;
        p.fx.sendEjch[FxReverb] = 0.6f; p.fx.sendEjch[FxDelay] = 0.35f;
        const double bpm = 120;
        render (dir + "/01_EMF_Storm.wav", p, 16, bpm, { { 0, 13, 36, 0.9f }, { 0, 13, 43, 0.8f }, { 0, 13, 48, 0.8f }, { 6, 7, 51, 0.7f } },
                [] (double t, SynthParams& q) { q.ejch.morph = (float) std::min (5.0, t / 12.0 * 5.0); });   // sweep across all six sources
    }

    // ---------------------------------------------------------------- 2 · Cello in the bunker
    {
        auto p = silent(); p.global.zedOn = false;
        p.hybrid.on = true; p.hybrid.body = 0; p.hybrid.env = { 0.25f, 0.8f, 0.8f, 1.6f }; p.hybrid.volume = 0.3f;
        p.hybrid.excite = 0.55f; p.hybrid.resonance = 0.75f; p.hybrid.damping = 0.35f; p.hybrid.size = 0.45f; p.hybrid.modulation = 0.25f; p.hybrid.blend = 0.92f;
        p.fx.reverb = { true, 1.8f, 0, 0.45f, 0.15f, 0.9f, 1.0f, 0.1f, 150, 16000, 0.3f };
        p.fx.sat = { true, 4, 0.5f, 0.2f, 0.05f, -0.1f, 1.0f, -2 };
        p.fx.sendEjch[FxReverb] = 0.55f; p.fx.sendEjch[FxSat] = 0.6f; p.fx.sendEjch[FxDelay] = 0.0f;
        const double bpm = 72; auto b = [&] (double x) { return beat (bpm, x); };
        render (dir + "/02_Cello_in_the_Bunker.wav", p, 17, bpm,
                { { b (0), b (3.8), 43, 0.8f }, { b (4), b (1.9), 50, 0.75f }, { b (6), b (1.9), 53, 0.8f }, { b (8), b (3.8), 55, 0.85f },
                  { b (12), b (1.9), 53, 0.7f }, { b (14), b (5.5), 50, 0.8f }, { b (14), b (5.5), 43, 0.6f } });
    }

    // ---------------------------------------------------------------- 3 · PROKLETIJE arpeggio
    {
        auto p = silent(); p.global.ejchOn = false;
        auto& z = p.zed[2]; z.on = true; z.chorus = 2; z.wave = 0.6f; z.color = 0.3f; z.cutoff = 0.5f; z.resonance = 0.35f; z.envAmt = 0.45f;
        z.env = { 0.002f, 0.25f, 0.3f, 0.3f };
        p.zedMaster.morph = 2.0f; p.zedMaster.spread = 0.0f;
        p.zedArp[2] = { true, ArpUpDown, 2, 0.45f, true, 7, 8.0f, 0.12f, false, false, false };
        p.fx.delay.on = true; p.fx.delay.division = 3; p.fx.delay.mode = DelayPingPong; p.fx.delay.feedback = 0.4f; p.fx.delay.mix = 0.3f;
        p.fx.reverb.on = true; p.fx.reverb.decay = 2.2f; p.fx.reverb.mix = 0.25f;
        p.fx.sendZed[FxDelay] = 0.4f; p.fx.sendZed[FxReverb] = 0.4f;
        const double bpm = 118; auto b = [&] (double x) { return beat (bpm, x); };
        std::vector<Note> n;
        const int chords[4][3] { { 57, 60, 64 }, { 53, 57, 60 }, { 48, 52, 55 }, { 55, 59, 62 } };   // Am  F  C  G
        for (int c = 0; c < 4; ++c) for (int k = 0; k < 3; ++k) n.push_back ({ b (c * 4.0), b (3.95), chords[c][k], 0.85f });
        render (dir + "/03_Prokletije_Arpeggio.wav", p, 10.5, bpm, n,
                [] (double t, SynthParams& q) { q.zed[2].cutoff = 0.42f + 0.25f * (float) std::sin (t * 0.7); });
    }

    // ---------------------------------------------------------------- 4 · LOVĆEN sync lead
    {
        auto p = silent(); p.global.ejchOn = false;
        auto& z = p.zed[1]; z.on = true; z.wave = 0.25f; z.o2Wave = 0.0f; z.color = 0.25f; z.cutoff = 0.62f; z.resonance = 0.3f; z.envAmt = 0.3f;
        z.env = { 0.005f, 0.5f, 0.75f, 0.4f }; z.glideTime = 0.08f;
        z.lfo[0] = { LfoTri, 0.6f, false, 4, ModOsc2Pitch, 0.6f };                       // slow sync sweep
        z.modEnv = { 0.001f, 0.35f, 0.0f, 0.2f }; z.modEnvDest = ModOsc2Pitch; z.modEnvAmt = 0.55f;
        p.zedMaster.morph = 1.0f; p.zedMaster.spread = 0.0f;
        p.fx.dist = { true, DistTube, 14, 0.1f, 0.6f, 0.3f, 0.6f, -6 };
        p.fx.delay.on = true; p.fx.delay.division = 3; p.fx.delay.feedback = 0.45f; p.fx.delay.mix = 0.35f;
        p.fx.reverb.on = true; p.fx.reverb.decay = 2.8f; p.fx.reverb.mix = 0.3f;
        p.fx.sendZed[FxDist] = 0.8f; p.fx.sendZed[FxDelay] = 0.4f; p.fx.sendZed[FxReverb] = 0.35f;
        const double bpm = 100; auto b = [&] (double x) { return beat (bpm, x); };
        const int mel[] { 64, 67, 69, 71, 69, 67, 64, 62, 64, 72, 71, 69, 67, 69, 64 };
        const double dur[] { 1, 0.5, 0.5, 1.5, 0.5, 1, 1, 1, 1, 1.5, 0.5, 1, 1, 1, 3 };
        std::vector<Note> n; double at = 0;
        for (int i = 0; i < 15; ++i) { n.push_back ({ b (at), b (dur[i] * 0.95), mel[i] - 12, 0.85f }); at += dur[i]; }
        render (dir + "/04_Lovcen_Sync_Lead.wav", p, 13, bpm, n);
    }

    // ---------------------------------------------------------------- 5 · DURMITOR FM bass groove
    {
        auto p = silent(); p.global.ejchOn = false;
        auto& z = p.zed[0]; z.on = true; z.wave = 0.0f; z.o2Wave = 0.0f; z.detune = 12.0f; z.color = 0.35f; z.cutoff = 0.32f; z.resonance = 0.45f;
        z.envAmt = 0.0f; z.env = { 0.001f, 0.18f, 0.5f, 0.08f }; z.velCut = 0.5f; z.drive = 0.5f;
        z.modEnv = { 0.001f, 0.12f, 0.0f, 0.08f }; z.modEnvDest = ModCutoff; z.modEnvAmt = 0.8f;
        p.zedMaster.morph = 0.0f; p.zedMaster.spread = 0.0f;
        p.fx.sat = { true, 10, 0.3f, 0.35f, 0.1f, 0.1f, 1.0f, -4 };
        p.fx.reverb.on = true; p.fx.reverb.decay = 0.8f; p.fx.reverb.size = 0.25f; p.fx.reverb.mix = 0.2f;
        p.fx.sendZed[FxSat] = 1.0f; p.fx.sendZed[FxReverb] = 0.15f; p.fx.sendZed[FxDelay] = 0.0f;
        const double bpm = 126; auto b = [&] (double x) { return beat (bpm, x); };
        const int line[16] { 36, 0, 36, 48, 0, 36, 39, 0, 36, 0, 43, 36, 0, 46, 48, 39 };
        std::vector<Note> n;
        for (int bar = 0; bar < 5; ++bar)
            for (int s = 0; s < 16; ++s)
                if (line[s]) n.push_back ({ b (bar * 4 + s * 0.25), b (0.2), line[s], s % 4 == 0 ? 1.0f : 0.6f + 0.1f * (float) (s % 3) });
        render (dir + "/05_Durmitor_FM_Bass.wav", p, 10.5, bpm, n);
    }

    // ---------------------------------------------------------------- 6 · Matrix Looper: textures that evolve
    {
        auto p = silent(); p.global.zedOn = false;
        p.texture.on = true; p.texture.gen = { 0.5f, 0.6f, 0.4f, 0.7f, 0.3f, 0.5f }; p.texture.modulation = 0.5f; p.texture.density = 0.6f;
        p.texture.harmonics = 0.5f; p.texture.texture = 0.4f;
        p.em[0].on = true; p.em[0].model = StepperMotor; p.em[0].rate = 0.65f; p.em[0].level = 0.6f;
        p.ejch.env = { 0.01f, 0.3f, 0.8f, 0.3f }; p.ejch.morph = 0;
        p.looper.on = true; p.looper.length = 2; p.looper.feedback = 0.7f; p.looper.volume = 0.9f; p.looper.source = 0;
        p.fx.reverb.on = true; p.fx.reverb.decay = 4.0f; p.fx.reverb.mix = 0.3f; p.fx.sendEjch[FxReverb] = 0.4f;
        p.fx.delay.on = true; p.fx.sendEjch[FxDelay] = 0.2f;
        const double bpm = 120; auto b = [&] (double x) { return beat (bpm, x); };
        std::vector<Note> n;
        const int seq[] { 48, 55, 51, 58, 53, 60, 56, 63 };
        for (int i = 0; i < 8; ++i) n.push_back ({ b (i * 1.0), b (0.8), seq[i], 0.85f });      // bars 1–2: played and recorded
        n.push_back ({ b (8), b (1.5), 67, 0.7f }); n.push_back ({ b (11), b (1.5), 70, 0.7f });   // bars 3–4: overdub
        render (dir + "/06_Matrix_Looper_Evolving.wav", p, 22, bpm, n,
                [&] (double t, SynthParams& q)
                {
                    const double beats = t * bpm / 60.0;
                    q.looper.rec = beats < 16.0;      // record + overdub for 4 bars, then it keeps playing alone
                    q.looper.play = true;
                });
    }

    // ---------------------------------------------------------------- 7 · Industrial metal
    {
        auto p = silent(); p.global.zedOn = false;
        p.hybrid.on = true; p.hybrid.body = 5; p.hybrid.env = { 0.005f, 2.5f, 0.3f, 3.0f }; p.hybrid.volume = 0.28f; p.hybrid.excite = 0.7f; p.hybrid.resonance = 0.85f;
        p.hybrid.material = 0.8f; p.hybrid.size = 0.7f; p.hybrid.damping = 0.2f; p.hybrid.blend = 0.95f;
        p.em[0].on = true; p.em[0].model = MotorBrush; p.em[0].level = 0.35f; p.ejch.env = { 0.8f, 1.0f, 0.6f, 3.0f };
        p.fx.dist = { true, DistFold, 18, 0.2f, 0.55f, 0.0f, 0.5f, -10 };
        p.fx.reverb = { true, 20.0f, 40, 0.9f, 0.6f, 1.0f, 1.0f, 0.0f, 120, 6000, 0.45f };
        p.fx.sendEjch[FxDist] = 0.6f; p.fx.sendEjch[FxReverb] = 0.7f; p.fx.sendEjch[FxDelay] = 0.0f;
        const double bpm = 80; auto b = [&] (double x) { return beat (bpm, x); };
        render (dir + "/07_Industrial_Metal_Body.wav", p, 18, bpm,
                { { b (0), b (3), 36, 1.0f }, { b (3), b (2), 43, 0.8f }, { b (6), b (4), 34, 1.0f }, { b (6), b (4), 41, 0.7f }, { b (11), b (3), 31, 1.0f } });
        p.hybrid.body = 1;   // 7b: same gesture on the tuned metal plate
        render (dir + "/07b_Metal_Plate_Bells.wav", p, 12, bpm,
                { { b (0), b (1), 72, 0.9f }, { b (1), b (1), 79, 0.7f }, { b (2), b (1), 76, 0.8f }, { b (3.5), b (3), 84, 0.6f }, { b (3.5), b (3), 67, 0.8f } });
    }

    // ---------------------------------------------------------------- 8 · Serial routing pad (D → L → P)
    {
        auto p = silent(); p.global.ejchOn = false;
        for (int i = 0; i < 3; ++i) { auto& z = p.zed[(size_t) i]; z.on = true; z.env = { 1.2f, 1.5f, 0.85f, 2.5f }; }
        p.zed[0].wave = 0.6f; p.zed[0].detune = 7.0f; p.zed[0].cutoff = 0.8f;                                  // bright source
        p.zed[1].osc1 = p.zed[1].osc2 = false; p.zed[1].cutoff = 0.55f; p.zed[1].resonance = 0.6f;                // LOVĆEN as a ladder filter
        p.zed[1].lfo[0] = { LfoSine, 0.2f, false, 4, ModCutoff, 0.4f };
        p.zed[2].chorus = 2; p.zed[2].wave = 0.8f; p.zed[2].cutoff = 0.45f; p.zed[2].volume = 0.5f;               // PROKLETIJE adds its own pad
        p.zedRouting.link[0][1] = 1.0f; p.zedRouting.link[1][2] = 0.8f;
        p.zedRouting.out[0] = false; p.zedRouting.out[1] = false; p.zedRouting.out[2] = true;
        p.zedMaster.morph = 2.0f; p.zedMaster.spread = 0.0f;
        p.fx.reverb = { true, 8.5f, 60, 1.0f, 0.45f, 0.8f, 1.0f, 0.25f, 60, 9000, 0.4f };
        p.fx.sendZed[FxReverb] = 0.6f; p.fx.sendZed[FxDelay] = 0.0f;
        const double bpm = 70; auto b = [&] (double x) { return beat (bpm, x); };
        std::vector<Note> n;
        const int ch[3][4] { { 50, 57, 62, 65 }, { 46, 53, 58, 62 }, { 48, 55, 60, 64 } };
        for (int c = 0; c < 3; ++c) for (int k = 0; k < 4; ++k) n.push_back ({ b (c * 4.0), b (3.9), ch[c][k], 0.7f });
        render (dir + "/08_Serial_Routing_Pad.wav", p, 16, bpm, n);
    }

    // ---------------------------------------------------------------- 9 · Self-oscillator + EJCH arp
    {
        auto p = silent(); p.global.zedOn = false;
        p.em[0].on = true; p.em[0].model = TransformerHum; p.em[0].level = 0.5f;
        p.em[1].on = true; p.em[1].model = BtHop; p.em[1].rate = 0.6f; p.em[1].level = 0.6f; p.em[1].tune = 12;
        p.em[2].on = true; p.em[2].model = WifiBeacon; p.em[2].rate = 0.55f; p.em[2].pan = 0.6f;
        p.ejch.morph = 1.0f; p.ejch.spread = 0.6f; p.ejch.env = { 0.003f, 0.2f, 0.6f, 0.2f };
        p.ejch.selfOsc = true; p.ejch.selfSync = true; p.ejch.selfRate = 0.3f; p.ejch.selfFreq = 0.22f;
        p.texture.on = true; p.texture.gen = { 0, 0, 0, 0, 0.8f, 0.4f }; p.texture.volume = 0.5f;
        p.ejchArp = { true, ArpRandom, 3, 0.35f, true, 7, 8.0f, 0.2f, false, false, false };
        p.ejchArpTarget = 1;   // EM modules arpeggiate, texture holds the chord
        p.fx.delay.on = true; p.fx.delay.mode = DelayDual; p.fx.delay.division = 4; p.fx.delay.feedback = 0.5f; p.fx.delay.mix = 0.35f;
        p.fx.reverb.on = true; p.fx.reverb.decay = 3.0f; p.fx.reverb.mix = 0.3f;
        p.fx.sendEjch[FxDelay] = 0.45f; p.fx.sendEjch[FxReverb] = 0.4f;
        const double bpm = 128; auto b = [&] (double x) { return beat (bpm, x); };
        render (dir + "/09_Self_Osc_Drone_and_EM_Arp.wav", p, 14, bpm,
                { { b (2), b (12), 45, 0.8f }, { b (2), b (12), 52, 0.8f }, { b (2), b (12), 57, 0.8f }, { b (14), b (10), 48, 0.8f }, { b (14), b (10), 55, 0.8f } });
    }
    return 0;
}
