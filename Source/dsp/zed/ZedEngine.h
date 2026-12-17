// BABYAGA — ZedEngine.h
// ENGINE TWO · ZED — three independent two-oscillator modules.
// Each module owns its own 10-voice pool (so each can later carry its own
// arpeggiator and split zone) and its own glide.
//
//  PEAK    — continuous wave morph (sine→tri→saw→square) on both oscillators,
//            WAVE = morph position, COLOR = linear FM osc2 → osc1,
//            ZDF state-variable filter (12 / 24 dB) with drive.
//  PROPHET — saw/pulse oscillators, WAVE = saw→pulse→narrow pulse,
//            COLOR = hard-sync sweep (osc2 synced to osc1, +0..24 st),
//            4-pole ZDF ladder with saturating feedback.
//  JUNO    — DCO saw + PWM pulse, WAVE = PWM depth (internal LFO),
//            COLOR = sub-oscillator + noise, ladder filter, stereo BBD-style
//            chorus I / II at the module output.
//
// Original DSP written for BABYAGA — these are sonic references, no code or
// assets from the named instruments are used.
#pragma once
#include "../core/Oscillator.h"
#include "../core/Filters.h"
#include "../core/Envelope.h"
#include "../core/VoicePool.h"
#include "../SynthParams.h"
#include <vector>

namespace bby
{
enum ZedType : int { Peak = 0, Prophet = 1, Juno = 2 };
inline const char* zedModuleName (int i) { static const char* n[] { "PEAK", "PROPHET", "JUNO" }; return n[std::clamp (i, 0, 2)]; }

struct ZedShared
{
    const ZedModuleParams* mp = nullptr;
    const ZedMasterParams* master = nullptr;
    float pitchOffset = 0.0f;   // bend + ribbon + vibrato (semis)
    float cutoffOffset = 0.0f;  // ribbon filter (octaves)
    float pwmLfo = 0.0f;        // JUNO internal LFO
    float glideScale = 1.0f;
};

class ZedVoice
{
public:
    int type = Peak;
    const ZedModuleParams* mp = nullptr;
    const ZedMasterParams* master = nullptr;

    void prepare (double sr, uint32_t seed)
    {
        sampleRate = (float) sr; rng = Rng (seed);
        o1.prepare (sr); o2.prepare (sr); sub.prepare (sr);
        env.prepare (sr); menv.prepare (sr);
        for (auto* f : { &svA[0], &svA[1], &svB[0], &svB[1], &hp[0], &hp[1] }) f->prepare (sr);
        lad[0].prepare (sr); lad[1].prepare (sr);
    }

    void start (const NoteInfo& n, float fromNote, bool)
    {
        vel = 0.3f + 0.7f * n.velocity;
        keyNote = (float) n.note;
        const float gt = mp->glideTime * master->glideScale;
        const bool glideOn = gt > 0.0005f;
        glide.set (glideOn ? fromNote + mp->glide : (float) n.note, (float) n.note, glideOn ? gt : 0.0f, sampleRate);
        if (! env.isActive())
        {
            o1.resetPhase (rng.uni()); o2.resetPhase (rng.uni()); sub.resetPhase (0.0f);
            lad[0].reset(); lad[1].reset(); for (auto* f : { &svA[0], &svA[1], &svB[0], &svB[1], &hp[0], &hp[1] }) f->reset();
        }
        env.noteOn(); menv.noteOn();
    }
    void release() { env.noteOff(); menv.noteOff(); }
    void steal()   { env.kill(); menv.kill(); }
    bool isActive() const    { return env.isActive(); }
    bool isReleasing() const { return env.isReleasing(); }

