// BABYAGA — Mpe.h
// Per-voice MPE expression. The synth keeps one MpeState (per-channel bend,
// pressure and slide, plus polyphonic aftertouch per note); every voice owns a
// VoiceMpe that follows the controls of *its own* channel/note, so two notes
// held at the same time can bend, swell and brighten independently.
// Index 0 is the "global" slot: non-MPE playing and the zone master channel.
#pragma once
#include "../SynthParams.h"
#include "VoicePool.h"
#include <array>

namespace bby
{
struct MpeState
{
    std::array<float, 17> bend {}, pressure {}, slide {};   // bend −1..+1, others 0..1
    std::array<float, 128> polyAt {};
    const MpeParams* prm = nullptr;
    void reset() { bend.fill (0.0f); pressure.fill (0.0f); slide.fill (0.0f); polyAt.fill (0.0f); }

    /** MIDI channel (1..16) → expression slot (0 = global / master, 1..16 = member channel). */
    int slotFor (int channel) const
    {
        if (prm == nullptr || ! prm->on) return 0;
        const int m = std::clamp (prm->members, 1, 15);
        if (prm->zone == 0) return channel >= 2 && channel <= 1 + m ? channel : 0;
        return channel <= 15 && channel >= 16 - m ? channel : 0;
    }
};

struct VoiceExpr { float pitch = 0.0f, amp = 1.0f, cut = 0.0f, vib = 0.0f, wave = 0.0f, reso = 0.0f; };

inline void applyMpeDim (VoiceExpr& e, const MpeDim& d, float x)
{
    if (d.dest == MpeOff || std::abs (d.amount) < 1.0e-5f) return;
    const float c = mpeCurve (x, d.curve), a = std::clamp (d.amount, -1.0f, 1.0f);
    switch (d.dest)
    {
        case MpeAmp:     e.amp *= a > 0.0f ? (1.0f - a) + a * c : std::max (0.0f, 1.0f + a * c); break;
        case MpeCutoff:  e.cut  += a * c * 4.0f;  break;     // octaves
        case MpePitch:   e.pitch += a * c * 12.0f; break;    // semitones
        case MpeVibrato: e.vib  += std::abs (a) * c * 0.8f; break;
        case MpeWave:    e.wave += a * c * 0.5f;  break;
        case MpeReso:    e.reso += a * c * 0.5f;  break;
        default: break;
    }
}

/** Per-voice follower: smooths the expression targets of the voice's own channel. */
struct VoiceMpe
{
    const MpeState* st = nullptr;
    int slot = 0, note = 60;
    float vel = 1.0f, sr = 48000.0f, vibPh = 0.0f;
    VoiceExpr cur;

    VoiceExpr target() const
    {
        VoiceExpr e;
        if (st == nullptr || st->prm == nullptr) return e;
        const auto& p = *st->prm;
        const auto s = (size_t) std::clamp (slot, 0, 16);
        const float press = std::max (st->pressure[s], st->polyAt[(size_t) std::clamp (note, 0, 127)]);
        applyMpeDim (e, p.pressure, press);
        applyMpeDim (e, p.slide, st->slide[s]);
        applyMpeDim (e, p.strike, vel);
        if (p.on && slot > 0) e.pitch += st->bend[s] * p.bendRange;
        return e;
    }
    void start (const NoteInfo& n, double sampleRate)
    {
        sr = (float) sampleRate; slot = n.expr; note = n.srcNote >= 0 ? n.srcNote : n.note; vel = n.velocity;
        cur = target(); vibPh = 0.0f;
    }
    /** Advance by `samples` (control rate). */
    void update (int samples)
    {
        const VoiceExpr t = target();
        const float ms = 1.0f + (st && st->prm ? st->prm->smoothing : 0.3f) * 39.0f;
        const float k = 1.0f - std::exp (-(float) samples / (ms * 0.001f * sr));
        cur.pitch += (t.pitch - cur.pitch) * k; cur.amp += (t.amp - cur.amp) * k; cur.cut += (t.cut - cur.cut) * k;
        cur.vib += (t.vib - cur.vib) * k; cur.wave += (t.wave - cur.wave) * k; cur.reso += (t.reso - cur.reso) * k;
        vibPh += 5.5f * (float) samples / sr; if (vibPh >= 1.0f) vibPh -= 1.0f;
    }
    float pitchNow() const { return cur.pitch + (cur.vib > 1.0e-5f ? cur.vib * std::sin (6.2831853f * vibPh) : 0.0f); }
    bool neutral() const { return std::abs (cur.pitch) < 1.0e-5f && std::abs (cur.amp - 1.0f) < 1.0e-5f && std::abs (cur.cut) < 1.0e-4f && cur.vib < 1.0e-5f; }
};
} // namespace bby
