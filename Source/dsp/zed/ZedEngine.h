// BABYAGA — ZedEngine.h
// ENGINE TWO · ZED — three independent two-oscillator modules.
// Display names: DURMITOR (Peak-style) · LOVĆEN (Prophet-style) · PROKLETIJE (Juno-style).
// Each module owns its own 10-voice pool, glide, arpeggiator input, two
// module LFOs and a per-voice mod envelope (EDIT page).
//
//  DURMITOR — continuous wave morph (sine→tri→saw→square) per oscillator,
//             COLOR = linear FM osc2 → osc1, ZDF state-variable filter (12 / 24 dB) with drive.
//  LOVĆEN   — saw/pulse oscillators, WAVE = saw→pulse→narrow pulse,
//             COLOR = hard-sync sweep (osc2 synced to osc1, +0..24 st), 4-pole ZDF ladder.
//  PROKLETIJE — DCO saw + PWM pulse, WAVE = PWM depth (internal LFO), COLOR = sub-oscillator
//             + noise, ladder filter, stereo BBD-style chorus I / II at the module output.
//
// ROUTING (serial / parallel): any module can feed any other module. The upstream module's
// output passes through the downstream module's filter section (its LPF/HPF/resonance/drive
// character) and is mixed into that module's channel. Modules are processed in topological
// order; if the links form a cycle, the backward links (from a later module to an earlier one)
// are dropped, so a signal path can never feed back into itself.
//
// Original DSP written for BABYAGA — the named instruments are sonic references only.
#pragma once
#include "../core/Mpe.h"
#include "../core/Oscillator.h"
#include "../core/Filters.h"
#include "../core/Envelope.h"
#include "../core/VoicePool.h"
#include "../SynthParams.h"
#include <vector>
#include <atomic>

namespace bby
{
enum ZedType : int { Peak = 0, Prophet = 1, Juno = 2 };
inline const char* zedModuleName (int i) { static const char* n[] { "DURMITOR", "LOVCEN", "PROKLETIJE" }; return n[std::clamp (i, 0, 2)]; }

/** Signed square curve: fine control near zero, full range at the ends. */
inline float modCurve (float a) noexcept { return a * std::abs (a); }

/** Module-level LFO: five shapes, free rate or DAW-locked division. */
class ZedLfo
{
public:
    void prepare (double sampleRate, uint32_t seed) { sr = sampleRate; rng = Rng (seed); }
    /** Advance `steps` samples (control rate) and return the value. */
    inline float next (const ZedLfoParams& p, double ppq, bool playing, double bpm, int steps = 1) noexcept
    {
        const double prev = phase;
        if (p.sync && playing)
        {
            const double div = (double) kSyncDivisions[(size_t) std::clamp (p.division, 0, 11)];
            const double x = ppq / div;
            phase = x - std::floor (x);
        }
        else
        {
            const double hz = p.sync ? (bpm / 60.0) / (double) kSyncDivisions[(size_t) std::clamp (p.division, 0, 11)] : (double) p.rate;
            phase += hz * steps / sr;
            phase -= std::floor (phase);
        }
        if (phase < prev) shValue = rng.bi();               // new sample-and-hold value on wrap
        const float ph = (float) phase;
        switch (p.shape)
        {
            case LfoTri:    return 4.0f * std::abs (ph - 0.5f) - 1.0f;
            case LfoSaw:    return 1.0f - 2.0f * ph;
            case LfoSquare: return ph < 0.5f ? 1.0f : -1.0f;
            case LfoSH:     return shValue;
            default:        return std::sin (kTwoPi * ph);
        }
    }
private:
    double sr = 48000.0, phase = 0.0;
    float shValue = 0.0f;
    Rng rng;
};

struct ZedShared
{
    float pitchOffset = 0.0f;   // bend + ribbon + vibrato (semis)
    float cutoffOffset = 0.0f;  // ribbon filter (octaves)
    float pwmLfo = 0.0f;        // PROKLETIJE internal PWM LFO
    float lfo[2] {};            // module LFO values −1..+1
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
        env.prepare (sr); menv.prepare (sr); modEnv.prepare (sr);
        for (auto* f : { &svA[0], &svA[1], &svB[0], &svB[1], &hp[0], &hp[1] }) f->prepare (sr);
        lad[0].prepare (sr); lad[1].prepare (sr);
    }

