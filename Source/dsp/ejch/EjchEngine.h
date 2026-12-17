// BABYAGA — EjchEngine.h
// ENGINE ONE · EJCH — electromagnetic engine.
//   10-voice pool; every voice carries the six EM modules, the Texture
//   Generator and the Hybrid PM generator. Module clocks, morph weights and
//   per-module gains/pans are computed once per sample at engine level and
//   shared by all voices (tempo-coherent pulsing across chords).
//   A dedicated drone voice implements the SELF-OSCILLATOR.
#pragma once
#include "EmSources.h"
#include "TextureGenerator.h"
#include "HybridModel.h"
#include "../core/VoicePool.h"
#include "../core/Oscillator.h"
#include "../SynthParams.h"

namespace bby
{
struct EjchShared
{
    std::array<EmCtx, kNumEmModules> ctx;       // f0 filled per voice
    std::array<float, kNumEmModules> gainL {}, gainR {};
    std::array<float, kNumEmModules> tuneRatio {};
    float texPhase = 0.0f; bool texTrig = false; float texLfo = 0.0f;
    float texRatio = 1.0f, hybRatio = 1.0f;
    float pitchOffset = 0.0f;                     // bend + ribbon, semitones
    const SynthParams* p = nullptr;
};

class EjchVoice
{
public:
    void prepare (double sr, uint32_t voiceSeed)
    {
        sampleRate = sr; seed = voiceSeed;
        for (auto& s : em) s.prepare (sr);
        tex.prepare (sr); hyb.prepare (sr); env.prepare (sr);
        resetState();
    }

    void start (const NoteInfo& n, float fromNote, bool)
    {
        const auto& m = *params;
        note = n; vel = 0.25f + 0.75f * n.velocity; mask = n.mask;
        const float start = m.ejch.glideOn ? fromNote + m.ejch.glidePitch : (float) n.note;
        glide.set (start, (float) n.note, m.ejch.glideOn ? m.ejch.glideTime : 0.0f, sampleRate);
        if (! env.isActive() && ! hyb.isActive()) resetState();
        env.noteOn(); hyb.noteOn();
    }
    void release() { env.noteOff(); hyb.noteOff(); }
    void steal()   { env.kill(); hyb.kill(); }
    bool isActive() const    { return env.isActive() || hyb.isActive(); }
    bool isReleasing() const { return env.isReleasing(); }
    void setGlideTarget (float n, float seconds) { glide.set (glide.cur, n, seconds, sampleRate); }

    const SynthParams* params = nullptr;

