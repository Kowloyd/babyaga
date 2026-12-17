// BABYAGA — Randomizer.h
// "Intelligent" randomisation: every section is randomised inside musically
// useful, level-safe ranges (never raw 0..1 noise). Output safety is also
// guaranteed downstream by the limiter in BabyagaSynth.
#pragma once
#include "SynthParams.h"
#include <ctime>

namespace bby
{
class Randomizer
{
public:
    explicit Randomizer (uint32_t seed = (uint32_t) std::time (nullptr)) : r (seed) {}

    void emModule (EmModuleParams& m)
    {
        m.on = true;
        m.model = (int) (r.nextU() % kNumEmModels);
        m.level = range (0.45f, 0.85f);
        // tuning snaps to musical intervals most of the time
        static const float iv[] { -24, -12, -7, -5, 0, 0, 0, 5, 7, 12, 19, 24 };
        m.tune = r.uni() < 0.8f ? iv[r.nextU() % 12] : range (-12.0f, 12.0f);
        m.pan = range (-0.7f, 0.7f);
        m.rate = range (0.15f, 0.8f);
        m.sync = r.uni() < 0.8f;
    }

    void texture (TextureParams& t)
    {
        t.on = true;
        // 1–3 generators active, levels kept so the sum stays sane
        for (auto& g : t.gen) g = 0.0f;
        const int n = 1 + (int) (r.nextU() % 3);
        for (int i = 0; i < n; ++i) t.gen[(size_t) (r.nextU() % kNumTextureGen)] = range (0.4f, 0.9f);
        t.freq = r.uni() < 0.6f ? 0.5f : range (0.25f, 0.75f);
        static const float iv[] { -12, 0, 0, 7, 12 };
        t.tune = iv[r.nextU() % 5];
        t.harmonics = range (0.0f, 0.8f); t.modulation = range (0.0f, 0.7f); t.width = range (0.2f, 0.9f);
        t.density = range (0.2f, 0.8f); t.intensity = range (0.1f, 0.6f); t.texture = range (0.0f, 0.6f);
        t.volume = range (0.4f, 0.7f); t.sync = r.uni() < 0.8f;
    }

    void hybrid (HybridParams& h)
    {
        h.on = true;
        h.body = (int) (r.nextU() % kNumBodies);
        h.env = { range (0.005f, 0.4f), range (0.1f, 1.5f), range (0.3f, 0.9f), range (0.2f, 2.0f) };
        h.volume = range (0.5f, 0.8f);
        static const float iv[] { -12, 0, 0, 0, 7, 12 };
        h.tune = iv[r.nextU() % 6];
        h.excite = range (0.25f, 0.75f); h.resonance = range (0.4f, 0.9f); h.damping = range (0.1f, 0.7f);
        h.material = range (0.0f, 1.0f); h.size = range (0.2f, 0.8f); h.modulation = range (0.0f, 0.6f);
        h.blend = range (0.65f, 1.0f);
    }

    void zedModule (ZedModuleParams& z)
    {
        z.on = true; z.osc1 = true; z.osc2 = r.uni() < 0.85f;
        z.volume = range (0.5f, 0.8f);
        static const float iv[] { -12, 0, 0, 0, 12 };
        z.tune = iv[r.nextU() % 5];
        static const float det[] { 0.07f, -0.07f, 0.12f, 7.0f, 12.0f, -12.0f, 5.0f, 0.0f };
        z.detune = det[r.nextU() % 8];
        z.glide = r.uni() < 0.8f ? 0.0f : (r.uni() < 0.5f ? -12.0f : 12.0f);
        z.glideTime = r.uni() < 0.7f ? 0.0f : range (0.03f, 0.3f);
        // envelope "families" keep shapes playable: pluck / pad / keys
        const int fam = (int) (r.nextU() % 3);
        if (fam == 0) z.env = { range (0.001f, 0.01f), range (0.1f, 0.6f), range (0.0f, 0.3f), range (0.1f, 0.5f) };
        else if (fam == 1) z.env = { range (0.2f, 1.5f), range (0.5f, 2.0f), range (0.6f, 1.0f), range (0.8f, 3.0f) };
        else z.env = { range (0.002f, 0.03f), range (0.3f, 1.2f), range (0.4f, 0.8f), range (0.2f, 0.8f) };
        z.cutoff = range (0.35f, 0.85f); z.resonance = range (0.0f, 0.65f);
        z.hpf = r.uni() < 0.7f ? 0.0f : range (0.0f, 0.3f);
        z.lpf24 = r.uni() < 0.7f;
        z.envAmt = range (-0.2f, 0.6f);
        z.wave = range (0.0f, 1.0f); z.color = r.uni() < 0.5f ? 0.0f : range (0.0f, 0.7f);
        z.chorus = (int) (r.nextU() % 3);
        // EDIT page: mostly subtle, occasionally characterful
        z.o2Wave = r.uni() < 0.5f ? z.wave : range (0.0f, 1.0f);
        z.o1Oct = 0; z.o2Oct = r.uni() < 0.75f ? 0 : (r.uni() < 0.5f ? -1 : 1);
        z.o1Fine = 0.0f; z.o2Fine = range (-8.0f, 8.0f);
        z.o1Level = 1.0f; z.o2Level = range (0.6f, 1.0f);
        z.noise = r.uni() < 0.8f ? 0.0f : range (0.0f, 0.25f);
        z.drive = range (0.0f, 0.5f);
        for (auto& l : z.lfo)
        {
            l = ZedLfoParams {};
            if (r.uni() < 0.4f)
            {
                static const int dests[] { ModPitch, ModCutoff, ModCutoff, ModWave, ModPan, ModAmp, ModColor };
                l.dest = dests[r.nextU() % 7];
                l.shape = (int) (r.nextU() % LfoShapeCount);
                l.sync = r.uni() < 0.6f; l.division = 2 + (int) (r.nextU() % 6); l.rate = range (0.2f, 7.0f);
                l.amount = (l.dest == ModPitch ? range (0.05f, 0.15f) : range (0.15f, 0.6f)) * (r.uni() < 0.2f ? -1.0f : 1.0f);
            }
        }
        z.modEnvDest = r.uni() < 0.35f ? ModCutoff : (r.uni() < 0.2f ? ModOsc2Pitch : ModOff);
        z.modEnv = { range (0.001f, 0.05f), range (0.05f, 0.8f), range (0.0f, 0.3f), range (0.05f, 0.6f) };
        z.modEnvAmt = range (0.2f, 0.7f);
        z.velAmp = range (0.4f, 0.9f); z.velCut = range (0.0f, 0.5f); z.keyTrack = range (0.2f, 0.8f); z.spread = range (0.2f, 0.8f);
    }

    void all (SynthParams& p, const bool* locks = nullptr)
    {
        auto locked = [&] (int i) { return locks != nullptr && locks[i]; };
        for (int i = 0; i < kNumEmModules; ++i) if (! locked (i)) emModule (p.em[(size_t) i]);
        if (! locked (6)) texture (p.texture);
        if (! locked (7)) hybrid (p.hybrid);
        for (int i = 0; i < kNumZedModules; ++i) if (! locked (8 + i)) zedModule (p.zed[(size_t) i]);
        if (! locked (11)) { p.ejch.morph = range (0.0f, 5.0f); p.ejch.spread = range (0.1f, 0.7f); p.zedMaster.morph = range (0.0f, 2.0f); p.zedMaster.spread = range (0.3f, 1.0f); }
    }

private:
    float range (float a, float b) { return a + (b - a) * r.uni(); }
    Rng r;
};
} // namespace bby
