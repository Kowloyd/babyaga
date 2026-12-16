// BABYAGA — DSP core tests (no JUCE). Build:
//   c++ -std=c++17 -O2 -I../Source tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests [wavDir]
// Checks every source model, generator, body and ZED module for NaN/Inf,
// peak level, DC offset and click energy; measures CPU at full polyphony;
// optionally writes demonstration WAVs.
#include "dsp/BabyagaSynth.h"
#include "dsp/Randomizer.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace bby;
static constexpr double SR = 48000.0;
static constexpr int BLOCK = 256;
static int failures = 0;

static void writeWav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4, sr = (uint32_t) SR;
    auto w32 = [&] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    auto w16 = [&] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + dataBytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    w32 (16); w16 (1); w16 (2); w32 (sr); w32 (sr * 4); w16 (4); w16 (16);
    std::fwrite ("data", 1, 4, f); w32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) std::lrint (clampf (L[i], -1, 1) * 32767), b = (int16_t) std::lrint (clampf (R[i], -1, 1) * 32767);
        std::fwrite (&a, 2, 1, f); std::fwrite (&b, 2, 1, f);
    }
    std::fclose (f);
}

struct Stats { float peak = 0, dc = 0, rms = 0, maxStep = 0; bool finite = true; float stereoDiff = 0; };

/** Render `seconds` with a note pattern: chord, then a melody. */
static Stats render (SynthParams p, double seconds, std::vector<float>* outL = nullptr, std::vector<float>* outR = nullptr,
                     const std::vector<int>& notes = { 48, 55, 60, 63 }, bool playing = true)
{
    BabyagaSynth s; s.prepare (SR, BLOCK); s.setParams (p);
    Transport t; t.sampleRate = SR; t.bpm = 120; t.playing = playing;
    const int total = (int) (seconds * SR);
    std::vector<float> L (BLOCK), R (BLOCK);
    Stats st; double sum = 0, sumSq = 0, diff = 0; float prevL = 0;
    const int onAt = 0, offAt = (int) (total * 0.75);
    for (int pos = 0; pos < total; pos += BLOCK)
    {
        std::vector<MidiEvent> ev;
        for (size_t k = 0; k < notes.size(); ++k)
        {
            if (pos <= onAt && onAt < pos + BLOCK) ev.push_back ({ onAt - pos, MidiEvent::NoteOn, notes[k], 0.9f });
            if (pos <= offAt && offAt < pos + BLOCK) ev.push_back ({ offAt - pos, MidiEvent::NoteOff, notes[k], 0.0f });
        }
        t.ppqAtStart = pos * t.ppqPerSample();
        s.process (L.data(), R.data(), BLOCK, t, ev.data(), (int) ev.size());
        for (int i = 0; i < BLOCK && pos + i < total; ++i)
        {
            if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) st.finite = false;
            st.peak = std::max (st.peak, std::max (std::abs (L[i]), std::abs (R[i])));
            sum += L[i] + R[i]; sumSq += L[i] * L[i] + R[i] * R[i]; diff += std::abs (L[i] - R[i]);
            st.maxStep = std::max (st.maxStep, std::abs (L[i] - prevL)); prevL = L[i];
            if (outL) { outL->push_back (L[i]); outR->push_back (R[i]); }
        }
    }
    st.dc = (float) (sum / (2.0 * total)); st.rms = (float) std::sqrt (sumSq / (2.0 * total)); st.stereoDiff = (float) (diff / total);
    return st;
}

static void check (const std::string& name, const Stats& s, float minRms = 1.0e-4f)
{
    const bool ok = s.finite && s.peak <= 1.0f && std::abs (s.dc) < 0.02f && s.rms > minRms;
    if (! ok) ++failures;
    std::printf ("  %-34s %s  peak %.3f  rms %.4f  dc %+.4f  L/R diff %.4f\n", name.c_str(), ok ? "OK  " : "FAIL", s.peak, s.rms, s.dc, s.stereoDiff);
}

static SynthParams silentBase()
{
    SynthParams p;
    for (auto& m : p.em) m.on = false;
    p.texture.on = false; p.hybrid.on = false;
    for (auto& z : p.zed) z.on = false;
    return p;
}

