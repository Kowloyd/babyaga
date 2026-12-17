// BABYAGA — DelayReverb.h
// Stereo delay (STEREO · PING-PONG · DUAL · MONO, tempo sync, filtered and saturated feedback,
// tape-style modulation, M/S width) and an 8-line feedback-delay-network reverb (pre-delay,
// early reflections, input diffusion, Hadamard mixing, frequency-dependent decay, modulation,
// width, low/high cut). Neither adds latency.
#pragma once
#include "../core/DspCommon.h"
#include "../core/Filters.h"
#include <vector>

namespace bby
{
// ======================================================================== delay
enum DelayMode : int { DelayStereo = 0, DelayPingPong, DelayDual, DelayMono, DelayModeCount };
inline const char* delayModeName (int m) { static const char* n[] { "STEREO", "PING-PONG", "DUAL", "MONO" }; return n[std::clamp (m, 0, 3)]; }

struct DelayParams
{
    bool  on = false;
    int   mode = DelayStereo;
    bool  sync = true;
    float timeMs = 375.0f;    // 1..2000 ms (free)
    int   division = 3;       // kSyncDivisions index (3 = dotted 1/8)
    float feedback = 0.4f;    // 0..1
    float mix = 0.35f;        // 0..1
    float width = 1.0f;       // 0..1
    float lowCut = 120.0f;    // Hz, in the feedback path
    float highCut = 6500.0f;  // Hz, in the feedback path
    float modDepth = 0.15f;   // 0..1 (≈ 0–4 ms)
    float modRate = 0.35f;    // Hz
};

/** Simple circular buffer with cubic (Hermite) fractional read. */
class FracDelay
{
public:
    void allocate (int n) { int s = 1; while (s < n + 4) s <<= 1; buf.assign ((size_t) s, 0.0f); mask = s - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float read (float d) const noexcept
    {
        d = clampf (d, 1.0f, (float) (mask - 4));
        const float rp = (float) w - d;            // read-before-write: d samples after the push
        const int i = (int) std::floor (rp); const float f = rp - (float) i;
        auto at = [&] (int k) { return buf[(size_t) ((i + k) & mask)]; };
        const float y0 = at (-1), y1 = at (0), y2 = at (1), y3 = at (2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    inline float readInt (int d) const noexcept { return buf[(size_t) ((w - 1 - d) & mask)]; }
    int size() const { return mask + 1; }
private:
    std::vector<float> buf; int mask = 0, w = 0;
};

class StereoDelay
{
public:
    static constexpr double kMaxSeconds = 4.0;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int n = (int) (kMaxSeconds * sr) + 64;
        dl[0].allocate (n); dl[1].allocate (n);
        for (int c = 0; c < 2; ++c) { lc[c].prepare (sr); hc[c].prepare (sr); }
        timeSm[0].prepare (sr, 120.0f); timeSm[1].prepare (sr, 120.0f);
        timeSm[0].reset (0.375f * (float) sr); timeSm[1].reset (0.375f * (float) sr);
        fbSm.prepare (sr, 30.0f); mixSm.prepare (sr, 30.0f);
    }
    void reset() { dl[0].clear(); dl[1].clear(); primed = false; }

    /** send mode: wet × MIX into out (overwritten). insert mode: dry + wet × MIX. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const DelayParams& p, double bpm, bool insert)
    {
        const float maxD = (float) (kMaxSeconds * sr) - 8.0f;
        float tSamples = p.sync ? (float) (kSyncDivisions[(size_t) std::clamp (p.division, 0, 11)] * 60.0 / std::max (1.0, bpm) * sr)
                                : clampf (p.timeMs, 1.0f, 2000.0f) * 0.001f * (float) sr;
        tSamples = clampf (tSamples, 8.0f, maxD);
        const float tR = p.mode == DelayDual ? tSamples * 0.75f : tSamples;
        if (! primed) { timeSm[0].reset (tSamples); timeSm[1].reset (tR); primed = true; }   // exact time from the first sample
        timeSm[0].set (tSamples); timeSm[1].set (tR);                                         // later changes glide like tape
        fbSm.set (clampf (p.feedback, 0.0f, 1.0f) * 0.98f);
        mixSm.set (clampf (p.mix, 0.0f, 1.0f));
        for (int c = 0; c < 2; ++c) { lc[c].set (clampf (p.lowCut, 20.0f, 2000.0f), 0.1f); hc[c].set (clampf (p.highCut, 800.0f, 20000.0f), 0.1f); }
        lfoInc = clampf (p.modRate, 0.01f, 10.0f) / (float) sr;
        const float depth = clampf (p.modDepth, 0.0f, 1.0f) * 0.004f * (float) sr;
        const float width = clampf (p.width, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            lfo += lfoInc; if (lfo >= 1.0f) lfo -= 1.0f;
            const float mL = std::sin (kTwoPi * lfo) * depth, mR = std::cos (kTwoPi * lfo) * depth;
            const float dL = timeSm[0].next() + mL + depth, dR = timeSm[1].next() + mR + depth;
            const float fb = fbSm.next(), mix = mixSm.next();
            float yL = dl[0].read (dL), yR = dl[1].read (dR);

            // feedback path: band-limited and softly saturated (no runaway, analogue-ish repeats)
            const float fL = softSat (hc[0].lp (lc[0].hp (yL))) * fb;
            const float fR = softSat (hc[1].lp (lc[1].hp (yR))) * fb;
            float xL = inL[i], xR = inR[i];
            switch (p.mode)
            {
                case DelayPingPong: { const float mono = 0.5f * (xL + xR); dl[0].push (mono + fR); dl[1].push (fL); break; }
                case DelayMono:     { const float mono = 0.5f * (xL + xR); dl[0].push (mono + fL); dl[1].push (mono + fL); yR = yL; break; }
                default:            dl[0].push (xL + fL); dl[1].push (xR + fR); break;
            }
            // M/S width on the wet signal
            const float mid = 0.5f * (yL + yR), side = 0.5f * (yL - yR) * width;
            yL = mid + side; yR = mid - side;
            if (insert) { outL[i] = xL + yL * mix; outR[i] = xR + yR * mix; }   // insert: dry passes, MIX = wet level
            else        { outL[i] = yL * mix; outR[i] = yR * mix; }
        }
    }

private:
    static inline float softSat (float x) noexcept { const float a = std::abs (x); return a < 0.7f ? x : std::copysign (0.7f + 0.3f * fastTanh ((a - 0.7f) / 0.3f), x); }
    double sr = 48000.0;
    FracDelay dl[2];
    Svf lc[2], hc[2];
    Smoother timeSm[2], fbSm, mixSm;
    float lfo = 0.0f, lfoInc = 0.0f;
    bool primed = false;
};

// ======================================================================= reverb
struct ReverbParams
{
    bool  on = false;
    float decay = 2.5f;       // RT60 seconds 0.2..20
    float preDelay = 20.0f;   // ms 0..250
    float size = 0.6f;        // 0..1
    float damping = 0.45f;    // 0..1
    float diffusion = 0.7f;   // 0..1
    float width = 1.0f;       // 0..1
    float early = 0.35f;      // early reflections level 0..1
    float lowCut = 80.0f;     // Hz on the wet output
    float highCut = 12000.0f; // Hz on the wet output
    float mix = 0.3f;         // 0..1
};

class FdnReverb
{
public:
    static constexpr int kLines = 8;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float k = (float) (sr / 44100.0);
        pre.allocate ((int) (0.26 * sr) + 16);
        er.allocate ((int) (0.12 * sr * 1.6) + 16);
        for (int i = 0; i < kLines; ++i) lines[i].allocate ((int) (kBase[i] * k * 1.8f) + 64);
        for (int i = 0; i < 4; ++i) diff[i].allocate ((int) (kDiff[i] * k * 1.6f) + 16);
        for (int c = 0; c < 2; ++c) { lc[c].prepare (sr); hc[c].prepare (sr); }
        for (auto& d : damp) d.reset();
        mixSm.prepare (sr, 30.0f);
    }
    void reset()
    {
        pre.clear(); er.clear();
        for (auto& l : lines) l.clear();
        for (auto& d : diff) d.clear();
        for (auto& d : damp) d.reset();
        for (auto& v : state) v = 0.0f;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const ReverbParams& p, bool insert)
    {
        const float k = (float) (sr / 44100.0);
        const float size = 0.45f + clampf (p.size, 0.0f, 1.0f) * 1.2f;
        const float rt = clampf (p.decay, 0.2f, 20.0f);
        float len[kLines];
        for (int i = 0; i < kLines; ++i)
        {
            len[i] = kBase[i] * k * size;
            gain[i] = std::pow (10.0f, -3.0f * len[i] / ((float) sr * rt));       // RT60 per line
        }
        const float dampHz = 20000.0f * std::pow (0.07f, clampf (p.damping, 0.0f, 1.0f));
        for (auto& d : damp) d.setCutoff (dampHz, sr);
        const float g = clampf (p.diffusion, 0.0f, 1.0f) * 0.72f;
        const float preD = clampf (p.preDelay, 0.0f, 250.0f) * 0.001f * (float) sr;
        for (int c = 0; c < 2; ++c) { lc[c].set (clampf (p.lowCut, 20.0f, 1000.0f), 0.1f); hc[c].set (clampf (p.highCut, 1000.0f, 20000.0f), 0.1f); }
        mixSm.set (clampf (p.mix, 0.0f, 1.0f));
        const float width = clampf (p.width, 0.0f, 1.0f), erLevel = clampf (p.early, 0.0f, 1.0f);

        for (int s = 0; s < n; ++s)
        {
            const float mono = 0.5f * (inL[s] + inR[s]);
            pre.push (mono);
            float x = preD > 1.0f ? pre.read (preD) : mono;

            // early reflections: 8 taps, alternating sides, scaled by SIZE
            er.push (x);
            float eL = 0.0f, eR = 0.0f;
            for (int t = 0; t < 8; ++t)
            {
                const float v = er.read (kEr[t] * 0.001f * (float) sr * size) * kErGain[t];
                if (t & 1) eR += v; else eL += v;
            }

            // input diffusion: four series all-passes
            for (int d = 0; d < 4; ++d)
            {
                const float delayed = diff[d].read (kDiff[d] * k * size);
                const float v = x + g * delayed;
                diff[d].push (v);
                x = delayed - g * v;
            }

            // FDN: read lines (two of them gently modulated), damp, Hadamard mix, feed back
            modPh += 0.7f / (float) sr; if (modPh >= 1.0f) modPh -= 1.0f;
            float y[kLines];
            for (int i = 0; i < kLines; ++i)
            {
                float d = len[i];
                if (i == 1) d += std::sin (kTwoPi * modPh) * 6.0f * k;
                if (i == 6) d += std::cos (kTwoPi * modPh * 1.3f) * 5.0f * k;
                y[i] = damp[i].lp (lines[i].read (d));
            }
            hadamard8 (y);
            for (int i = 0; i < kLines; ++i) lines[i].push (y[i] * gain[i] + x * (i & 1 ? -0.35f : 0.35f));

            float wl = (y[0] + y[2] + y[4] + y[6]) * 0.5f + eL * erLevel * 0.6f;
            float wr = (y[1] + y[3] + y[5] + y[7]) * 0.5f + eR * erLevel * 0.6f;
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
            wl = hc[0].lp (lc[0].hp (mid + side)); wr = hc[1].lp (lc[1].hp (mid - side));
            const float mix = mixSm.next();
            if (insert) { outL[s] = inL[s] + wl * mix; outR[s] = inR[s] + wr * mix; }
            else        { outL[s] = wl * mix; outR[s] = wr * mix; }
        }
    }

private:
    static inline void hadamard8 (float* v) noexcept
    {
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; ++j) { const float a = v[j], b = v[j + h]; v[j] = a + b; v[j + h] = a - b; }
        for (int i = 0; i < 8; ++i) v[i] *= 0.35355339f;   // 1/√8 → energy-preserving
    }

    static constexpr float kBase[kLines] { 1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116 };   // samples @ 44.1 kHz
    static constexpr float kDiff[4] { 142, 107, 379, 277 };
    static constexpr float kEr[8] { 7.1f, 11.3f, 17.9f, 23.2f, 31.7f, 41.3f, 53.9f, 67.1f };      // ms
    static constexpr float kErGain[8] { 0.85f, 0.78f, 0.7f, 0.62f, 0.52f, 0.44f, 0.36f, 0.28f };

    double sr = 48000.0;
    FracDelay pre, er, lines[kLines], diff[4];
    OnePole damp[kLines];
    Svf lc[2], hc[2];
    Smoother mixSm;
    float gain[kLines] {}, state[kLines] {}, modPh = 0.0f;
};
} // namespace bby