    /** L/R: full voice output. tL/tR: only the sources in `tapMask` (looper input). */
    inline void render (EjchShared& sh, float& L, float& R, float& tL, float& tR, uint8_t tapMask) noexcept
    {
        L = R = tL = tR = 0.0f;
        if (! isActive()) return;
        const auto& p = *sh.p;
        env.setParams (p.ejch.env);
        const float e = env.next() * vel;
        const float baseHz = midiToHz (glide.next() + sh.pitchOffset);

        if (e > 1.0e-6f)
        {
            for (int i = 0; i < kNumEmModules; ++i)
            {
                if (! (mask & (1u << i))) continue;
                if (sh.gainL[(size_t) i] + sh.gainR[(size_t) i] < 1.0e-5f) continue;
                EmCtx c = sh.ctx[(size_t) i];
                c.f0 = clampf (baseHz * sh.tuneRatio[(size_t) i], 8.0f, 18000.0f);
                float l, r; em[(size_t) i].render (p.em[(size_t) i].model, c, l, r);
                l *= sh.gainL[(size_t) i]; r *= sh.gainR[(size_t) i];
                L += l; R += r;
                if (tapMask & (1u << i)) { tL += l; tR += r; }
            }
            if (p.texture.on && (mask & 0x40))
            {
                float l, r;
                tex.render (p.texture, clampf (baseHz * sh.texRatio, 8.0f, 16000.0f), sh.texPhase, sh.texTrig, sh.texLfo, l, r);
                L += l * p.texture.volume; R += r * p.texture.volume;
                if (tapMask & 0x40) { tL += l * p.texture.volume; tR += r * p.texture.volume; }
            }
            L *= e; R *= e; tL *= e; tR *= e;
        }
        if (p.hybrid.on && (mask & 0x80))
        {
            float l, r; hyb.render (p.hybrid, baseHz * sh.hybRatio, l, r);
            L += l * vel; R += r * vel;
            if (tapMask & 0x80) { tL += l * vel; tR += r * vel; }
        }
    }

private:
    void resetState()
    {
        for (int i = 0; i < kNumEmModules; ++i) em[(size_t) i].reset (seed * 13u + (uint32_t) i * 101u + 1u);
        tex.reset (seed + 3u); hyb.reset (seed + 7u);
        seed = seed * 1664525u + 1013904223u;     // each note gets fresh noise
    }
    double sampleRate = 48000.0;
    uint32_t seed = 1;
    NoteInfo note; float vel = 1.0f; uint8_t mask = 0xFF;
    Glide glide;
    Adsr env;
    std::array<EmSource, kNumEmModules> em;
    TextureGenerator tex;
    HybridModel hyb;
};

class EjchEngine
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        uint32_t s = 1;
        for (auto& v : pool.voices) { v.params = &cur; v.prepare (sr, s++ * 7919u); }
        drone.params = &cur; drone.prepare (sr, 99991u);
        for (auto& g : sgL) g.prepare (sr, 30.0f);
        for (auto& g : sgR) g.prepare (sr, 30.0f);
        bendSm.prepare (sr, 8.0f);
        dcL.prepare (sr); dcR.prepare (sr);
    }

    void setParams (const SynthParams& p) { cur = p; }

    void noteOn (const NoteInfo& n)
    {
        pool.noteOn (n);
        if (cur.ejch.selfOsc) { droneNote = n.note; droneFollow = true; }
    }
    void noteOff (int note, int tag = 0) { pool.noteOff (note, tag); }
    void sustain (bool on)  { pool.setSustain (on); }
    void allNotesOff()      { pool.allNotesOff(); drone.release(); droneRunning = false; }
    void setPitchOffset (float semis) { bendSm.set (semis); }

    /** MIDI note the self-oscillator currently sounds (for MIDI OUT), −1 if none. */
    int selfOscMidiNote() const { return droneRunning ? currentDroneNote : -1; }
    int activeVoices() const { return pool.activeCount() + (droneRunning ? 1 : 0); }

    /** Render `n` samples starting at transport position `ppq` (already offset for this segment).
        If tapL/tapR are given, the sources in `tapMask` are also summed there (looper input, pre-volume). */
    void render (float* outL, float* outR, int n, const Transport& t, double ppq,
                 float* tapL = nullptr, float* tapR = nullptr, uint8_t tapMask = 0)
    {
        pool.servicePending();
        computeBlockTargets();
        updateDrone (t, ppq);

        const double ppqInc = t.ppqPerSample();
        const bool tempoLocked = t.playing;
        sh.p = &cur;

        for (int i = 0; i < n; ++i)
        {
            const double q = ppq + ppqInc * i;
            // ---- module clocks (sample-accurate when the host is playing) ----
            for (int m = 0; m < kNumEmModules; ++m)
                advanceClock (cur.em[(size_t) m].sync, cur.em[(size_t) m].rate, tempoLocked, q, t.bpm,
                              clockPh[(size_t) m], sh.ctx[(size_t) m]);
            {
                EmCtx tc; advanceClock (cur.texture.sync, cur.texture.density, tempoLocked, q, t.bpm, texPh, tc);
                sh.texPhase = tc.clockPhase; sh.texTrig = tc.clockTrig;
                texLfo.setRate (0.15f + cur.texture.modulation * 6.0f, sampleRate);
                sh.texLfo = texLfo.next();
            }
            for (int m = 0; m < kNumEmModules; ++m) { sh.gainL[(size_t) m] = sgL[(size_t) m].next(); sh.gainR[(size_t) m] = sgR[(size_t) m].next(); }
            sh.pitchOffset = bendSm.next();

            if (droneRetrig && clockFor (droneClockPh, cur.ejch.selfRate, tempoLocked, q, t.bpm)) { drone.release(); drone.start ({ currentDroneNote, 0.9f, 1 }, (float) currentDroneNote, true); }

            float L = 0.0f, R = 0.0f, TL = 0.0f, TR = 0.0f, l, r, tl, tr;
            for (auto& v : pool.voices) { v.render (sh, l, r, tl, tr, tapMask); L += l; R += r; TL += tl; TR += tr; }
            if (droneRunning || drone.isActive()) { drone.render (sh, l, r, tl, tr, tapMask); L += l; R += r; TL += tl; TR += tr; }
            if (tapL != nullptr) { tapL[i] += TL * 0.5f; tapR[i] += TR * 0.5f; }

            const float vol = cur.ejch.volume;
            outL[i] += dcL.process (L) * vol * 0.5f;
            outR[i] += dcR.process (R) * vol * 0.5f;
        }
    }

