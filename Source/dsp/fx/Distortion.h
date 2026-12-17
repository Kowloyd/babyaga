// BABYAGA — Distortion.h + Saturation
// Both run their non-linearity oversampled (distortion 4×, saturation 2×) through the
// elliptic IIR oversampler; DC is removed after asymmetric shaping.
#pragma once
#include "../core/DspCommon.h"
#include "../core/Filters.h"
#include "Oversampler.h"

namespace bby
{
enum DistMode : int { DistSoft = 0, DistHard, DistFold, DistTube, DistFuzz, DistRectify, DistModeCount };
inline const char* distModeName (int m) { static const char* n[] { "SOFT CLIP", "HARD CLIP", "WAVEFOLD", "TUBE", "FUZZ", "RECTIFY" }; return n[std::clamp (m, 0, 5)]; }

struct DistortionParams
{
    bool  on = false;
    int   mode = DistSoft;
    float drive = 12.0f;      // dB 0..48
    float tone = 0.0f;        // −1 dark .. +1 bright
    float character = 0.5f;   // mode-specific shape 0..1
    float symmetry = 0.0f;    // −1..+1 (asymmetry / even harmonics)
    float mix = 1.0f;         // 0..1
    float output = -6.0f;     // dB −24..+12
};

struct SaturationParams
{
    bool  on = false;
    float drive = 6.0f;       // dB 0..24
    float warmth = 0.4f;      // 0..1 low-mid emphasis in, high roll-off out
    float harmonics = 0.3f;   // 0..1 added 2nd/3rd harmonic content
    float bias = 0.1f;        // −1..+1 operating-point shift (even harmonics)
    float tone = 0.0f;        // −1..+1
    float mix = 1.0f;
    float output = -3.0f;     // dB
};

/** Tilt EQ around ~800 Hz: −1 darker, +1 brighter (±6 dB at the extremes). */
struct Tilt
{
    OnePole lp;
    void prepare (double sr) { lp.setCutoff (800.0f, sr); lp.reset(); }
    inline float process (float x, float t) noexcept
    {
        const float lo = lp.lp (x), hi = x - lo;
        return lo * (1.0f - 0.5f * std::max (0.0f, t)) + hi * (t >= 0.0f ? 1.0f + t : 1.0f + 0.85f * t);
    }
};

class Distortion
{
public:
    void prepare (double sr)
    {
        for (int c = 0; c < 2; ++c) { os[c].reset(); tilt[c].prepare (sr); dc[c].prepare (sr); }
        driveSm.prepare (sr, 30.0f); outSm.prepare (sr, 30.0f); mixSm.prepare (sr, 30.0f);
    }
    void reset() { for (int c = 0; c < 2; ++c) { os[c].reset(); dc[c].reset(); } }

    /** In-place stereo processing with dry/wet mix. */
    void process (float* L, float* R, int n, const DistortionParams& p)
    {
        driveSm.set (dbToGain (clampf (p.drive, 0.0f, 48.0f)));
        outSm.set (dbToGain (clampf (p.output, -24.0f, 12.0f)));
        mixSm.set (clampf (p.mix, 0.0f, 1.0f));
        const int mode = p.mode;
        const float ch = clampf (p.character, 0.0f, 1.0f);
        const float bias = clampf (p.symmetry, -1.0f, 1.0f) * 0.6f;
        const float biasOut = shape (mode, bias, ch);        // removes the static offset of the bias point
        for (int i = 0; i < n; ++i)
        {
            const float g = driveSm.next(), o = outSm.next(), m = mixSm.next();
            float* io[2] { L + i, R + i };
            for (int c = 0; c < 2; ++c)
            {
                const float dry = *io[c];
                float y = os[c].process4x (dry * g, [&] (float x) { return shape (mode, x + bias, ch) - biasOut; });
                y = dc[c].process (tilt[c].process (y, p.tone));
                *io[c] = dry + (y * o - dry) * m;
            }
        }
    }