    void start (const NoteInfo& n, float fromNote, bool)
    {
        velocity = n.velocity;
        keyNote = (float) n.note;
        const float gt = mp->glideTime * master->glideScale;
        const bool glideOn = gt > 0.0005f;
        glide.set (glideOn ? fromNote + mp->glide : (float) n.note, (float) n.note, glideOn ? gt : 0.0f, sampleRate);
        if (! env.isActive())
        {
            o1.resetPhase (rng.uni()); o2.resetPhase (rng.uni()); sub.resetPhase (0.0f);
            lad[0].reset(); lad[1].reset(); for (auto* f : { &svA[0], &svA[1], &svB[0], &svB[1], &hp[0], &hp[1] }) f->reset();
        }
        mpe.start (n, sampleRate);
        env.noteOn(); menv.noteOn(); modEnv.noteOn();
    }
    void release() { env.noteOff(); menv.noteOff(); modEnv.noteOff(); }
    void steal()   { env.kill(); menv.kill(); modEnv.kill(); }
    bool isActive() const    { return env.isActive(); }
    bool isReleasing() const { return env.isReleasing(); }
    VoiceMpe mpe;

    inline void render (const ZedShared& s, float& L, float& R) noexcept
    {
        L = R = 0.0f;
        if (! env.isActive()) return;
        const auto& p = *mp;
        env.setParams (p.env); menv.setParams (master->env); modEnv.setParams (p.modEnv);
        const float e = env.next();
        const float me = menv.next();
        const float mod = modEnv.next();
        if (! menv.isActive()) env.reset();
        glideNote = glide.next();

        if ((ctr++ & 7) == 0) updateControl (s, e, mod);

        float a = 0.0f, b = 0.0f;
        switch (type)
        {
            case Peak:
            {
                const float v2 = o2.morph (wave2 * 3.0f);
                if (color > 0.0f) o1.dt = clampf (f1Base * (1.0f + color * 2.5f * v2) / sampleRate, 0.0f, 0.45f);
                const float v1 = o1.morph (wave1 * 3.0f);
                a = p.osc1 ? v1 : 0.0f; b = p.osc2 ? v2 : 0.0f;
                break;
            }
            case Prophet:
            {
                auto shape = [] (BlepOsc& o, float w)
                {
                    const float pw = w < 0.5f ? 0.5f : 0.5f - (w - 0.5f) * 0.85f;
                    return lerp (o.saw(), o.pulse (pw), std::min (1.0f, w * 2.0f));
                };
                const float v1 = shape (o1, wave1);
                if (color > 0.001f && o1.wrapped) o2.sync (o1.phase, o1.dt);
                const float v2 = shape (o2, wave2);
                a = p.osc1 ? v1 : 0.0f; b = p.osc2 ? v2 : 0.0f;
                break;
            }
            case Juno:
            {
                const float pw1 = 0.5f - 0.42f * wave1 * (0.5f + 0.5f * s.pwmLfo);
                const float pw2 = 0.5f - 0.42f * wave2 * (0.5f + 0.5f * s.pwmLfo);
                const float v1 = o1.saw() * 0.6f + o1.pulse (pw1) * 0.6f;
                const float v2 = o2.saw() * 0.6f + o2.pulse (pw2) * 0.6f;
                const float subv = sub.pulse (0.5f) * color * 0.8f + rng.bi() * color * 0.25f;
                a = p.osc1 ? v1 + subv : 0.0f; b = p.osc2 ? v2 + (p.osc1 ? 0.0f : subv) : 0.0f;
                break;
            }
        }
        o1.advance(); o2.advance(); sub.advance();
        a *= p.o1Level; b *= p.o2Level;

        // true stereo: SPREAD places osc1 left / osc2 right; independent L/R noise and filter states
        float l = a * spA + b * spB, r = a * spB + b * spA;
        if (p.noise > 0.0f) { l += rng.bi() * p.noise * 0.5f; r += rng.bi() * p.noise * 0.5f; }
        if (type == Peak)
        {
            l = svA[0].lp (l); r = svA[1].lp (r);
            if (p.lpf24) { l = svB[0].lp (l); r = svB[1].lp (r); }
            l = fastTanh (l * svDrive) * svNorm; r = fastTanh (r * svDrive) * svNorm;
        }
        else { l = lad[0].process (l, ! p.lpf24); r = lad[1].process (r, ! p.lpf24); }
        if (p.hpf > 0.001f) { l = hp[0].hp (l); r = hp[1].hp (r); }

        const float g = e * me * cGain;
        L = l * g * cPanL;
        R = r * g * cPanR;
    }

private:
    /** Control-rate update (every 8 samples): modulation, pitch, filter coefficients, gains. */
    void updateControl (const ZedShared& s, float e, float mod) noexcept
    {
        const auto& p = *mp;
        float mPitch = 0, mPitch2 = 0, mCut = 0, mRes = 0, mWave = 0, mColor = 0, mAmp = 1, mPan = 0;
        auto apply = [&] (int dest, float v)
        {
            switch (dest)
            {
                case ModPitch:     mPitch  += v * 12.0f; break;
                case ModOsc2Pitch: mPitch2 += v * 24.0f; break;
                case ModCutoff:    mCut    += v * 6.0f;  break;
                case ModReso:      mRes    += v * 0.5f;  break;
                case ModWave:      mWave   += v * 0.5f;  break;
                case ModColor:     mColor  += v * 0.5f;  break;
                case ModPan:       mPan    += v; break;
                default: break;
            }
        };
        for (int k = 0; k < 2; ++k)
        {
            const auto& l = p.lfo[k];
            if (l.dest == ModOff || std::abs (l.amount) < 1.0e-6f) continue;
            if (l.dest == ModAmp) mAmp *= 1.0f - std::abs (modCurve (l.amount)) * (0.5f - 0.5f * s.lfo[k]);   // tremolo
            else apply (l.dest, modCurve (l.amount) * s.lfo[k]);
        }
        if (p.modEnvDest != ModOff && std::abs (p.modEnvAmt) > 1.0e-6f)
        {
            if (p.modEnvDest == ModAmp) mAmp *= 1.0f - std::abs (modCurve (p.modEnvAmt)) * (1.0f - mod);
            else apply (p.modEnvDest, modCurve (p.modEnvAmt) * mod);
        }
        // per-voice MPE expression (pitch, pressure, slide, strike of this note's channel)
        mpe.update (8);
        mPitch += mpe.pitchNow(); mCut += mpe.cur.cut; mAmp *= mpe.cur.amp; mWave += mpe.cur.wave; mRes += mpe.cur.reso;
        wave1 = clampf (p.wave + mWave, 0.0f, 1.0f);
        wave2 = clampf (p.o2Wave + mWave, 0.0f, 1.0f);
        color = clampf (p.color + mColor, 0.0f, 1.0f);

        const float noteNow = glideNote + p.tune + s.pitchOffset + mPitch;
        const float n1 = noteNow + 12.0f * (float) p.o1Oct + p.o1Fine * 0.01f;
        float n2 = noteNow + p.detune + 12.0f * (float) p.o2Oct + p.o2Fine * 0.01f + mPitch2;
        if (type == Prophet) n2 += color * 24.0f;   // sync sweep
        const float f1 = midiToHz (n1);
        o1.setFreq (f1); o2.setFreq (midiToHz (n2)); sub.setFreq (f1 * 0.5f);
        f1Base = f1;
        // filter: cutoff (log) + amp-env amount (±6 oct) + key-tracking + velocity + modulation + ribbon
        const float oct = clampf (p.cutoff, 0.0f, 1.0f) * 9.97f + p.envAmt * e * 6.0f
                        + (keyNote - 60.0f) / 12.0f * p.keyTrack + p.velCut * velocity * 3.0f
                        + mCut + s.cutoffOffset;
        fc = 20.0f * std::exp2 (oct);
        const float res = clampf (p.resonance + mRes, 0.0f, 1.0f);
        const float drv = 1.0f + p.drive * 4.0f;
        if (type == Peak)
        {
            svA[0].set (fc, res * 0.97f); svA[1].set (fc * 1.01f, res * 0.97f);
            svB[0].set (fc, res * 0.5f);  svB[1].set (fc * 1.01f, res * 0.5f);
            svDrive = drv; svNorm = 1.0f / std::sqrt (drv);
        }
        else { const float d = drv * (type == Juno ? 0.8f : 1.0f); lad[0].set (fc, res, d); lad[1].set (fc * 1.006f, res, d); }
        if (p.hpf > 0.001f) { const float h = 20.0f * std::pow (200.0f, p.hpf); hp[0].set (h, 0.1f); hp[1].set (h, 0.1f); }

        const float sp = clampf (p.spread, 0.0f, 1.0f) * 0.35f;
        spA = 0.6f + sp; spB = 0.6f - sp;
        cGain = lerp (1.0f, velocity, clampf (p.velAmp, 0.0f, 1.0f)) * mAmp * 0.5f;
        const float pan = clampf (mPan, -1.0f, 1.0f);
        cPanL = pan > 0 ? 1.0f - pan : 1.0f;
        cPanR = pan < 0 ? 1.0f + pan : 1.0f;
    }

public:

private:
    float sampleRate = 48000.0f, velocity = 1.0f, keyNote = 60.0f, f1Base = 100.0f, fc = 1000.0f, svDrive = 1.3f, svNorm = 0.877f;
    float glideNote = 60.0f, wave1 = 0.5f, wave2 = 0.5f, color = 0.0f, spA = 0.74f, spB = 0.46f, cGain = 0.5f, cPanL = 1.0f, cPanR = 1.0f;
    uint32_t ctr = 0;
    Rng rng;
    Glide glide;
    BlepOsc o1, o2, sub;
    Adsr env, menv, modEnv;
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
        gain.prepare (sr, 25.0f); gainPrimed = false;
        lfo[0].prepare (sr, seed * 3u + 1u); lfo[1].prepare (sr, seed * 5u + 2u);
        serialBus.prepare (sr); extBus.prepare (sr);
    }
    void setParams (const ZedModuleParams& p, const ZedMasterParams& m) { mp = p; master = m; }
    void noteOn (const NoteInfo& n) { if (mp.on) pool.noteOn (n); }
    void noteOff (int n, int tag = 0, int expr = 0) { pool.noteOff (n, tag, expr); }
    void setMpe (const MpeState* m) { for (auto& v : pool.voices) v.mpe.st = m; }
    void sustain (bool on) { pool.setSustain (on); }
    void allNotesOff() { pool.allNotesOff(); }
    int  activeVoices() const { return pool.activeCount(); }
    float level() const { return meter; }

    /** Render the module's voices (post module volume, pre morph) into L/R (overwritten). */
    void render (float* L, float* R, int n, ZedShared s, double ppq, double ppqInc, bool playing, double bpm)
    {
        pool.servicePending();
        if (! gainPrimed) { gain.snap (mp.on ? mp.volume : 0.0f); gainPrimed = true; }
        gain.set (mp.on ? mp.volume : 0.0f);
        for (int i = 0; i < n; ++i)
        {
            pwm.setRate (0.75f, sampleRate);
            s.pwmLfo = pwm.next();
            if ((i & 7) == 0)
            {   // module LFOs at control rate (voices read them every 8 samples)
                const double q = ppq + ppqInc * i;
                s.lfo[0] = lfo[0].next (mp.lfo[0], q, playing, bpm, 8);
                s.lfo[1] = lfo[1].next (mp.lfo[1], q, playing, bpm, 8);
            }
            float l = 0.0f, r = 0.0f, a, b;
            for (auto& v : pool.voices) { v.render (s, a, b); l += a; r += b; }
            if (type == Juno) chorus.process (mp.chorus, l, r);
            const float g = gain.next();
            L[i] = l * g; R[i] = r * g;
        }
    }

    /** Filter section used for routed audio (serial ZED links and patch-matrix inputs). */
    struct BusFilter
    {
        Svf a[2], b[2], hp[2]; Ladder lad[2];
        void prepare (double sr) { for (auto* f : { &a[0], &a[1], &b[0], &b[1], &hp[0], &hp[1] }) f->prepare (sr); lad[0].prepare (sr); lad[1].prepare (sr); }
    };
    /** Serial routing input: process an upstream signal through this module's filter section, ADD to L/R. */
    void processBus (const float* inL, const float* inR, float* L, float* R, int n, float cutoffOffset)
    { runBus (serialBus, inL, inR, L, R, n, cutoffOffset, mp.on ? mp.volume : 0.0f); }
    /** Patch-matrix input (from EJCH sources / looper): own filter state, scaled by `outGain`. */
    void processExternal (const float* inL, const float* inR, float* L, float* R, int n, float cutoffOffset, float outGain)
    { runBus (extBus, inL, inR, L, R, n, cutoffOffset, (mp.on ? mp.volume : 0.0f) * outGain); }

    void updateMeter (const float* L, const float* R, int n)
    {
        float pk = 0.0f;
        for (int i = 0; i < n; ++i) pk = std::max (pk, std::max (std::abs (L[i]), std::abs (R[i])));
        meter = std::max (pk, meter * 0.92f);
    }

