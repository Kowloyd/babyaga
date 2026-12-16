// BABYAGA — Filters.h
// Zero-delay-feedback (TPT) state-variable filter and a 4-pole ladder built
// from cascaded ZDF one-poles. Both are unconditionally stable under fast
// modulation, which matters for MPE / ribbon / random.
#pragma once
#include "DspCommon.h"

namespace bby
{
class Svf
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; reset(); }
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    /** resonance 0..1 (self-oscillation is prevented at 1.0). */
    inline void set (float cutoffHz, float resonance) noexcept
    {
        const float fc = clampf (cutoffHz, 10.0f, sr * 0.45f);
        g = std::tan (kPi * fc / sr);
        k = 2.0f - 1.96f * clampf (resonance, 0.0f, 1.0f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    struct Out { float lp, bp, hp; };
    inline Out process (float x) noexcept
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return { v2, v1, x - k * v1 - v2 };
    }
    inline float lp (float x) noexcept { return process (x).lp; }
    inline float hp (float x) noexcept { return process (x).hp; }
    inline float bp (float x) noexcept { return process (x).bp; }

private:
    float sr = 48000.0f, g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
};

/** 4-pole ZDF ladder (24 dB/oct) with tanh-saturated feedback. 12 dB mode taps pole 2. */
class Ladder
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; reset(); }
    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    inline void set (float cutoffHz, float resonance, float drive = 1.0f) noexcept
    {
        const float fc = clampf (cutoffHz, 10.0f, sr * 0.45f);
        const float g = std::tan (kPi * fc / sr);
        G = g / (1.0f + g);
        res = 3.9f * clampf (resonance, 0.0f, 1.0f);
        drv = drive;
    }

    inline float process (float x, bool twoPole) noexcept
    {
        // Estimate of the instantaneous feedback signal (Zavalishin, ZDF form)
        const float G2 = G * G, G4 = G2 * G2;
        const float S = G * G2 * (s[0] * (1 - G)) + G2 * (s[1] * (1 - G)) + G * (s[2] * (1 - G)) + s[3] * (1 - G);
        float u = (x * drv - res * S) / (1.0f + res * G4);
        u = fastTanh (u);
        float y = u;
        for (int i = 0; i < 4; ++i)
        {
            const float v = (y - s[i]) * G;
            const float out = v + s[i];
            s[i] = out + v;
            y = out;
            if (twoPole && i == 1) { y2 = y; }
        }
        // passband gain compensation for resonance
        const float comp = 1.0f + res * 0.55f;
        return (twoPole ? y2 : y) * comp / std::max (1.0f, drv * 0.7f);
    }

private:
    float sr = 48000.0f, G = 0.1f, res = 0.0f, drv = 1.0f, y2 = 0.0f;
    float s[4] {};
};

/** Two-pole resonator (bandpass, constant peak gain) — building block for
    modal synthesis and for pitching noise-based EM sources musically. */
struct Resonator
{
    float b0 = 0, a1 = 0, a2 = 0, y1 = 0, y2 = 0;
    void set (float hz, float decaySeconds, double sr) noexcept
    {
        const float f = clampf (hz, 5.0f, (float) sr * 0.45f);
        const float r = std::exp (-1.0f / (std::max (0.001f, decaySeconds) * (float) sr));
        a1 = 2.0f * r * std::cos (kTwoPi * f / (float) sr);
        a2 = -r * r;
        b0 = (1.0f - r * r) * 0.5f;
    }
    inline float process (float x) noexcept { const float y = b0 * x + a1 * y1 + a2 * y2; y2 = y1; y1 = y; return y; }
    void reset() noexcept { y1 = y2 = 0; }
};
} // namespace bby
