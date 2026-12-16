// BABYAGA — Oscillator.h
// Band-limited (PolyBLEP / PolyBLAMP-integrated) oscillator with continuous
// wave morph, pulse width, hard-sync output and phase continuity.
#pragma once
#include "DspCommon.h"

namespace bby
{
class BlepOsc
{
public:
    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; }
    void resetPhase (float p = 0.0f) noexcept { phase = p; triState = 0.0f; }
    void setFreq (float hz) noexcept { dt = clampf (hz, 0.0f, sr * 0.45f) / sr; }

    float phase = 0.0f;   // [0,1)
    float dt = 0.0f;
    bool  wrapped = false; // true on the sample where the phase wrapped (sync master)

    inline void advance() noexcept
    {
        phase += dt;
        wrapped = phase >= 1.0f;
        if (wrapped) phase -= 1.0f;
    }

    /** Hard-sync slave: reset phase with fractional offset. */
    inline void sync (float masterPhase, float masterDt) noexcept
    {
        const float frac = masterDt > 0.0f ? masterPhase / masterDt : 0.0f;  // samples since wrap
        phase = frac * dt;
    }

    inline float saw() const noexcept     { return (2.0f * phase - 1.0f) - polyBlep (phase, dt); }
    inline float pulse (float pw) const noexcept
    {
        pw = clampf (pw, 0.05f, 0.95f);
        float v = phase < pw ? 1.0f : -1.0f;
        v += polyBlep (phase, dt);
        float t2 = phase - pw; if (t2 < 0.0f) t2 += 1.0f;
        v -= polyBlep (t2, dt);
        return v + (2.0f * pw - 1.0f);   // remove DC of asymmetric pulse
    }
    inline float sine() const noexcept    { return std::sin (kTwoPi * phase); }
    /** Triangle from leaky-integrated band-limited square. */
    inline float tri() noexcept
    {
        const float sq = pulse (0.5f);
        triState = dt * 4.0f * sq + (1.0f - dt * 0.5f) * triState;
        return clampf (triState, -1.2f, 1.2f);
    }

    /** Continuous morph 0..3 : sine → triangle → saw → square. */
    inline float morph (float m) noexcept
    {
        m = clampf (m, 0.0f, 3.0f);
        const float s = sine(), t = tri(), w = saw(), q = pulse (0.5f);
        if (m < 1.0f) return lerp (s, t, m);
        if (m < 2.0f) return lerp (t, w, m - 1.0f);
        return lerp (w, q, m - 2.0f);
    }

private:
    float sr = 48000.0f, triState = 0.0f;
};

/** Plain sine LFO with tempo sync helper. */
struct Lfo
{
    float phase = 0.0f, inc = 0.0f;
    void setRate (float hz, double sr) noexcept { inc = hz / (float) sr; }
    inline float next() noexcept { phase += inc; if (phase >= 1.0f) phase -= 1.0f; return std::sin (kTwoPi * phase); }
};
} // namespace bby
