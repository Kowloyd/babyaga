// BABYAGA — Envelope.h — ADSR with exponential segments, retrigger-safe.
#pragma once
#include "DspCommon.h"
#include <cstring>

namespace bby
{
struct AdsrParams { float attack = 0.005f, decay = 0.3f, sustain = 0.8f, release = 0.4f; }; // seconds / level

class Adsr
{
public:
    enum class Stage { Idle, Attack, Decay, Sustain, Release };

    void prepare (double sampleRate) noexcept { sr = (float) sampleRate; dirty = true; }
    /** Coefficients are recomputed only when a time actually changes (no exp() per sample). */
    void setParams (const AdsrParams& p) noexcept
    {
        if (! dirty && sameBits (p.attack, prm.attack) && sameBits (p.decay, prm.decay) && sameBits (p.release, prm.release)) { prm.sustain = p.sustain; return; }
        prm = p; dirty = false;
        cA = coef (prm.attack); cD = coef (prm.decay); cR = coef (prm.release); cK = coef (0.003f);
    }

    /** Retrigger from the current level (no jump to zero → no click). */
    void noteOn() noexcept  { stage = Stage::Attack; }
    void noteOff() noexcept { if (stage != Stage::Idle) stage = Stage::Release; }
    /** Fast 3 ms fade used for voice stealing. */
    void kill() noexcept    { stage = Stage::Release; killing = true; }
    void reset() noexcept   { stage = Stage::Idle; level = 0.0f; killing = false; }

    bool isActive() const noexcept { return stage != Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release; }
    float current() const noexcept { return level; }

    inline float next() noexcept
    {
        switch (stage)
        {
            case Stage::Idle: return 0.0f;
            case Stage::Attack:
            {
                // overshooting target gives the analogue-style convex attack
                level += (1.2f - level) * cA;
                if (level >= 1.0f) { level = 1.0f; stage = Stage::Decay; }
                break;
            }
            case Stage::Decay:
                level += (prm.sustain - level) * cD;
                if (std::abs (level - prm.sustain) < 1.0e-4f) { level = prm.sustain; stage = Stage::Sustain; }
                break;
            case Stage::Sustain:
                level += (prm.sustain - level) * 0.001f;   // follows sustain knob smoothly
                if (std::abs (level - prm.sustain) < 1.0e-6f) level = prm.sustain;   // exact: no denormal tail
                break;
            case Stage::Release:
                level += (0.0f - level) * (killing ? cK : cR);
                if (level < 1.0e-5f) { level = 0.0f; stage = Stage::Idle; killing = false; }
                break;
        }
        return level;
    }

private:
    static bool sameBits (float a, float b) noexcept { return std::memcmp (&a, &b, sizeof (float)) == 0; }
    inline float coef (float seconds) const noexcept
    {
        // time constant ≈ seconds/4.6 so the segment reaches ~99 % in `seconds`
        const float n = std::max (1.0f, seconds * sr / 4.6f);
        return 1.0f - std::exp (-1.0f / n);
    }
    AdsrParams prm;
    float cA = 0.01f, cD = 0.001f, cR = 0.001f, cK = 0.1f;
    bool dirty = true;
    Stage stage = Stage::Idle;
    float level = 0.0f, sr = 48000.0f;
    bool killing = false;
};
} // namespace bby