private:
    double sampleRate = 48000.0;
    int type = Peak;
    ZedModuleParams mp; ZedMasterParams master;
    VoicePool<ZedVoice> pool;
    JunoChorus chorus;
    Lfo pwm;
    ZedLfo lfo[2];
    Smoother gain;
    BusFilter serialBus, extBus;
    bool gainPrimed = false;

    void runBus (BusFilter& f, const float* inL, const float* inR, float* L, float* R, int n, float cutoffOffset, float vol)
    {
        const float fc = 20.0f * std::exp2 (clampf (mp.cutoff, 0.0f, 1.0f) * 9.97f + cutoffOffset);
        const float drv = 1.0f + mp.drive * 4.0f;
        if (type == Peak)
        {
            f.a[0].set (fc, mp.resonance * 0.97f); f.a[1].set (fc * 1.01f, mp.resonance * 0.97f);
            f.b[0].set (fc, mp.resonance * 0.5f);  f.b[1].set (fc * 1.01f, mp.resonance * 0.5f);
        }
        else { f.lad[0].set (fc, mp.resonance, drv); f.lad[1].set (fc * 1.006f, mp.resonance, drv); }
        const bool hpOn = mp.hpf > 0.001f;
        if (hpOn) { const float h = 20.0f * std::pow (200.0f, mp.hpf); f.hp[0].set (h, 0.1f); f.hp[1].set (h, 0.1f); }
        const float dn = 1.0f / std::sqrt (drv);
        for (int i = 0; i < n; ++i)
        {
            float l = inL[i], r = inR[i];
            if (type == Peak)
            {
                l = f.a[0].lp (l); r = f.a[1].lp (r);
                if (mp.lpf24) { l = f.b[0].lp (l); r = f.b[1].lp (r); }
                l = fastTanh (l * drv) * dn; r = fastTanh (r * drv) * dn;
            }
            else { l = f.lad[0].process (l, ! mp.lpf24); r = f.lad[1].process (r, ! mp.lpf24); }
            if (hpOn) { l = f.hp[0].hp (l); r = f.hp[1].hp (r); }
            L[i] += l * vol; R[i] += r * vol;
        }
    }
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
        for (auto& m : morphSm) m.prepare (sr, 25.0f);
        for (auto& r : linkSm) for (auto& c : r) c.prepare (sr, 25.0f);
        dcL.prepare (sr); dcR.prepare (sr);
    }
    void setParams (const SynthParams& p)
    {
        cur = p;
        for (int i = 0; i < kNumZedModules; ++i) modules[(size_t) i].setParams (p.zed[(size_t) i], p.zedMaster);
        computeRouting();
    }
    void noteOn (const NoteInfo& n)  { for (auto& m : modules) m.noteOn (n); }
    void noteOff (int n)             { for (auto& m : modules) m.noteOff (n); }
    void noteOn (int module, const NoteInfo& n)   { modules[(size_t) module].noteOn (n); }
    void noteOff (int module, int n, int tag, int expr = 0) { modules[(size_t) module].noteOff (n, tag, expr); }
    void setMpe (const MpeState* m) { for (auto& md : modules) md.setMpe (m); }
    /** Patch-matrix input into module `m`'s filter; result is added to out (post ZED master volume). */
    void processExternal (int m, const float* extL, const float* extR, float* outL, float* outR, int n)
    {
        if (! cur.zed[(size_t) m].on) return;
        modules[(size_t) m].processExternal (extL, extR, outL, outR, n, cutSm.cur, cur.zedMaster.volume);
    }
    void sustain (bool on)           { for (auto& m : modules) m.sustain (on); }
    void allNotesOff()               { for (auto& m : modules) m.allNotesOff(); }
    void setPitchOffset (float s)    { bendSm.set (s); }
    void setCutoffOffset (float oct) { cutSm.set (oct); }
    void setVibrato (float depthSemis) { vibDepth = depthSemis; }
    float moduleLevel (int i) const  { return modules[(size_t) i].level(); }
    int activeVoices() const { int c = 0; for (auto& m : modules) c += m.activeVoices(); return c; }

    /** Bit (from*3 + to) set for every routing link that is currently active (cycle-safe). */
    std::atomic<int> activeLinks { 0 };
    /** Bit (from*3 + to) set for links the user enabled but that were dropped to break a cycle. */
    std::atomic<int> droppedLinks { 0 };

    /** modL/modR (optional, 3 each): per-module outputs (after serial routing, pre morph) are ADDED there. */
    void render (float* outL, float* outR, int n, const Transport& t, double ppq,
                 float* const* modL = nullptr, float* const* modR = nullptr)
    {
        // three-way BLEND/MORPH, equal-power, SPREAD widens the window
        const float pos = clampf (cur.zedMaster.morph, 0.0f, 2.0f);
        const float width = 0.75f + cur.zedMaster.spread * 2.25f;
        float w[3], ss = 0.0f;
        for (int i = 0; i < 3; ++i) { w[i] = std::max (0.0f, 1.0f - std::abs (pos - (float) i) / width); ss += w[i] * w[i]; }
        const float norm = ss > 0 ? 1.0f / std::sqrt (ss) : 0.0f;
        for (int i = 0; i < 3; ++i) morphSm[(size_t) i].set (cur.zedRouting.out[i] ? w[i] * norm : 0.0f);
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) linkSm[(size_t) a][(size_t) b].set (link[a][b]);

        const double ppqInc = t.ppqPerSample();
        constexpr int kSub = 32;
        for (int start = 0; start < n; start += kSub)
        {
            const int len = std::min (kSub, n - start);
            float po = 0.0f, co = 0.0f;
            for (int k = 0; k < len; ++k) { po = bendSm.next(); co = cutSm.next(); }
            vib.setRate (5.5f, sampleRate / len);
            ZedShared s; s.pitchOffset = po + vib.next() * vibDepth; s.cutoffOffset = co;
            const double q0 = ppq + ppqInc * start;

            for (int m = 0; m < 3; ++m)
                modules[(size_t) m].render (bufL[m], bufR[m], len, s, q0, ppqInc, t.playing, t.bpm);

            // serial routing in topological order: out[m] = voices[m] + filter_m (Σ link[u][m] · out[u])
            for (int oi = 0; oi < 3; ++oi)
            {
                const int m = order[oi];
                bool any = false;
                std::fill (inL, inL + len, 0.0f); std::fill (inR, inR + len, 0.0f);
                for (int u = 0; u < 3; ++u)
                {
                    if (u == m) continue;
                    auto& sm = linkSm[(size_t) u][(size_t) m];
                    if (sm.target <= 0.0f && sm.cur < 1.0e-4f) { sm.cur = 0.0f; continue; }
                    any = true;
                    for (int k = 0; k < len; ++k) { const float g = sm.next(); inL[k] += bufL[u][k] * g; inR[k] += bufR[u][k] * g; }
                }
                if (any) modules[(size_t) m].processBus (inL, inR, bufL[m], bufR[m], len, co);
                modules[(size_t) m].updateMeter (bufL[m], bufR[m], len);
                if (modL != nullptr)
                    for (int k = 0; k < len; ++k) { modL[m][start + k] += bufL[m][k] * cur.zedMaster.volume; modR[m][start + k] += bufR[m][k] * cur.zedMaster.volume; }
            }

            for (int k = 0; k < len; ++k)
            {
                float l = 0.0f, r = 0.0f;
                for (int m = 0; m < 3; ++m) { const float g = morphSm[(size_t) m].next(); l += bufL[m][k] * g; r += bufR[m][k] * g; }
                outL[start + k] += dcL.process (l) * cur.zedMaster.volume;
                outR[start + k] += dcR.process (r) * cur.zedMaster.volume;
            }
        }
    }