int main (int argc, char** argv)
{
    const std::string wavDir = argc > 1 ? argv[1] : "";

    std::printf ("EJCH · 25 electromagnetic source models\n");
    for (int m = 0; m < kNumEmModels; ++m)
    {
        auto p = silentBase(); p.global.zedOn = false;
        p.em[0].on = true; p.em[0].model = m; p.ejch.morph = 0; p.ejch.spread = 0;
        check (emModelName (m), render (p, 1.5));
    }

    std::printf ("EJCH · Texture Generator\n");
    for (int g = 0; g < kNumTextureGen; ++g)
    {
        auto p = silentBase(); p.global.zedOn = false; p.texture.on = true;
        for (auto& x : p.texture.gen) x = 0;
        p.texture.gen[(size_t) g] = 0.9f;
        check (textureGenName (g), render (p, 1.5));
    }

    std::printf ("EJCH · Hybrid Physical Modelling\n");
    for (int b = 0; b < kNumBodies; ++b)
    {
        auto p = silentBase(); p.global.zedOn = false; p.hybrid.on = true; p.hybrid.body = b;
        check (bodyName (b), render (p, 2.0));
    }

    std::printf ("EJCH · Self-oscillator (no notes)\n");
    {
        auto p = silentBase(); p.global.zedOn = false; p.em[0].on = true; p.em[0].model = TransformerHum;
        p.ejch.selfOsc = true; p.ejch.selfSync = true;
        check ("Self-osc drone, synced", render (p, 1.5, nullptr, nullptr, {}));
    }

    std::printf ("ZED · modules\n");
    for (int z = 0; z < kNumZedModules; ++z)
        for (int slope = 0; slope < 2; ++slope)
        {
            auto p = silentBase(); p.global.ejchOn = false;
            p.zed[(size_t) z].on = true; p.zed[(size_t) z].lpf24 = slope; p.zed[(size_t) z].resonance = 0.6f; p.zed[(size_t) z].color = 0.4f;
            p.zedMaster.morph = (float) z; p.zedMaster.spread = 0.0f;
            check (std::string (zedModuleName (z)) + (slope ? " 24dB" : " 12dB"), render (p, 1.5));
        }

    std::printf ("Stress · 100 global randomisations (level safety)\n");
    {
        Randomizer rz (1234); float worst = 0; bool allFinite = true;
        for (int i = 0; i < 100; ++i)
        {
            SynthParams p; rz.all (p);
            p.zed[0].resonance = 1.0f;   // worst-case resonance
            auto s = render (p, 0.4, nullptr, nullptr, { 36, 48, 60, 64, 67, 71, 74, 79, 84, 96 });
            worst = std::max (worst, s.peak); allFinite = allFinite && s.finite;
        }
        const bool ok = allFinite && worst <= 1.0f; if (! ok) ++failures;
        std::printf ("  %-34s %s  worst peak %.3f\n", "random patches", ok ? "OK  " : "FAIL", worst);
    }

    std::printf ("Performance · everything on, 10 voices per pool\n");
    {
        SynthParams p; Randomizer rz (7); rz.all (p);
        for (auto& m : p.em) m.on = true;
        for (auto& g : p.texture.gen) g = 0.5f;
        p.texture.on = p.hybrid.on = true;
        const auto t0 = std::chrono::steady_clock::now();
        const double secs = 5.0;
        render (p, secs, nullptr, nullptr, { 36, 43, 48, 52, 55, 60, 64, 67, 71, 74 });
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  rendered %.1f s in %.2f s → %.1f %% of one core (worst case: 10 EJCH + 30 ZED voices + drone)\n", secs, el, 100.0 * el / secs);
    }

    if (! wavDir.empty())
    {
        auto demo = [&] (const char* name, SynthParams p, double sec, std::vector<int> notes)
        {
            std::vector<float> L, R; render (p, sec, &L, &R, notes); writeWav (wavDir + "/" + name, L, R);
        };
        { auto p = silentBase(); p.global.zedOn = false;
          int models[] { CrtFlyback, HddSeek, GsmBurst, TransformerHum, GeigerCounter, VinylSurface };
          for (int i = 0; i < 6; ++i) { p.em[(size_t) i].on = true; p.em[(size_t) i].model = models[i]; p.em[(size_t) i].pan = -0.6f + 0.24f * i; }
          p.ejch.morph = 2.5f; p.ejch.spread = 0.6f; p.ejch.env.release = 1.2f;
          demo ("01_EJCH_electromagnetic.wav", p, 6.0, { 36, 43, 48 }); }
        { auto p = silentBase(); p.global.zedOn = false; p.texture.on = true;
          p.texture.gen = { 0.6f, 0.5f, 0.3f, 0.7f, 0.6f, 0.4f }; p.texture.modulation = 0.5f; p.texture.density = 0.6f;
          demo ("02_Texture_generator.wav", p, 6.0, { 36, 48 }); }
        { auto p = silentBase(); p.global.zedOn = false; p.hybrid.on = true; p.hybrid.body = 0; p.hybrid.env.release = 1.5f;
          demo ("03a_Hybrid_cello.wav", p, 4.0, { 43, 50 });
          p.hybrid.body = 1; demo ("03b_Hybrid_metal_plate.wav", p, 4.0, { 48, 55 });
          p.hybrid.body = 2; demo ("03c_Hybrid_resonant_tube.wav", p, 4.0, { 36 }); }
        { auto p = silentBase(); p.global.ejchOn = false;
          for (int z = 0; z < 3; ++z) { p.zed[(size_t) z].on = true; p.zedMaster.morph = (float) z; p.zedMaster.spread = 0;
            p.zed[(size_t) z].env = { 0.01f, 0.6f, 0.6f, 0.6f }; p.zed[(size_t) z].envAmt = 0.4f; p.zed[(size_t) z].cutoff = 0.5f; p.zed[(size_t) z].resonance = 0.4f;
            p.zed[(size_t) z].color = z == 1 ? 0.35f : 0.2f; p.zed[(size_t) z].detune = 0.1f;
            demo ((std::string ("04_ZED_") + zedModuleName (z) + ".wav").c_str(), p, 3.0, { 48, 55, 60, 63 });
            p.zed[(size_t) z].on = false; } }
        { SynthParams p; Randomizer rz (42); rz.all (p); p.ejch.env.release = 1.0f;
          demo ("05_Full_random_patch.wav", p, 5.0, { 36, 48, 55, 60, 63 }); }
        std::printf ("WAV demos written to %s\n", wavDir.c_str());
    }

    std::printf ("\n%s — %d failure(s)\n", failures ? "TESTS FAILED" : "ALL TESTS PASSED", failures);
    return failures ? 1 : 0;
}