    inline void render (const ZedShared& s, float& L, float& R) noexcept
    {
        L = R = 0.0f;
        if (! env.isActive()) return;
        const auto& p = *mp;
        env.setParams (p.env); menv.setParams (master->env);
        const float e = env.next();
        const float me = menv.next();
        if (! menv.isActive()) env.reset();

        const float noteNow = glide.next() + p.tune + s.pitchOffset;
        if ((ctr++ & 7) == 0)
        {
            const float f1 = midiToHz (noteNow);
            float f2semi = noteNow + p.detune;
            if (type == Prophet) f2semi += p.color * 24.0f;   // sync sweep
            o1.setFreq (f1); o2.setFreq (midiToHz (f2semi)); sub.setFreq (f1 * 0.5f);
            f1Base = f1;
            // filter: cutoff (log), envelope (±6 oct), 50 % key-tracking, ribbon offset
            const float oct = clampf (p.cutoff, 0.0f, 1.0f) * 9.97f + p.envAmt * e * 6.0f
                            + (keyNote - 60.0f) / 24.0f + s.cutoffOffset;
            fc = 20.0f * std::exp2 (oct);
            if (type == Peak) { svA[0].set (fc, p.resonance * 0.97f); svA[1].set (fc * 1.01f, p.resonance * 0.97f); svB[0].set (fc, p.resonance * 0.5f); svB[1].set (fc * 1.01f, p.resonance * 0.5f); }
            else { const float drv = type == Juno ? 1.2f : 1.6f; lad[0].set (fc, p.resonance, drv); lad[1].set (fc * 1.006f, p.resonance, drv); }
            if (p.hpf > 0.001f) { const float h = 20.0f * std::pow (200.0f, p.hpf); hp[0].set (h, 0.1f); hp[1].set (h, 0.1f); }
        }

        float a = 0.0f, b = 0.0f;
        switch (type)
        {
            case Peak:
            {
                const float m = clampf (p.wave, 0.0f, 1.0f) * 3.0f;
                const float v2 = o2.morph (m);
                if (p.color > 0.0f) o1.dt = clampf (f1Base * (1.0f + p.color * 2.5f * v2) / sampleRate, 0.0f, 0.45f);
                const float v1 = o1.morph (m);
                a = p.osc1 ? v1 : 0.0f; b = p.osc2 ? v2 : 0.0f;
                break;
            }
            case Prophet:
            {
                const float w = clampf (p.wave, 0.0f, 1.0f);
                const float pw = w < 0.5f ? 0.5f : 0.5f - (w - 0.5f) * 0.85f;
                const float mix = std::min (1.0f, w * 2.0f);
                const float v1 = lerp (o1.saw(), o1.pulse (pw), mix);
                if (p.color > 0.001f && o1.wrapped) o2.sync (o1.phase, o1.dt);
                const float v2 = lerp (o2.saw(), o2.pulse (pw), mix);
                a = p.osc1 ? v1 : 0.0f; b = p.osc2 ? v2 : 0.0f;
                break;
            }
            case Juno:
            {
                const float pw = 0.5f - 0.42f * clampf (p.wave, 0.0f, 1.0f) * (0.5f + 0.5f * s.pwmLfo);
                const float v1 = o1.saw() * 0.6f + o1.pulse (pw) * 0.6f;
                const float v2 = o2.saw() * 0.6f + o2.pulse (pw) * 0.6f;
                const float subv = sub.pulse (0.5f) * p.color * 0.8f + rng.bi() * p.color * 0.25f;
                a = p.osc1 ? v1 + subv : 0.0f; b = p.osc2 ? v2 + (p.osc1 ? 0.0f : subv) : 0.0f;
                break;
            }
        }
        o1.advance(); o2.advance(); sub.advance();

        // true stereo: osc1 left-of-centre, osc2 right-of-centre, independent filter states
        float l = a * 0.75f + b * 0.45f;
        float r = a * 0.45f + b * 0.75f;
        if (type == Peak)
        {
            l = svA[0].lp (l); r = svA[1].lp (r);
            if (p.lpf24) { l = svB[0].lp (l); r = svB[1].lp (r); }
            l = fastTanh (l * 1.3f); r = fastTanh (r * 1.3f);
        }
        else { l = lad[0].process (l, ! p.lpf24); r = lad[1].process (r, ! p.lpf24); }
        if (p.hpf > 0.001f) { l = hp[0].hp (l); r = hp[1].hp (r); }

        const float g = e * me * vel * 0.5f;
        L = l * g; R = r * g;
    }

private:
    float sampleRate = 48000.0f, vel = 1.0f, keyNote = 60.0f, f1Base = 100.0f, fc = 1000.0f;
    uint32_t ctr = 0;
    Rng rng;
    Glide glide;
    BlepOsc o1, o2, sub;
    Adsr env, menv;
    Svf svA[2], svB[2], hp[2];
    Ladder lad[2];
};

/** Stereo BBD-style chorus (two modulated delay taps, opposite LFO phase). */
class JunoChorus
{
public:
    void prepare (double sr)
    {
        sampleRate = (float) sr;
        const int size = 4096; buf[0].assign (size, 0.0f); buf[1].assign (size, 0.0f); mask = size - 1;
        lp[0].setCutoff (9000.0f, sr); lp[1].setCutoff (9000.0f, sr);
    }
    inline void process (int mode, float& L, float& R) noexcept
    {
        if (mode <= 0) return;
        const float rate = mode == 1 ? 0.513f : 0.863f;
        const float depthMs = mode == 1 ? 1.85f : 2.6f;
        ph += rate / sampleRate; if (ph >= 1.0f) ph -= 1.0f;
        const float tri = 4.0f * std::abs (ph - 0.5f) - 1.0f;
        const float mono = (L + R) * 0.5f;
        buf[0][(size_t) w] = lp[0].lp (mono); buf[1][(size_t) w] = buf[0][(size_t) w];
        const float base = 3.5f * 0.001f * sampleRate, dep = depthMs * 0.001f * sampleRate;
        const float dl = read (0, base + dep * (0.5f + 0.5f * tri));
        const float dr = read (1, base + dep * (0.5f - 0.5f * tri));
        w = (w + 1) & mask;
        L = L * 0.7f + dl * 0.7f; R = R * 0.7f + dr * 0.7f;
    }
private:
    inline float read (int c, float d) const noexcept
    {
        float rp = (float) w - d; if (rp < 0) rp += (float) (mask + 1);
        const int i = (int) rp; const float f = rp - (float) i;
        return lerp (buf[c][(size_t) (i & mask)], buf[c][(size_t) ((i + 1) & mask)], f);
    }
    std::vector<float> buf[2]; int mask = 0, w = 0; float ph = 0.0f, sampleRate = 48000.0f; OnePole lp[2];
};

class ZedModule
{
public:
    void prepare (double sr, int t, uint32_t seed)
    {
        sampleRate = sr; type = t;
        for (auto& v : pool.voices) { v.type = t; v.mp = &mp; v.master = &master; v.prepare (sr, seed++); }
        chorus.prepare (sr);
        gain.prepare (sr, 25.0f);
    }
    void setParams (const ZedModuleParams& p, const ZedMasterParams& m) { mp = p; master = m; }
    void noteOn (const NoteInfo& n) { if (mp.on) pool.noteOn (n); }
    void noteOff (int n, int tag = 0) { pool.noteOff (n, tag); }
    void sustain (bool on) { pool.setSustain (on); }
    void allNotesOff() { pool.allNotesOff(); }
    int  activeVoices() const { return pool.activeCount(); }
    float level() const { return meter; }

