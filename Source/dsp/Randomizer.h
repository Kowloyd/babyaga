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

    void ejchMaster (EjchMasterParams& e)
    {
        e.volume = range (0.65f, 0.85f);
        e.morph = range (0.0f, 5.0f); e.spread = range (0.1f, 0.7f);
        e.glideOn = r.uni() < 0.25f; e.glideTime = range (0.04f, 0.4f);
        static const float gp[] { 0, 0, -12, 12, -5, 7 };
        e.glidePitch = gp[r.nextU() % 6];
        const int fam = (int) (r.nextU() % 3);
        if (fam == 0) e.env = { range (0.001f, 0.01f), range (0.15f, 0.8f), range (0.0f, 0.4f), range (0.1f, 0.6f) };
        else if (fam == 1) e.env = { range (0.3f, 1.8f), range (0.5f, 2.0f), range (0.6f, 1.0f), range (0.8f, 3.5f) };
        else e.env = { range (0.002f, 0.03f), range (0.2f, 1.0f), range (0.5f, 0.9f), range (0.3f, 1.2f) };
        e.selfOsc = false;   // the drone stays a deliberate choice
    }

    void arp (ArpParams& a, bool allowOn)
    {
        a.on = allowOn && r.uni() < 0.35f;
        a.mode = (int) (r.nextU() % ArpModeCount);
        a.octaves = 1 + (int) (r.nextU() % 3);
        a.gate = range (0.25f, 0.9f);
        a.sync = true;
        static const int divs[] { 5, 6, 7, 7, 7, 8, 9 };
        a.division = divs[r.nextU() % 7];
        a.swing = r.uni() < 0.6f ? 0.0f : range (0.05f, 0.4f);
        a.hold = false; a.latch = false;
    }

    /** Looper settings only — transport (rec/play/clear) and recorded audio are never touched. */
    void looper (LooperParams& l)
    {
        l.length = 1 + (int) (r.nextU() % 3);
        l.resolution = (int) (r.nextU() % 5);
        l.feedback = range (0.5f, 0.95f);
        l.volume = range (0.6f, 0.85f);
        l.source = (int) (r.nextU() % 4);
    }

    void zedMaster (ZedMasterParams& m, ZedRoutingParams& rt)
    {
        m.volume = range (0.65f, 0.85f);
        m.morph = range (0.0f, 2.0f); m.spread = range (0.3f, 1.0f);
        m.glideScale = range (0.6f, 1.4f);
        m.env = { range (0.001f, 0.02f), range (0.1f, 0.5f), 1.0f, range (0.03f, 0.3f) };
        for (auto& row : rt.link) for (auto& c : row) c = 0.0f;
        if (r.uni() < 0.35f)   // one serial link, sometimes two (forward only → never a cycle)
        {
            const int a = (int) (r.nextU() % 2), b = a + 1 + (int) (r.nextU() % (2 - a));
            rt.link[a][b] = range (0.3f, 0.8f);
            if (r.uni() < 0.3f && b < 2) rt.link[b][2] = range (0.3f, 0.7f);
        }
        for (auto& o : rt.out) o = true;
        if (r.uni() < 0.2f) rt.out[r.nextU() % 3] = false;
    }

    void fx (FxParams& f)
    {
        f.mode = r.uni() < 0.8f ? 0 : 1;
        f.delay.on = r.uni() < 0.55f; f.reverb.on = r.uni() < 0.75f;
        f.dist.on = r.uni() < 0.2f;  f.sat.on = r.uni() < 0.4f;
        for (int k = 0; k < FxCount; ++k)
        {
            const float hi = k < 2 ? 0.45f : 0.35f;
            f.sendEjch[k] = range (0.0f, hi); f.sendZed[k] = range (0.0f, hi);
        }
        f.delay.mode = (int) (r.nextU() % 3); f.delay.sync = true;
        static const int dd[] { 2, 3, 3, 4, 5, 6 };
        f.delay.division = dd[r.nextU() % 6];
        f.delay.feedback = range (0.2f, 0.6f); f.delay.mix = f.mode == 1 ? range (0.12f, 0.3f) : range (0.3f, 0.6f);
        f.delay.width = range (0.5f, 1.0f); f.delay.highCut = range (3000.0f, 9000.0f); f.delay.lowCut = range (60.0f, 300.0f);
        f.delay.modDepth = range (0.0f, 0.4f);
        f.reverb.decay = range (0.8f, 6.0f); f.reverb.size = range (0.35f, 0.9f); f.reverb.damping = range (0.2f, 0.7f);
        f.reverb.preDelay = range (0.0f, 60.0f); f.reverb.diffusion = range (0.5f, 0.9f);
        f.reverb.mix = f.mode == 1 ? range (0.12f, 0.3f) : range (0.35f, 0.7f);
        f.dist.mode = (int) (r.nextU() % 6); f.dist.drive = range (4.0f, 20.0f); f.dist.tone = range (-0.4f, 0.3f);
        f.dist.mix = range (0.3f, 0.8f); f.dist.output = -6.0f - f.dist.drive * 0.25f;
        f.sat.drive = range (2.0f, 10.0f); f.sat.warmth = range (0.2f, 0.7f); f.sat.mix = range (0.5f, 1.0f); f.sat.output = -2.0f - f.sat.drive * 0.2f;
    }

    /** Sparse, level-safe matrix: outputs stay on, a few creative sends and rings. */
    void patch (PatchParams& m)
    {
        m = PatchParams {};
        const int sends = (int) (r.nextU() % 3);
        for (int k = 0; k < sends; ++k)
        {
            const int s = (int) (r.nextU() % 12), d = (int) (r.nextU() % 4);
            if (patchCellValid (s, d)) m.send[s][d] = range (0.2f, 0.6f);
        }
        if (r.uni() < 0.3f) { const int a = (int) (r.nextU() % 5); m.ring[a][a + 1 + (int) (r.nextU() % (5 - a))] = range (0.2f, 0.7f); }
        m.fieldType = (int) (r.nextU() % FieldTypeCount);
        m.fieldFreq = range (0.25f, 0.8f); m.fieldRes = range (0.3f, 0.85f); m.fieldLevel = range (0.5f, 0.8f);
    }

    /** Only the expression assignments — zone/channel setup stays as the player configured it. */
    void mpe (MpeParams& m)
    {
        static const int pd[] { MpeCutoff, MpeCutoff, MpeAmp, MpeVibrato, MpeWave, MpeReso };
        static const int sd[] { MpeWave, MpeCutoff, MpeReso, MpeOff };
        m.pressure.dest = pd[r.nextU() % 6]; m.pressure.amount = range (0.3f, 0.8f); m.pressure.curve = range (-0.5f, 0.5f);
        m.slide.dest = sd[r.nextU() % 4];    m.slide.amount = range (0.2f, 0.7f);    m.slide.curve = 0.0f;
        m.strike.dest = r.uni() < 0.3f ? MpeCutoff : MpeOff; m.strike.amount = range (0.2f, 0.6f);
    }

    /** Global RANDOM: every unlocked section, musically constrained. */
    void all (SynthParams& p)
    {
        auto locked = [&] (int i) { return p.locks[(size_t) i]; };
        for (int i = 0; i < kNumEmModules; ++i) if (! locked (LkEm1 + i)) emModule (p.em[(size_t) i]);
        if (! locked (LkTex)) texture (p.texture);
        if (! locked (LkHyb)) hybrid (p.hybrid);
        if (! locked (LkEjch)) ejchMaster (p.ejch);
        if (! locked (LkEjchArp)) { arp (p.ejchArp, true); p.ejchArpTarget = (int) (r.nextU() % 4); }
        if (! locked (LkLooper)) looper (p.looper);
        for (int i = 0; i < kNumZedModules; ++i) if (! locked (LkZed1 + i)) zedModule (p.zed[(size_t) i]);
        if (! locked (LkZedMaster)) zedMaster (p.zedMaster, p.zedRouting);
        if (! locked (LkZedArps)) { for (auto& a : p.zedArp) arp (a, true); p.zedArpLink = r.uni() < 0.3f; }
        if (! locked (LkFx)) fx (p.fx);
        if (! locked (LkPatch)) patch (p.patch);
        if (! locked (LkMpeSplit)) mpe (p.mpe);
    }

private:
    float range (float a, float b) { return a + (b - a) * r.uni(); }
    Rng r;
};
} // namespace bby