    static inline float shape (int mode, float x, float ch) noexcept
    {
        switch (mode)
        {
            case DistHard:
            {   // knee from soft (ch 0) to brick-wall (ch 1)
                const float nexp = 2.0f + ch * 18.0f;
                return x / std::pow (1.0f + std::pow (std::abs (x), nexp), 1.0f / nexp);
            }
            case DistFold:
            {   // sine wavefolder; CHARACTER = number of folds
                return std::sin (x * (1.0f + ch * 4.0f) * 0.5f * kPi) ;
            }
            case DistTube:
            {   // asymmetric triode-like curve; CHARACTER = asymmetry of the negative half
                const float k = 1.0f + ch * 3.0f;
                return x >= 0.0f ? 1.0f - std::exp (-x) : -(1.0f - std::exp (x * k)) / k;
            }
            case DistFuzz:
            {   // rectified + hard-saturated fuzz; CHARACTER = gating / sputter
                const float r = x + ch * std::abs (x);
                return clampf (r * 1.5f, -1.0f, 1.0f) * (std::abs (x) > ch * 0.05f ? 1.0f : 0.0f);
            }
            case DistRectify:
            {   // full-wave rectifier blended with the input (octave-up character)
                return fastTanh (lerp (x, std::abs (x) * 2.0f - 0.5f, ch) * 1.2f);
            }
            default:  // soft clip; CHARACTER = from smooth tanh to tighter cubic knee
            {
                const float t = fastTanh (x);
                const float c = clampf (x, -1.5f, 1.5f);
                return lerp (t, c - c * c * c / 6.75f, ch);
            }
        }
    }

private:
    Oversampler os[2];
    Tilt tilt[2];
    DcBlock dc[2];
    Smoother driveSm, outSm, mixSm;
};

class Saturation
{
public:
    void prepare (double sr)
    {
        sampleRate = sr;
        for (int c = 0; c < 2; ++c) { os[c].reset(); tilt[c].prepare (sr); dc[c].prepare (sr); pre[c].prepare (sr); post[c].prepare (sr); }
        driveSm.prepare (sr, 30.0f); outSm.prepare (sr, 30.0f); mixSm.prepare (sr, 30.0f);
    }
    void reset() { for (int c = 0; c < 2; ++c) { os[c].reset(); dc[c].reset(); pre[c].reset(); post[c].reset(); } }

    void process (float* L, float* R, int n, const SaturationParams& p)
    {
        driveSm.set (dbToGain (clampf (p.drive, 0.0f, 24.0f)));
        outSm.set (dbToGain (clampf (p.output, -24.0f, 12.0f)));
        mixSm.set (clampf (p.mix, 0.0f, 1.0f));
        const float warm = clampf (p.warmth, 0.0f, 1.0f);
        const float h = clampf (p.harmonics, 0.0f, 1.0f);
        const float B = clampf (p.bias, -1.0f, 1.0f) * 0.5f;
        const float b0 = curve (B, h);
        for (auto& f : pre)  f.set (220.0f, 0.15f);                                  // warmth: low-mid band
        for (auto& f : post) f.set (20000.0f - warm * 13000.0f, 0.1f);               // warmth: gentle top roll-off
        for (int i = 0; i < n; ++i)
        {
            const float g = driveSm.next(), o = outSm.next(), m = mixSm.next();
            float* io[2] { L + i, R + i };
            for (int c = 0; c < 2; ++c)
            {
                const float dry = *io[c];
                const float x = dry + pre[c].bp (dry) * warm * 1.2f;
                float y = os[c].process2x (x * g, [&] (float v) { return curve (v + B, h) - b0; });
                y = post[c].lp (y);
                y = dc[c].process (tilt[c].process (y, p.tone)) / std::sqrt (g);    // keep level roughly constant with drive
                *io[c] = dry + (y * o - dry) * m;
            }
        }
    }

    /** Tape/tube-style curve: soft odd saturation plus added low-order harmonics. */
    static inline float curve (float x, float h) noexcept
    {
        const float c = clampf (x, -2.0f, 2.0f);
        const float odd = fastTanh (c);
        const float extra = 0.22f * c * c - 0.08f * c * c * c;                       // 2nd + 3rd
        return odd + h * fastTanh (extra) * 0.6f;
    }

private:
    double sampleRate = 48000.0;
    Oversampler os[2];
    Tilt tilt[2];
    DcBlock dc[2];
    Svf pre[2], post[2];
    Smoother driveSm, outSm, mixSm;
};
} // namespace bby