private:
    void computeBlockTargets()
    {
        // ---- six-way BLEND/MORPH: triangular windows whose width grows with SPREAD, equal-power normalised
        const float pos = clampf (cur.ejch.morph, 0.0f, 5.0f);
        const float width = 0.75f + cur.ejch.spread * 5.25f;
        std::array<float, kNumEmModules> w {}; float sumSq = 0.0f;
        for (int i = 0; i < kNumEmModules; ++i)
        {
            w[(size_t) i] = std::max (0.0f, 1.0f - std::abs (pos - (float) i) / width);
            sumSq += w[(size_t) i] * w[(size_t) i];
        }
        const float norm = sumSq > 0.0f ? 1.0f / std::sqrt (sumSq) : 0.0f;
        for (int i = 0; i < kNumEmModules; ++i)
        {
            const auto& m = cur.em[(size_t) i];
            const float g = m.on ? w[(size_t) i] * norm * m.level : 0.0f;
            const float pan = clampf (m.pan, -1.0f, 1.0f);
            const float a = (pan + 1.0f) * kPi * 0.25f;                      // equal-power pan
            sgL[(size_t) i].set (g * std::cos (a) * 1.4142f);
            sgR[(size_t) i].set (g * std::sin (a) * 1.4142f);
            sh.tuneRatio[(size_t) i] = semisToRatio (m.tune);
        }
        sh.texRatio = std::exp2 ((cur.texture.freq - 0.5f) * 6.0f) * semisToRatio (std::round (cur.texture.tune));
        sh.hybRatio = semisToRatio (cur.hybrid.tune);
    }

    static float rateToHz (float rate) { return 0.1f * std::pow (400.0f, clampf (rate, 0.0f, 1.0f)); }
    static int   rateToDivision (float rate) { return std::clamp ((int) (rate * 11.99f), 0, 11); }

    void advanceClock (bool sync, float rate, bool tempoLocked, double ppq, double bpm, float& phase, EmCtx& c)
    {
        float hz;
        if (sync)
        {
            const float div = kSyncDivisions[(size_t) rateToDivision (rate)];
            hz = (float) (bpm / 60.0) / div;
            if (tempoLocked)
            {
                const double x = ppq / div;
                const float np = (float) (x - std::floor (x));
                c.clockTrig = np < phase;
                phase = np;
                c.clockPhase = phase; c.clockHz = hz; c.sr = (float) sampleRate;
                return;
            }
        }
        else hz = rateToHz (rate);
        phase += hz / (float) sampleRate;
        c.clockTrig = phase >= 1.0f;
        if (c.clockTrig) phase -= 1.0f;
        c.clockPhase = phase; c.clockHz = hz; c.sr = (float) sampleRate;
    }
    bool clockFor (float& phase, float rate, bool locked, double ppq, double bpm)
    {
        EmCtx c; advanceClock (true, rate, locked, ppq, bpm, phase, c); return c.clockTrig;
    }

    void updateDrone (const Transport&, double)
    {
        const auto& e = cur.ejch;
        if (! e.selfOsc)
        {
            if (droneRunning) { drone.release(); droneRunning = false; }
            droneFollow = false;
            return;
        }
        float noteF;
        if (droneFollow) noteF = (float) droneNote;
        else
        {
            const float hz = 20.0f * std::pow (200.0f, clampf (e.selfFreq, 0.0f, 1.0f));
            noteF = 69.0f + 12.0f * std::log2 (hz / 440.0f);
        }
        if (e.selfQuantize) noteF = std::round (noteF);
        const int midiNote = std::clamp ((int) std::lround (noteF), 0, 127);
        if (! droneRunning)
        {
            drone.start ({ midiNote, 0.9f, 1 }, noteF, false);
            droneRunning = true;
        }
        else if (midiNote != currentDroneNote || ! e.selfQuantize)
            drone.setGlideTarget (noteF, e.selfQuantize ? 0.02f : 0.08f);
        currentDroneNote = midiNote;
        droneRetrig = e.selfSync;
    }

    double sampleRate = 48000.0;
    SynthParams cur;
    VoicePool<EjchVoice> pool;
    EjchVoice drone;
    bool droneRunning = false, droneFollow = false, droneRetrig = false;
    int droneNote = 60, currentDroneNote = -1;
    float droneClockPh = 0.0f;
    EjchShared sh;
    std::array<float, kNumEmModules> clockPh {};
    float texPh = 0.0f;
    Lfo texLfo;
    std::array<Smoother, kNumEmModules> sgL, sgR;
    Smoother bendSm;
    DcBlock dcL, dcR;
};
} // namespace bby
