// BABYAGA — EmSources.h
// The 25 synthesised electromagnetic source models used by the six EJCH
// modules. Every model is real-time synthesis (no samples), is pitch-tracking
// (f0 = played note × module tune) and reads a shared module clock so pulsing
// sources lock to DAW tempo when SYNC is on.
//
// Each model renders true stereo: independent noise streams and small
// phase / jitter differences per channel.
#pragma once
#include "../core/DspCommon.h"
#include "../core/Filters.h"

namespace bby
{
enum EmModel : int
{
    // CRT televisions & monitors
    CrtFlyback = 0, CrtDegauss, CrtRaster,
    // Computers & hard disks
    HddSeek, CpuWhine, BusChatter,
    // Switching power supplies & chargers
    SmpsSqueal, ChargerPulse,
    // Guitar pickups & amplifiers
    PickupHum, GroundLoop,
    // Fluorescent & LED lighting
    FluoBallast, FluoStarter, LedPwm,
    // Transformers & motors
    TransformerHum, MotorBrush, StepperMotor,
    // Mobile & wireless
    GsmBurst, BtHop, WifiBeacon,
    // Noise machines
    NoiseWhite, NoisePink, NoiseBrown, NoiseBlue,
    // Measurement & mechanical
    GeigerCounter, VinylSurface,
    EmModelCount
};

inline const char* emModelName (int m)
{
    static const char* names[] {
        "CRT Flyback Whine", "CRT Degauss Thump", "CRT Raster Buzz",
        "HDD Seek Chirp", "CPU Load Whine", "Data Bus Chatter",
        "SMPS Squeal", "Charger Pulse",
        "Single-Coil Hum", "Amp Ground Loop",
        "Fluorescent Ballast", "Flicker Starter", "LED PWM Whine",
        "Transformer Hum", "Motor Brush Arc", "Stepper Motor",
        "GSM Burst", "Bluetooth Hop", "Wi-Fi Beacon",
        "White Noise", "Pink Noise", "Brown Noise", "Blue Noise",
        "Geiger Counter", "Vinyl Surface" };
    return names[std::clamp (m, 0, (int) EmModelCount - 1)];
}

inline const char* emModelCategory (int m)
{
    if (m <= CrtRaster)     return "CRT";
    if (m <= BusChatter)    return "COMPUTER";
    if (m <= ChargerPulse)  return "POWER SUPPLY";
    if (m <= GroundLoop)    return "GUITAR / AMP";
    if (m <= LedPwm)        return "LIGHTING";
    if (m <= StepperMotor)  return "TRANSFORMER / MOTOR";
    if (m <= WifiBeacon)    return "WIRELESS";
    if (m <= NoiseBlue)     return "NOISE MACHINE";
    if (m == GeigerCounter) return "GEIGER";
    return "VINYL";
}

/** Per-sample context shared by all models of one module. */
struct EmCtx
{
    float f0 = 110.0f;         // Hz
    float sr = 48000.0f;
    float clockPhase = 0.0f;   // module clock 0..1 (tempo-locked when synced)
    bool  clockTrig = false;   // true on the sample the clock wraps
    float clockHz = 2.0f;
};

class EmSource
{
public:
    void reset (uint32_t seed)
    {
        rl = Rng (seed * 7919u + 17u); rr = Rng (seed * 104729u + 3u);
        for (auto& p : ph) p = 0.0f;
        for (auto& p : phR) p = 0.0f;
        env = env2 = 0.0f; hold = 0; counter = 0; step = 0; aux = 0.0f; aux2 = 0.0f;
        pinkL = pinkR = {}; brownL = brownR = 0.0f; lastL = lastR = 0.0f;
        resL.reset(); resR.reset(); svL.reset(); svR.reset(); lpL.reset(); lpR.reset();
        shL = shR = 0.0f; jitL = jitR = 0.0f;
        pattern = rl.nextU();
    }

    void prepare (double sampleRate) { sr = (float) sampleRate; svL.prepare (sampleRate); svR.prepare (sampleRate); }

