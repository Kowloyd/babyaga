// BABYAGA — TextureGenerator.h
// Electromagnetic Texture Generator: six independent generators, each with
// its own DSP, sharing nine macro controls. Pitch = note × FREQUENCY ratio
// (free, experimental) × TUNE (semitone-quantised, musical).
//
//   0 EMF Noise Generator   — band-pass field noise, HARMONICS = partial index, WIDTH = bandwidth
//   1 Magnetic Interference — beating field pair ring-modulated by density bursts
//   2 Coil Whine Oscillator — high harmonic whine with noise-jittered FM
//   3 Digital Burst Gen     — tempo-locked crushed bursts, DENSITY = burst probability
//   4 Transformer Drone     — sub-octave saturated harmonic stack, INTENSITY = core drive
//   5 Field Modulation      — phase-modulated carrier, MODULATION = index, WIDTH = stereo detune
#pragma once
#include "../core/DspCommon.h"
#include "../core/Filters.h"
#include "../SynthParams.h"

namespace bby
{
inline const char* textureGenName (int i)
{
    static const char* n[] { "EMF NOISE", "MAG INTERF", "COIL WHINE", "DIG BURST", "XFMR DRONE", "FIELD MOD" };
    return n[std::clamp (i, 0, 5)];
}

class TextureGenerator
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; for (auto* s : { &bpL, &bpR }) s->prepare (sampleRate); }
    void reset (uint32_t seed)
    {
        rl = Rng (seed * 31u + 7u); rr = Rng (seed * 977u + 11u);
        std::fill (std::begin (ph), std::end (ph), 0.0f);
        burstEnv = 0.0f; burstRatio = 1.0f; crushHold = 0.0f; crushCnt = 0.0f; jit = 0.0f; interfEnv = 0.0f;
        bpL.reset(); bpR.reset(); counter = 0;
    }

    inline void render (const TextureParams& p, float f0, float clockPhase, bool clockTrig, float lfo, float& L, float& R) noexcept
    {
        L = R = 0.0f;
        const float harmonics = p.harmonics, mod = p.modulation, width = p.width, dens = p.density,
                    inten = p.intensity, tex = p.texture;
        const float dt = f0 / sr;

        // 0 · EMF noise — pitched band of noise at harmonic n, bandwidth from WIDTH
        if (p.gen[0] > 0.001f)
        {
            if ((counter & 31) == 0)
            {
                const float n = 1.0f + std::floor (harmonics * 7.0f);
                bpL.set (f0 * n * (1.0f - width * 0.01f), 0.97f - width * 0.6f);
                bpR.set (f0 * n * (1.0f + width * 0.01f), 0.97f - width * 0.6f);
            }
            const float am = 1.0f - mod * 0.5f * (1.0f + lfo);
            L += bpL.bp (rl.bi()) * 1.6f * am * p.gen[0];
            R += bpR.bp (rr.bi()) * 1.6f * am * p.gen[0];
        }
        // 1 · Magnetic interference — two close fields beat, bursts ring-modulate
        if (p.gen[1] > 0.001f)
        {
            if (clockTrig && rl.uni() < 0.3f + dens * 0.7f) interfEnv = 1.0f;
            interfEnv *= 1.0f - 12.0f / sr;
            ph[0] = wrap (ph[0] + dt);
            ph[1] = wrap (ph[1] + dt * (1.0f + 0.003f + mod * 0.03f));
            const float a = std::sin (kTwoPi * ph[0]), b = std::sin (kTwoPi * ph[1]);
            const float ring = a * b * (0.3f + interfEnv);
            const float grit = (rl.bi() * tex) * interfEnv;
            L += (a * 0.4f + ring * 0.6f + grit * 0.4f) * p.gen[1] * 0.6f;
            R += (b * 0.4f + ring * 0.6f + grit * 0.4f) * p.gen[1] * 0.6f;
        }
        // 2 · Coil whine — high harmonic, jittered FM
        if (p.gen[2] > 0.001f)
        {
            jit = jit * 0.999f + rl.bi() * 0.001f * (0.2f + tex * 3.0f);
            const float n = 4.0f + std::floor (harmonics * 12.0f);
            ph[2] = wrap (ph[2] + dt * n * (1.0f + jit));
            ph[3] = wrap (ph[3] + dt * n * (1.0f - jit) * (1.0f + width * 0.002f));
            const float fm = mod * 0.8f * std::sin (kTwoPi * ph[0] * 2.0f);
            L += std::sin (kTwoPi * ph[2] + fm) * 0.22f * p.gen[2];
            R += std::sin (kTwoPi * ph[3] + fm) * 0.22f * p.gen[2];
        }
        // 3 · Digital burst — tempo-locked bursts of crushed square
        if (p.gen[3] > 0.001f)
        {
            const float sub = wrap (clockPhase * 4.0f);
            if ((clockTrig || (sub < 0.002f && sub >= 0.0f && lastSub > 0.5f)) && rl.uni() < dens)
            {
                burstEnv = 1.0f;
                burstRatio = 1.0f + std::floor (rl.uni() * (1.0f + harmonics * 7.0f));
            }
            lastSub = sub;
            burstEnv *= 1.0f - (30.0f + (1.0f - mod) * 60.0f) / sr;
            ph[4] = wrap (ph[4] + dt * burstRatio);
            crushCnt += 1.0f;
            if (crushCnt >= 1.0f + tex * 24.0f) { crushCnt = 0.0f; crushHold = ph[4] < 0.5f ? 1.0f : -1.0f; }
            const float v = crushHold * burstEnv * 0.3f * p.gen[3];
            L += v * (1.0f - width * 0.4f); R += v * (0.6f + width * 0.4f);
        }
        // 4 · Transformer drone — sub-octave stack, saturating core
        if (p.gen[4] > 0.001f)
        {
            ph[5] = wrap (ph[5] + dt * 0.5f);
            const float x = kTwoPi * ph[5];
            float s = 0.0f, g = 1.0f;
            const int nh = 1 + (int) (harmonics * 7.0f);
            for (int h = 1; h <= nh; ++h) { s += std::sin (x * (float) h) * g; g *= 0.62f; }
            const float drive = 1.0f + inten * 5.0f;
            const float v = fastTanh (s * drive) / fastTanh (drive) * 0.35f * p.gen[4];
            L += v + rl.bi() * tex * 0.03f; R += v + rr.bi() * tex * 0.03f;
        }
        // 5 · Field modulation — PM carrier, slow field + noise in the modulator
        if (p.gen[5] > 0.001f)
        {
            ph[6] = wrap (ph[6] + dt * (1.0f - width * 0.004f));
            ph[7] = wrap (ph[7] + dt * (1.0f + width * 0.004f));
            ph[8] = wrap (ph[8] + dt * (1.0f + harmonics * 3.0f));
            const float m = (std::sin (kTwoPi * ph[8]) * (0.5f + 0.5f * lfo) + rl.bi() * tex * 0.3f) * mod * 4.0f;
            L += std::sin (kTwoPi * ph[6] + m) * 0.3f * p.gen[5];
            R += std::sin (kTwoPi * ph[7] + m) * 0.3f * p.gen[5];
        }
        ++counter;

        // INTENSITY: global soft drive across the whole texture bus
        const float drive = 1.0f + inten * 3.0f;
        L = fastTanh (L * drive) / std::sqrt (drive);
        R = fastTanh (R * drive) / std::sqrt (drive);
    }

private:
    static inline float wrap (float p) noexcept { return p - std::floor (p); }
    float sr = 48000.0f;
    Rng rl, rr;
    float ph[9] {};
    float burstEnv = 0, burstRatio = 1, crushHold = 0, crushCnt = 0, jit = 0, interfEnv = 0, lastSub = 0;
    uint32_t counter = 0;
    Svf bpL, bpR;
};
} // namespace bby
