// BABYAGA — fiftyONE³  ·  EMF Polyphonic Synth
// DspCommon.h — platform-independent DSP primitives (no JUCE, no OS headers).
//
// Every file under Source/dsp/ is pure C++17 so that the exact same synthesis
// code runs on macOS (arm64 + x86_64), Windows and Linux, and can be unit
// tested without a plugin host.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <array>

namespace bby
{
constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float lerp   (float a, float b, float t)   noexcept { return a + (b - a) * t; }

inline float midiToHz (float note) noexcept { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }
inline float semisToRatio (float s) noexcept { return std::exp2 (s / 12.0f); }
inline float dbToGain (float db) noexcept   { return std::pow (10.0f, db / 20.0f); }

/** Padé tanh approximation — smooth, monotonic, bounded to ±1. */
inline float fastTanh (float x) noexcept
{
    x = clampf (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** Small, fast, deterministic PRNG (xorshift32). One per voice/channel so
    stereo channels are decorrelated (true stereo noise, not mono copies). */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    inline uint32_t nextU() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni()  noexcept { return (float) (nextU() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    inline float bi()   noexcept { return uni() * 2.0f - 1.0f; }                              // [-1,1)
};

/** One-pole exponential parameter smoother — click-free transitions. */
struct Smoother
{
    float cur = 0.0f, target = 0.0f, coeff = 0.0f;
    void prepare (double sr, float ms = 20.0f) noexcept { coeff = std::exp (-1.0f / (float) (sr * ms * 0.001)); }
    void reset (float v) noexcept { cur = target = v; }
    void set (float v) noexcept   { target = v; }
    void snap (float v) noexcept  { target = cur = v; }
    inline float next() noexcept  { cur = target + (cur - target) * coeff; return cur; }
};

/** PolyBLEP residual for band-limited discontinuities (anti-aliasing). */
inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)        { t /= dt;          return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

/** DC blocker (first-order high-pass ~ 10 Hz). */
struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.9995f;
    void prepare (double sr) noexcept { r = 1.0f - (kTwoPi * 10.0f / (float) sr); }
    void reset() noexcept { x1 = y1 = 0; }
    inline float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

/** One-pole low-pass, used for tone shaping and noise colouring. */
struct OnePole
{
    float a = 0.5f, z = 0.0f;
    void setCutoff (float hz, double sr) noexcept { a = 1.0f - std::exp (-kTwoPi * clampf (hz, 1.0f, (float) sr * 0.49f) / (float) sr); }
    inline float lp (float x) noexcept { z += a * (x - z); return z; }
    inline float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0; }
};

/** Host transport snapshot, filled once per block by the plugin wrapper.
    Keeps all tempo-sync logic inside the platform-independent core. */
struct Transport
{
    double bpm        = 120.0;
    double ppqAtStart = 0.0;     // quarter-note position of first sample in block
    bool   playing    = false;
    double sampleRate = 48000.0;

    double ppqPerSample() const noexcept { return bpm / (60.0 * sampleRate); }
};

/** Musical tempo divisions (in quarter notes) shared by every synced module. */
constexpr std::array<float, 12> kSyncDivisions { 4.0f, 2.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.375f, 0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 12.0f, 0.0625f };
inline const char* syncDivisionName (int i)
{
    static const char* n[] { "1/1", "1/2", "1/4", "1/8.", "1/8", "1/4T", "1/16.", "1/16", "1/8T", "1/32", "1/16T", "1/64" };
    return n[std::clamp (i, 0, 11)];
}
} // namespace bby