    /** Render one stereo sample of `model`. Output nominal peak ≈ ±0.6. */
    inline void render (int model, const EmCtx& c, float& L, float& R) noexcept
    {
        const float f0 = c.f0;
        const float dt = f0 / sr;
        switch (model)
        {
            case CrtFlyback:
            {   // narrow flyback pulse with horizontal-sync jitter and slow raster sweep
                jitL = jitL * 0.999f + rl.bi() * 0.001f;
                jitR = jitR * 0.999f + rr.bi() * 0.001f;
                const float sweep = 1.0f + 0.02f * std::sin (kTwoPi * c.clockPhase);
                const float d = dt * 4.0f * sweep;
                L = narrowPulse (ph[0], d * (1.0f + jitL * 4.0f), 0.08f);
                R = narrowPulse (phR[0], d * (1.0f + jitR * 4.0f), 0.08f);
                if (counter++ % 64 == 0) { svL.set (f0 * 2.0f, 0.2f); svR.set (f0 * 2.0f, 0.2f); }
                L = svL.hp (L) * 0.5f; R = svR.hp (R) * 0.5f;
                break;
            }
            case CrtDegauss:
            {   // decaying magnetic "boing": swept low hum + saturation, retriggered by clock
                if (c.clockTrig || hold == 0) { env = 1.0f; hold = 1; }
                env *= 1.0f - 3.5f / sr * c.clockHz;
                const float f = f0 * (1.0f + 1.5f * env * env);
                ph[0] = wrap (ph[0] + f / sr);
                const float body = std::sin (kTwoPi * ph[0]) + 0.35f * std::sin (kTwoPi * 2.0f * ph[0]);
                const float rattle = (rl.bi() * 0.5f) * env * env * env;
                L = fastTanh ((body + rattle) * env * 2.2f) * 0.55f;
                R = fastTanh ((body + rr.bi() * 0.5f * env * env * env) * env * 2.2f) * 0.55f;
                break;
            }
            case CrtRaster:
            {   // field-rate gated line buzz
                const float gate = 0.55f + 0.45f * smoothSquare (c.clockPhase, 0.5f);
                L = narrowPulse (ph[0], dt, 0.04f);
                R = narrowPulse (phR[0], dt * 1.0007f, 0.04f);
                L = resL.process (L) * 6.0f * gate + L * 0.12f * gate;
                R = resR.process (R) * 6.0f * gate + R * 0.12f * gate;
                if (counter++ % 64 == 0) { resL.set (f0 * 5.0f, 0.004f, sr); resR.set (f0 * 5.02f, 0.004f, sr); }
                L *= 0.6f; R *= 0.6f;
                break;
            }
            case HddSeek:
            {   // actuator seek chirps (down-sweeping) + head click, spindle whine underneath
                if (c.clockTrig) { env = 1.0f; aux = 2.0f + 6.0f * rl.uni(); hold = (int) (rl.uni() * 3.0f); }
                if (env < 0.3f && hold > 0) { env = 0.9f; aux = 2.0f + 6.0f * rl.uni(); --hold; }
                env *= 1.0f - 60.0f / sr;
                aux = aux * (1.0f - 40.0f / sr) + 1.0f * (40.0f / sr);
                ph[0] = wrap (ph[0] + dt * aux);
                const float chirp = std::sin (kTwoPi * ph[0]) * env;
                const float click = (env > 0.9f ? rl.bi() : 0.0f);
                ph[1] = wrap (ph[1] + dt * 8.0f);
                const float spindle = std::sin (kTwoPi * ph[1]) * 0.04f;
                L = (chirp + click * 0.6f) * 0.5f + spindle;
                R = (chirp * 0.9f + click * 0.4f) * 0.5f + spindle;
                break;
            }
            case CpuWhine:
            {   // load-dependent FM whine; ratio & index step on each clock tick
                if (c.clockTrig)
                {
                    static const float ratios[] { 0.5f, 1.0f, 1.5f, 2.0f, 3.01f, 4.0f, 7.0f };
                    aux  = ratios[rl.nextU() % 7];
                    aux2 = rl.uni() * 3.0f;
                    env2 = rl.uni() < 0.75f ? 1.0f : 0.0f;
                }
                env += (env2 - env) * 0.002f;
                ph[1] = wrap (ph[1] + dt * aux);
                const float mod = std::sin (kTwoPi * ph[1]) * aux2;
                ph[0] = wrap (ph[0] + dt);
                phR[0] = wrap (phR[0] + dt * 1.0015f);
                L = std::sin (kTwoPi * ph[0] + mod) * env * 0.45f;
                R = std::sin (kTwoPi * phR[0] + mod) * env * 0.45f;
                break;
            }
            case BusChatter:
            {   // sample-and-hold digital stream at f0, gated by an 8-step bit pattern
                ph[0] += dt;
                if (ph[0] >= 1.0f) { ph[0] -= 1.0f; shL = (rl.nextU() & 1) ? 0.5f : -0.5f; shR = (rr.nextU() & 1) ? 0.5f : -0.5f; }
                const int slot = (int) (c.clockPhase * 8.0f) & 7;
                if (c.clockTrig && (rl.uni() < 0.25f)) pattern = rl.nextU();
                const float gate = ((pattern >> slot) & 1) ? 1.0f : 0.0f;
                env += (gate - env) * 0.02f;
                L = shL * env; R = shR * env;
                break;
            }
            case SmpsSqueal:
            {   // unstable PWM converter: wandering duty, period-doubling hiccups
                jitL = jitL * 0.9995f + rl.bi() * 0.002f;
                const float pw = 0.3f + 0.15f * jitL * 20.0f;
                const float d = dt * 2.0f * (1.0f + jitL);
                if (c.clockTrig) aux = rl.uni() < 0.4f ? 0.5f : 1.0f;    // subharmonic mode toggles
                L = pulseBl (ph[0], d * aux, pw) * 0.35f;
                R = pulseBl (phR[0], d * aux * 1.002f, pw + 0.02f) * 0.35f;
                L = lpL.lp (L); R = lpR.lp (R);
                lpL.setCutoff (f0 * 12.0f, sr); lpR.setCutoff (f0 * 12.0f, sr);
                break;
            }
            case ChargerPulse:
            {   // charging pulses: harmonic-rich tone switched by the clock with soft edges
                const float gate = smoothSquare (c.clockPhase, 0.35f);
                env += (gate - env) * 0.004f;
                ph[0] = wrap (ph[0] + dt);
                const float t = 4.0f * std::abs (ph[0] - 0.5f) - 1.0f;
                L = fastTanh (t * 2.5f) * env * 0.45f;
                phR[0] = wrap (phR[0] + dt * 0.9993f);
                R = fastTanh ((4.0f * std::abs (phR[0] - 0.5f) - 1.0f) * 2.5f) * env * 0.45f;
                break;
            }
            case PickupHum:
            {   // single-coil hum: mains fundamental + characteristic harmonic series
                ph[0] = wrap (ph[0] + dt);
                aux = aux * 0.99995f + rl.bi() * 0.00005f;     // slow phase drift
                const float p = kTwoPi * (ph[0] + aux);
                const float h = std::sin (p) + 0.55f * std::sin (2 * p) + 0.7f * std::sin (3 * p)
                              + 0.3f * std::sin (4 * p) + 0.42f * std::sin (5 * p) + 0.15f * std::sin (7 * p);
                L = h * 0.18f;
                R = (std::sin (p + 0.2f) + 0.5f * std::sin (2 * p + 0.5f) + 0.75f * std::sin (3 * p)
                   + 0.25f * std::sin (4 * p) + 0.4f * std::sin (5 * p)) * 0.18f;
                break;
            }
            case GroundLoop:
            {   // full-wave rectified mains buzz through a saturating amp + hiss
                ph[0] = wrap (ph[0] + dt * 0.5f);
                const float rect = std::abs (std::sin (kTwoPi * ph[0])) * 2.0f - 1.27f;
                const float buzz = fastTanh (rect * 3.0f);
                L = buzz * 0.35f + rl.bi() * 0.03f;
                R = buzz * 0.35f + rr.bi() * 0.03f;
                break;
            }
            case FluoBallast:
            {   // 2×mains buzz spikes + high-frequency ballast tone, noise gated by spikes
                ph[0] = wrap (ph[0] + dt * 2.0f);
                float s = std::abs (std::sin (kTwoPi * ph[0])); s = s * s; s = s * s; s = s * s;
                ph[1] = wrap (ph[1] + dt * 32.0f);
                const float hf = std::sin (kTwoPi * ph[1]) * 0.06f;
                L = (s - 0.27f) * 0.6f + rl.bi() * s * 0.25f + hf;
                R = (s - 0.27f) * 0.6f + rr.bi() * s * 0.25f + hf * 0.8f;
                break;
            }
            case FluoStarter:
            {   // struggling tube: random starter clicks, ballast tone flickers in and out
                if (c.clockTrig) env2 = rl.uni() < 0.55f ? 1.0f : 0.0f;
                if (rl.uni() < 0.0006f * c.clockHz) env = 1.0f;   // starter click
                env *= 0.996f;
                aux += ((env2 * (0.6f + 0.4f * rl.uni())) - aux) * 0.003f;
                ph[0] = wrap (ph[0] + dt * 2.0f);
                float s = std::abs (std::sin (kTwoPi * ph[0])); s *= s; s *= s;
                const float click = env > 0.5f ? rl.bi() * env : 0.0f;
                L = (s - 0.37f) * aux * 0.7f + click * 0.5f;
                R = (s - 0.37f) * aux * 0.7f + (env > 0.5f ? rr.bi() * env : 0.0f) * 0.5f;
                break;
            }
            case LedPwm:
            {   // LED driver PWM whine; duty sweeps with the clock (dimming)
                const float pw = 0.1f + 0.8f * (0.5f + 0.5f * std::sin (kTwoPi * c.clockPhase));
                L = pulseBl (ph[0], dt * 2.0f, pw) * 0.3f;
                R = pulseBl (phR[0], dt * 2.0f * 1.001f, 1.0f - pw) * 0.3f;
                break;
            }
            case TransformerHum:
            {   // magnetostriction: 2×f stack, core saturation, loose-lamination rattle
                ph[0] = wrap (ph[0] + dt);
                const float p = kTwoPi * ph[0];
                const float stack = std::sin (p) + 0.8f * std::sin (2 * p) + 0.35f * std::sin (3 * p) + 0.25f * std::sin (4 * p);
                float rattleEnv = std::abs (std::sin (p)); rattleEnv *= rattleEnv; rattleEnv *= rattleEnv; rattleEnv *= rattleEnv;
                L = fastTanh (stack * 1.3f) * 0.45f + rl.bi() * rattleEnv * 0.12f;
                R = fastTanh (stack * 1.3f) * 0.45f + rr.bi() * rattleEnv * 0.12f;
                break;
            }
            case MotorBrush:
            {   // commutator sparks: band-limited noise AM'd at rotation rate + rotation tone
                ph[0] = wrap (ph[0] + dt);
                float am = 0.5f + 0.5f * std::sin (kTwoPi * ph[0] * 4.0f); am *= am;
                if (counter++ % 32 == 0) { svL.set (f0 * 6.0f, 0.5f); svR.set (f0 * 6.3f, 0.5f); }
                L = svL.bp (rl.bi()) * am * 0.9f + std::sin (kTwoPi * ph[0]) * 0.15f;
                R = svR.bp (rr.bi()) * am * 0.9f + std::sin (kTwoPi * ph[0]) * 0.15f;
                break;
            }
            case StepperMotor:
            {   // pitched step tones: the motor steps through a small interval pattern
                static const float steps[] { 0.0f, 7.0f, 3.0f, 10.0f, 5.0f, 12.0f, 0.0f, -5.0f };
                if (c.clockTrig) { step = (step + 1) & 7; env = 1.0f; }
                env = env * (1.0f - 8.0f / sr) ;
                const float ratio = semisToRatio (steps[step]);
                L = pulseBl (ph[0], dt * ratio, 0.5f);
                R = pulseBl (phR[0], dt * ratio * 1.0005f, 0.5f);
                if (counter++ % 64 == 0) { svL.set (f0 * ratio * 3.0f, 0.7f); svR.set (f0 * ratio * 3.0f, 0.7f); }
                const float e = 0.25f + 0.75f * env;
                L = svL.lp (L) * e * 0.4f; R = svR.lp (R) * e * 0.4f;
                break;
            }
            case GsmBurst:
            {   // TDMA "dit-dit-dit": square bursts in 8 frame slots per clock period
                const int slot = (int) (c.clockPhase * 16.0f) & 15;
                const uint32_t frame = 0b1011011000110110u;
                const float g = ((frame >> slot) & 1) ? 1.0f : 0.0f;
                env += (g - env) * 0.05f;
                L = pulseBl (ph[0], dt, 0.5f) * env * 0.35f;
                R = pulseBl (phR[0], dt * 1.003f, 0.5f) * env * 0.35f;
                break;
            }
            case BtHop:
            {   // frequency hopping between scale degrees, 8 hops per clock period
                static const float deg[] { 0, 2, 3, 5, 7, 8, 10, 12, 14, 15 };
                const int slot = (int) (c.clockPhase * 8.0f);
                if (slot != step) { step = slot; aux2 = deg[rl.nextU() % 10]; }
                aux += (aux2 - aux) * 0.02f;
                const float r = semisToRatio (aux);
                ph[0] = wrap (ph[0] + dt * 2.0f * r);
                phR[0] = wrap (phR[0] + dt * 2.0f * r * 1.002f);
                L = std::sin (kTwoPi * ph[0]) * 0.4f;
                R = std::sin (kTwoPi * phR[0]) * 0.4f;
                break;
            }
            case WifiBeacon:
            {   // beacon frame: short high noise burst + digital preamble tone
                if (c.clockTrig) env = 1.0f;
                env *= 1.0f - 90.0f / sr;
                if (counter++ % 64 == 0) { svL.set (f0 * 10.0f, 0.6f); svR.set (f0 * 10.5f, 0.6f); }
                ph[0] = wrap (ph[0] + dt * 4.0f);
                const float pre = (ph[0] < 0.5f ? 1.0f : -1.0f) * (env > 0.6f ? 1.0f : 0.0f);
                L = (svL.bp (rl.bi()) * 1.5f + pre * 0.2f) * env;
                R = (svR.bp (rr.bi()) * 1.5f + pre * 0.2f) * env;
                break;
            }
            case NoiseWhite:
                L = rl.bi() * 0.5f; R = rr.bi() * 0.5f;
                pitchNoise (c, L, R);
                break;
            case NoisePink:
                L = pink (pinkL, rl) * 0.5f; R = pink (pinkR, rr) * 0.5f;
                pitchNoise (c, L, R);
                break;
            case NoiseBrown:
                brownL = clampf (brownL * 0.998f + rl.bi() * 0.04f, -1.0f, 1.0f);
                brownR = clampf (brownR * 0.998f + rr.bi() * 0.04f, -1.0f, 1.0f);
                L = brownL * 0.7f; R = brownR * 0.7f;
                pitchNoise (c, L, R);
                break;
            case NoiseBlue:
            {
                const float wl = rl.bi(), wr = rr.bi();
                L = (wl - lastL) * 0.3f; R = (wr - lastR) * 0.3f; lastL = wl; lastR = wr;
                pitchNoise (c, L, R);
                break;
            }
            case GeigerCounter:
            {   // Poisson-distributed ionisation clicks; mean rate follows the clock
                const float rate = c.clockHz * 4.0f;
                if (rl.uni() < rate / sr) { env = 1.0f; aux = rl.uni() < 0.5f ? -1.0f : 1.0f; }
                if (rr.uni() < rate / sr) { env2 = 1.0f; }
                env *= 0.985f; env2 *= 0.985f;
                if (counter++ % 128 == 0) { resL.set (f0 * 16.0f, 0.002f, sr); resR.set (f0 * 15.0f, 0.002f, sr); }
                L = resL.process (env * aux * 8.0f) + env * aux * 0.3f;
                R = resR.process (env2 * 8.0f) + env2 * 0.3f;
                L *= 0.6f; R *= 0.6f;
                break;
            }
            case VinylSurface:
            {   // crackle + rare pops + filtered hiss + rumble with wow at clock rate
                float cL = 0.0f, cR = 0.0f;
                if (rl.uni() < 0.0012f) cL = rl.bi() * (rl.uni() < 0.03f ? 1.6f : 0.6f);
                if (rr.uni() < 0.0012f) cR = rr.bi() * (rr.uni() < 0.03f ? 1.6f : 0.6f);
                lpL.setCutoff (4500.0f, sr); lpR.setCutoff (4500.0f, sr);
                const float hl = lpL.lp (pink (pinkL, rl)) * 0.12f, hr = lpR.lp (pink (pinkR, rr)) * 0.12f;
                ph[0] = wrap (ph[0] + (c.f0 * 0.25f) / sr * (1.0f + 0.01f * std::sin (kTwoPi * c.clockPhase)));
                const float rumble = std::sin (kTwoPi * ph[0]) * 0.08f;
                L = cL + hl + rumble; R = cR + hr + rumble;
                break;
            }
            default: L = R = 0.0f;
        }
    }

private:
    static inline float wrap (float p) noexcept { return p - std::floor (p); }
    static inline float smoothSquare (float phase, float duty) noexcept
    {
        const float x = std::sin (kTwoPi * (phase - duty * 0.5f + 0.25f)) - std::cos (kPi * duty);
        return clampf (x * 6.0f, 0.0f, 1.0f);
    }
    static inline float narrowPulse (float& p, float d, float width) noexcept
    {
        p += d; if (p >= 1.0f) p -= std::floor (p);
        // raised-cosine pulse: band-limited enough for the narrow widths used here
        return p < width ? 0.5f - 0.5f * std::cos (kTwoPi * p / width) : 0.0f;
    }
    static inline float pulseBl (float& p, float d, float pw) noexcept
    {
        d = clampf (d, 0.0f, 0.45f);
        p += d; if (p >= 1.0f) p -= std::floor (p);
        pw = clampf (pw, 0.05f, 0.95f);
        float v = p < pw ? 1.0f : -1.0f;
        v += polyBlep (p, d);
        float t2 = p - pw; if (t2 < 0.0f) t2 += 1.0f;
        v -= polyBlep (t2, d);
        return v + (2.0f * pw - 1.0f);
    }
    struct PinkState { float b0 = 0, b1 = 0, b2 = 0; };
    static inline float pink (PinkState& s, Rng& r) noexcept
    {   // Paul Kellet economy pink filter
        const float w = r.bi();
        s.b0 = 0.99765f * s.b0 + w * 0.0990460f;
        s.b1 = 0.96300f * s.b1 + w * 0.2965164f;
        s.b2 = 0.57000f * s.b2 + w * 1.0526913f;
        return (s.b0 + s.b1 + s.b2 + w * 0.1848f) * 0.25f;
    }
    /** Noise machines are made playable: 60 % raw noise + 40 % note-pitched resonance. */
    inline void pitchNoise (const EmCtx& c, float& L, float& R) noexcept
    {
        if (counter++ % 64 == 0) { resL.set (c.f0, 0.05f, sr); resR.set (c.f0 * 1.001f, 0.05f, sr); }
        L = L * 0.6f + resL.process (L) * 9.0f;
        R = R * 0.6f + resR.process (R) * 9.0f;
    }

    float sr = 48000.0f;
    Rng rl, rr;
    float ph[3] {}, phR[3] {};
    float env = 0, env2 = 0, aux = 0, aux2 = 0, shL = 0, shR = 0, jitL = 0, jitR = 0, brownL = 0, brownR = 0, lastL = 0, lastR = 0;
    int hold = 0, step = 0;
    uint32_t counter = 0, pattern = 0;
    PinkState pinkL, pinkR;
    Resonator resL, resR;
    Svf svL, svR;
    OnePole lpL, lpR;
};
} // namespace bby