    void render (float* L, float* R, int n, ZedShared s, float morphGain)
    {
        pool.servicePending();
        gain.set (mp.on ? mp.volume * morphGain : 0.0f);
        float pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            pwm.setRate (0.75f, sampleRate);
            s.pwmLfo = pwm.next();
            float l = 0.0f, r = 0.0f, a, b;
            for (auto& v : pool.voices) { v.render (s, a, b); l += a; r += b; }
            if (type == Juno) chorus.process (mp.chorus, l, r);
            const float g = gain.next();
            l *= g; r *= g;
            L[i] += l; R[i] += r;
            pk = std::max (pk, std::max (std::abs (l), std::abs (r)));
        }
        meter = std::max (pk, meter * 0.92f);
    }

private:
    double sampleRate = 48000.0;
    int type = Peak;
    ZedModuleParams mp; ZedMasterParams master;
    VoicePool<ZedVoice> pool;
    JunoChorus chorus;
    Lfo pwm;
    Smoother gain;
    float meter = 0.0f;
};

class ZedEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        for (int i = 0; i < kNumZedModules; ++i) modules[(size_t) i].prepare (sr, i, 5000u + (uint32_t) i * 100u);
        bendSm.prepare (sr, 8.0f); cutSm.prepare (sr, 15.0f);
        dcL.prepare (sr); dcR.prepare (sr);
    }
    void setParams (const SynthParams& p)
    {
        cur = p;
        for (int i = 0; i < kNumZedModules; ++i) modules[(size_t) i].setParams (p.zed[(size_t) i], p.zedMaster);
    }
    void noteOn (const NoteInfo& n)  { for (auto& m : modules) m.noteOn (n); }
    void noteOff (int n)             { for (auto& m : modules) m.noteOff (n); }
    void noteOn (int module, const NoteInfo& n)   { modules[(size_t) module].noteOn (n); }
    void noteOff (int module, int n, int tag)     { modules[(size_t) module].noteOff (n, tag); }
    void sustain (bool on)           { for (auto& m : modules) m.sustain (on); }
    void allNotesOff()               { for (auto& m : modules) m.allNotesOff(); }
    void setPitchOffset (float s)    { bendSm.set (s); }
    void setCutoffOffset (float oct) { cutSm.set (oct); }
    void setVibrato (float depthSemis) { vibDepth = depthSemis; }
    float moduleLevel (int i) const  { return modules[(size_t) i].level(); }
    int activeVoices() const { int c = 0; for (auto& m : modules) c += m.activeVoices(); return c; }

    void render (float* outL, float* outR, int n)
    {
        // three-way BLEND/MORPH, equal-power, SPREAD widens the window
        const float pos = clampf (cur.zedMaster.morph, 0.0f, 2.0f);
        const float width = 0.75f + cur.zedMaster.spread * 2.25f;
        float w[3], ss = 0.0f;
        for (int i = 0; i < 3; ++i) { w[i] = std::max (0.0f, 1.0f - std::abs (pos - (float) i) / width); ss += w[i] * w[i]; }
        const float norm = ss > 0 ? 1.0f / std::sqrt (ss) : 0.0f;

        // block-rate pitch/cutoff offsets (smoothed at sub-block granularity)
        constexpr int kSub = 32;
        for (int start = 0; start < n; start += kSub)
        {
            const int len = std::min (kSub, n - start);
            float po = 0.0f, co = 0.0f;
            for (int k = 0; k < len; ++k) { po = bendSm.next(); co = cutSm.next(); }
            vib.setRate (5.5f, sampleRate / len);
            ZedShared s; s.pitchOffset = po + vib.next() * vibDepth; s.cutoffOffset = co;
            std::fill (tmpL, tmpL + len, 0.0f); std::fill (tmpR, tmpR + len, 0.0f);
            for (int m = 0; m < kNumZedModules; ++m) modules[(size_t) m].render (tmpL, tmpR, len, s, w[m] * norm);
            for (int k = 0; k < len; ++k)
            {
                outL[start + k] += dcL.process (tmpL[k]) * cur.zedMaster.volume;
                outR[start + k] += dcR.process (tmpR[k]) * cur.zedMaster.volume;
            }
        }
    }

private:
    double sampleRate = 48000.0;
    SynthParams cur;
    std::array<ZedModule, kNumZedModules> modules;
    Smoother bendSm, cutSm;
    Lfo vib; float vibDepth = 0.0f;
    DcBlock dcL, dcR;
    float tmpL[32] {}, tmpR[32] {};
};
} // namespace bby
