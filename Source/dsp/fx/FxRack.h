// BABYAGA — FxRack.h
// Master effects: DISTORTION · SATURATION · DELAY · REVERB.
//   SEND mode (default): each effect is an aux bus fed by the EJCH and ZED send knobs; returns are
//                        added to the dry mix (MIX = return level; for distortion/saturation MIX is
//                        the wet/clean blend inside the bus).
//   INSERT mode:         the whole mix runs through DIST → SAT → DELAY → REVERB in series
//                        (sends are ignored; MIX = wet amount of each stage).
// All four are zero-latency (IIR oversampling for the non-linear stages).
#pragma once
#include "Distortion.h"
#include "DelayReverb.h"
#include <vector>

namespace bby
{
enum FxIndex : int { FxDelay = 0, FxReverb, FxDist, FxSat, FxCount };

struct FxParams
{
    int   mode = 0;                       // 0 SEND · 1 INSERT
    float sendEjch[FxCount] { 0.2f, 0.25f, 0.0f, 0.0f };
    float sendZed[FxCount]  { 0.2f, 0.25f, 0.0f, 0.0f };
    DelayParams delay;
    ReverbParams reverb;
    DistortionParams dist;
    SaturationParams sat;
};

class FxRack
{
public:
    void prepare (double sr, int maxBlock)
    {
        delay.prepare (sr); reverb.prepare (sr); dist.prepare (sr); sat.prepare (sr);
        for (auto* v : { &bL, &bR, &tL, &tR }) v->assign ((size_t) maxBlock, 0.0f);
        for (int k = 0; k < FxCount; ++k) { sE[k].prepare (sr, 25.0f); sZ[k].prepare (sr, 25.0f); ret[k].prepare (sr, 40.0f); }
    }

    /** E = EJCH bus, Z = ZED bus → out (overwritten). */
    void process (const float* eL, const float* eR, const float* zL, const float* zR, float* outL, float* outR, int n,
                  const FxParams& p, double bpm)
    {
        n = std::min (n, (int) bL.size());
        for (int i = 0; i < n; ++i) { outL[i] = eL[i] + zL[i]; outR[i] = eR[i] + zR[i]; }

        if (p.mode == 1)
        {   // ---- INSERT: series chain on the full mix
            if (p.dist.on) dist.process (outL, outR, n, p.dist);
            if (p.sat.on)  sat.process (outL, outR, n, p.sat);
            if (p.delay.on != insertDelayOn) { insertDelayOn = p.delay.on; if (p.delay.on) delay.reset(); }
            if (p.delay.on)  { std::copy (outL, outL + n, tL.begin()); std::copy (outR, outR + n, tR.begin()); delay.process (tL.data(), tR.data(), outL, outR, n, p.delay, bpm, true); }
            if (p.reverb.on) { std::copy (outL, outL + n, tL.begin()); std::copy (outR, outR + n, tR.begin()); reverb.process (tL.data(), tR.data(), outL, outR, n, p.reverb, true); }
            return;
        }

        // ---- SEND: four parallel aux buses
        const bool on[FxCount] { p.delay.on, p.reverb.on, p.dist.on, p.sat.on };
        for (int k = 0; k < FxCount; ++k)
        {
            sE[k].set (on[k] ? clampf (p.sendEjch[k], 0.0f, 1.0f) : 0.0f);
            sZ[k].set (on[k] ? clampf (p.sendZed[k], 0.0f, 1.0f) : 0.0f);
            ret[k].set (on[k] ? 1.0f : 0.0f);                       // switching an effect off fades its return (no cut tail)
            if (! on[k] && ret[k].cur < 1.0e-4f)
            {
                if (tailOn[k]) { if (k == FxDelay) delay.reset(); if (k == FxReverb) reverb.reset(); }
                sE[k].reset (0.0f); sZ[k].reset (0.0f); ret[k].reset (0.0f); tailOn[k] = false; continue;
            }
            float level = 0.0f;
            for (int i = 0; i < n; ++i)
            {
                const float a = sE[k].next(), b = sZ[k].next();
                bL[(size_t) i] = eL[i] * a + zL[i] * b; bR[(size_t) i] = eR[i] * a + zR[i] * b;
                level += std::abs (bL[(size_t) i]) + std::abs (bR[(size_t) i]);
            }
            if (level < 1.0e-7f && ! tailOn[k] && (k == FxDist || k == FxSat)) continue;   // nothing to process
            tailOn[k] = true;
            switch (k)
            {
                case FxDist:   dist.process (bL.data(), bR.data(), n, p.dist); addFrom (bL, bR, outL, outR, n, ret[k]); break;
                case FxSat:    sat.process (bL.data(), bR.data(), n, p.sat);   addFrom (bL, bR, outL, outR, n, ret[k]); break;
                case FxDelay:  delay.process (bL.data(), bR.data(), tL.data(), tR.data(), n, p.delay, bpm, false);  addFrom (tL, tR, outL, outR, n, ret[k]); break;
                case FxReverb: reverb.process (bL.data(), bR.data(), tL.data(), tR.data(), n, p.reverb, false); addFrom (tL, tR, outL, outR, n, ret[k]); break;
                default: break;
            }
        }
    }

private:
    static void addFrom (const std::vector<float>& a, const std::vector<float>& b, float* oL, float* oR, int n, Smoother& g)
    { for (int i = 0; i < n; ++i) { const float k = g.next(); oL[i] += a[(size_t) i] * k; oR[i] += b[(size_t) i] * k; } }

    StereoDelay delay;
    FdnReverb reverb;
    Distortion dist;
    Saturation sat;
    std::vector<float> bL, bR, tL, tR;
    Smoother sE[FxCount], sZ[FxCount], ret[FxCount];
    bool tailOn[FxCount] {};
    bool insertDelayOn = false;
};
} // namespace bby
