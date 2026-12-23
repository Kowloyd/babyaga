// BABYAGA — PatchMatrix.h
// Global patch matrix: mixes the eight EJCH source buses, the three ZED module
// outputs and the looper playback into the destinations
//   ZED module inputs · FIELD resonator · LOOPER input · OUTPUT.
// Every gain is ramped per block (click-free). Inputs to a destination are
// soft-limited (signal-level management); destinations only ever feed the
// output, so the matrix cannot form an audio feedback loop.
#pragma once
#include "SynthParams.h"
#include "core/Filters.h"
#include <vector>

namespace bby
{
/** FIELD — resonant "electromagnetic field" processor (LP / BP / HP state-variable or tuned comb). */
class FieldResonator
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        for (auto& f : svf) f.prepare (sr);
        for (auto& b : comb) b.assign (4096, 0.0f);
        w = 0; dcL.prepare (sr); dcR.prepare (sr); lpL = lpR = 0.0f;
    }
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const PatchParams& p)
    {
        const float hz = 30.0f * std::pow (400.0f, clampf (p.fieldFreq, 0.0f, 1.0f));   // 30 Hz … 12 kHz
        const float res = clampf (p.fieldRes, 0.0f, 1.0f);
        const float lvl = clampf (p.fieldLevel, 0.0f, 1.0f);
        if (p.fieldType == FieldComb)
        {
            const float d = clampf ((float) sampleRate / hz, 2.0f, 4000.0f);
            const float fb = 0.5f + res * 0.47f;           // < 1 → always stable
            for (int i = 0; i < n; ++i)
            {
                const float yl = read (0, d), yr = read (1, d * 1.003f);
                lpL += (yl - lpL) * 0.5f; lpR += (yr - lpR) * 0.5f;   // damping in the loop
                comb[0][(size_t) w] = fastTanh (inL[i] + lpL * fb);
                comb[1][(size_t) w] = fastTanh (inR[i] + lpR * fb);
                w = (w + 1) & 4095;
                outL[i] += dcL.process (yl) * lvl * (1.0f - fb * 0.6f);
                outR[i] += dcR.process (yr) * lvl * (1.0f - fb * 0.6f);
            }
            return;
        }
        svf[0].set (hz, res * 0.95f); svf[1].set (hz * 1.004f, res * 0.95f);
        const float makeup = p.fieldType == FieldBand ? 1.0f + res * 1.5f : 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const auto a = svf[0].process (inL[i]), b = svf[1].process (inR[i]);
            const float l = p.fieldType == FieldLow ? a.lp : p.fieldType == FieldHigh ? a.hp : a.bp;
            const float r = p.fieldType == FieldLow ? b.lp : p.fieldType == FieldHigh ? b.hp : b.bp;
            outL[i] += fastTanh (l * makeup) * lvl;
            outR[i] += fastTanh (r * makeup) * lvl;
        }
    }
private:
    float read (int c, float d) const
    {
        float rp = (float) w - d; if (rp < 0.0f) rp += 4096.0f;
        const int i = (int) rp; const float f = rp - (float) i;
        return lerp (comb[c][(size_t) (i & 4095)], comb[c][(size_t) ((i + 1) & 4095)], f);
    }
    double sampleRate = 48000.0;
    Svf svf[2];
    std::vector<float> comb[2];
    int w = 0; float lpL = 0.0f, lpR = 0.0f;
    DcBlock dcL, dcR;
};

/** Block-ramped gain table for the matrix (previous block value → current). */
struct PatchGains
{
    float prev[kPatchSources][kPatchDests] {};
    float cur[kPatchSources][kPatchDests] {};
    bool primed = false;
    void update (const SynthParams& p)
    {
        for (int s = 0; s < kPatchSources; ++s)
            for (int d = 0; d < kPatchDests; ++d)
            {
                prev[s][d] = cur[s][d];
                cur[s][d] = patchCellValid (s, d) ? clampf (p.patch.send[s][d], 0.0f, 1.0f) : 0.0f;
            }
        // EJCH sources reach the output only through their OUT cell; looper playback likewise
        if (! primed) { std::copy (&cur[0][0], &cur[0][0] + kPatchSources * kPatchDests, &prev[0][0]); primed = true; }
    }
    bool active (int s, int d) const { return cur[s][d] > 1.0e-5f || prev[s][d] > 1.0e-5f; }
    /** dst += ramp(g) · src over n samples. */
    void mixInto (int s, int d, const float* srcL, const float* srcR, float* dL, float* dR, int n, float scale = 1.0f) const
    {
        if (! active (s, d)) return;
        const float g0 = prev[s][d] * scale, g1 = cur[s][d] * scale;
        const float inc = n > 0 ? (g1 - g0) / (float) n : 0.0f;
        float g = g0;
        for (int i = 0; i < n; ++i) { g += inc; dL[i] += srcL[i] * g; dR[i] += srcR[i] * g; }
    }
};

/** Soft limit a destination input: unity below ~0.7, smooth ceiling at ±1.5. */
inline void limitInput (float* L, float* R, int n)
{
    for (int i = 0; i < n; ++i)
    {
        if (std::abs (L[i]) > 0.7f) L[i] = (L[i] > 0 ? 1.0f : -1.0f) * (0.7f + 0.8f * fastTanh ((std::abs (L[i]) - 0.7f) / 0.8f));
        if (std::abs (R[i]) > 0.7f) R[i] = (R[i] > 0 ? 1.0f : -1.0f) * (0.7f + 0.8f * fastTanh ((std::abs (R[i]) - 0.7f) / 0.8f));
    }
}
} // namespace bby