private:
    /** Topological order of the link graph; backward links are dropped if a cycle exists. */
    void computeRouting()
    {
        float L[3][3] {};
        int enabled = 0;
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
            {
                L[a][b] = a == b ? 0.0f : clampf (cur.zedRouting.link[a][b], 0.0f, 1.0f);
                if (L[a][b] > 0.001f) enabled |= 1 << (a * 3 + b);
            }
        if (! topoSort (L))
        {
            for (int a = 0; a < 3; ++a) for (int b = 0; b < a; ++b) L[a][b] = 0.0f;   // keep forward links only
            topoSort (L);
        }
        int active = 0;
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) { link[a][b] = L[a][b]; if (L[a][b] > 0.001f) active |= 1 << (a * 3 + b); }
        activeLinks = active; droppedLinks = enabled & ~active;
    }
    bool topoSort (const float (&L)[3][3])
    {
        int indeg[3] {}; bool done[3] {};
        for (int a = 0; a < 3; ++a) for (int b = 0; b < 3; ++b) if (L[a][b] > 0.001f) ++indeg[b];
        for (int k = 0; k < 3; ++k)
        {
            int pick = -1;
            for (int v = 0; v < 3; ++v) if (! done[v] && indeg[v] == 0) { pick = v; break; }
            if (pick < 0) return false;
            done[pick] = true; order[k] = pick;
            for (int b = 0; b < 3; ++b) if (L[pick][b] > 0.001f) --indeg[b];
        }
        return true;
    }

    double sampleRate = 48000.0;
    SynthParams cur;
    std::array<ZedModule, kNumZedModules> modules;
    Smoother bendSm, cutSm;
    std::array<Smoother, 3> morphSm;
    std::array<std::array<Smoother, 3>, 3> linkSm;
    float link[3][3] {};
    int order[3] { 0, 1, 2 };
    Lfo vib; float vibDepth = 0.0f;
    DcBlock dcL, dcR;
    float bufL[3][32] {}, bufR[3][32] {}, inL[32] {}, inR[32] {};
};
} // namespace bby
