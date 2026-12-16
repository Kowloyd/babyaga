// BABYAGA — HybridModel.h
// Hybrid Physical Modelling Generator: an electromagnetic exciter (crackling
// field noise + mains-rate pulse train, AM'd by a "field" LFO) continuously
// drives a physically modelled resonant body.
//
// Bodies
//   (the magnetic pulse train runs at the note pitch, like an EBow driving a string)
//   0 Cello           — waveguide string (fractional delay, loss filter) + 3 wooden body formants
//   1 Metal Plate     — 12-mode modal bank, Kirchhoff plate ratios, MATERIAL stretches inharmonicity
//   2 Resonant Tube   — inverting-reflection waveguide (odd harmonics, closed pipe)
//   3 Metallic String — stiff waveguide with all-pass dispersion chain
//   4 Wooden Body     — modal bank with marimba/wood ratios and frequency-dependent damping
//   5 Industrial      — sparse inharmonic modal bank (girders / tanks), long decays
//
// The model is stereo: L/R bodies are detuned by a few cents and fed by
// decorrelated excitation, so the resonance is genuinely wide.
#pragma once
#include "../core/DspCommon.h"
#include "../core/Filters.h"
#include "../core/Envelope.h"
#include "../SynthParams.h"
#include <vector>

namespace bby
{
inline const char* bodyName (int i)
{
    static const char* n[] { "CELLO", "METAL PLATE", "RESONANT TUBE", "METAL STRING", "WOODEN BODY", "INDUSTRIAL" };
    return n[std::clamp (i, 0, 5)];
}

/** Fractional delay line (Hermite interpolation), fixed capacity, no allocation on the audio thread. */
class DelayLine
{
public:
    void allocate (int size) { buf.assign ((size_t) size, 0.0f); mask = size - 1; w = 0; }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float read (float delay) const noexcept
    {
        delay = clampf (delay, 2.0f, (float) mask - 3.0f);
        const float rp = (float) w - delay;
        int i = (int) std::floor (rp); const float f = rp - (float) i;
        auto at = [&] (int k) { return buf[(size_t) ((i + k) & mask)]; };
        const float y0 = at (-1), y1 = at (0), y2 = at (1), y3 = at (2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
private:
    std::vector<float> buf; int mask = 0, w = 0;
};

class HybridModel
{
public:
    static constexpr int kModes = 12;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int need = (int) (sampleRate / 15.0) + 8;     // lowest fundamental ≈ 15 Hz
        int sz = 1; while (sz < need) sz <<= 1;
        dlL.allocate (sz); dlR.allocate (sz);
        env.prepare (sampleRate);
        dc[0].prepare (sampleRate); dc[1].prepare (sampleRate);
    }

    void reset (uint32_t seed)
    {
        rl = Rng (seed * 2654435761u + 1u); rr = Rng (seed * 40503u + 5u);
        dlL.clear(); dlR.clear(); env.reset();
        for (int c = 0; c < 2; ++c) { loss[c].reset(); for (auto& a : ap[c]) a = {}; for (auto& m : modes[c]) m.reset(); for (auto& f : formant[c]) f.reset(); dc[c].reset(); exLp[c].reset(); }
        fieldPh = 0.0f; pulsePh = 0.0f; counter = 0;
    }

    void noteOn()  { env.noteOn(); }
    void noteOff() { env.noteOff(); }
    void kill()    { env.kill(); }
    bool isActive() const { return env.isActive() || tailEnergy > 1.0e-5f; }

    inline void render (const HybridParams& p, float f0, float& L, float& R) noexcept
    {
        if ((counter++ & 63) == 0) update (p, f0);
        env.setParams (p.env);
        const float e = env.next();

        // ---- electromagnetic exciter -------------------------------------------
        fieldPh += (0.5f + p.modulation * 11.5f) / sr; if (fieldPh >= 1.0f) fieldPh -= 1.0f;
        const float field = 1.0f - p.modulation * 0.5f * (1.0f + std::sin (kTwoPi * fieldPh));
        pulsePh += f0 / sr; if (pulsePh >= 1.0f) pulsePh -= 1.0f;               // EBow-like magnetic drive at the body pitch
        const float pulse = pulsePh < 0.02f ? 1.0f : 0.0f;
        float crackL = rl.uni() < 0.004f ? rl.bi() * 3.0f : 0.0f;
        float crackR = rr.uni() < 0.004f ? rr.bi() * 3.0f : 0.0f;
        const float gain = p.excite * p.excite * e * field;
        float exL = exLp[0].lp (rl.bi() + crackL + pulse * 0.8f) * gain;
        float exR = exLp[1].lp (rr.bi() + crackR + pulse * 0.8f) * gain;

        float yL = 0.0f, yR = 0.0f;
        switch (body)
        {
            case 0: case 3: yL = string (0, dlL, exL); yR = string (1, dlR, exR); break;
            case 2:         yL = tube (0, dlL, exL);   yR = tube (1, dlR, exR);   break;
            default:        yL = modal (0, exL);       yR = modal (1, exR);       break;
        }
        if (body == 0) { yL = bodyFormants (0, yL); yR = bodyFormants (1, yR); }

        yL = dc[0].process (yL); yR = dc[1].process (yR);
        tailEnergy = tailEnergy * 0.999f + (yL * yL + yR * yR) * 0.001f;
        if (! env.isActive() && tailEnergy < 1.0e-5f) { L = R = 0.0f; return; }

        L = fastTanh ((yL * p.blend + exL * (1.0f - p.blend) * 0.5f) * 1.2f) * p.volume;
        R = fastTanh ((yR * p.blend + exR * (1.0f - p.blend) * 0.5f) * 1.2f) * p.volume;
    }

private:
    struct Allpass1 { float a = 0, x1 = 0, y1 = 0; inline float process (float x) noexcept { const float y = a * (x - y1) + x1; x1 = x; y1 = y; return y; } };

    void update (const HybridParams& p, float f0)
    {
        body = p.body;
        const float fb = clampf (f0, 20.0f, sr * 0.2f);
        // excitation colour: brighter for metal, darker for wood
        for (auto& l : exLp) l.setCutoff (body == 4 ? 2500.0f : (body == 0 ? 4000.0f : 9000.0f), sr);

        // decay & damping
        const float decaySec = 0.15f + p.resonance * p.resonance * (body == 5 ? 12.0f : 5.0f);
        fbGain = std::exp (-1.0f / (decaySec * fb));                         // per round trip
        fbGain = std::min (fbGain, 0.9995f);
        const float lossHz = 800.0f + (1.0f - p.damping) * 14000.0f;
        for (auto& l : loss) l.setCutoff (lossHz, sr);

        // dispersion (MATERIAL) for metallic string
        const float apCoef = body == 3 ? -0.2f - 0.6f * p.material : (body == 0 ? -0.05f : 0.0f);
        for (int c = 0; c < 2; ++c) for (auto& a : ap[c]) a.a = apCoef;

        const float detune[2] { 0.9985f, 1.0015f };
        for (int c = 0; c < 2; ++c)
        {
            const float f = fb * detune[c];
            // compensate loop: one-pole LP + allpass chain phase delay at f (approximation)
            const float apDelay = body == 3 ? (1.0f - apCoef) / (1.0f + apCoef) * 4.0f : (body == 0 ? 4.0f * (1.05f / 0.95f) : 0.0f);
            const float lossDelay = (1.0f - loss[c].a) / std::max (0.01f, loss[c].a);
            period[c] = (body == 2 ? sr / (2.0f * f) : sr / f) - apDelay - lossDelay;
        }

        // modal banks
        if (body == 1 || body == 4 || body == 5)
        {
            modalMakeup = body == 1 ? 34.0f : (body == 4 ? 20.0f : 40.0f);
            static const float plate[kModes]  { 1.0f, 2.08f, 2.92f, 3.95f, 4.96f, 6.12f, 7.05f, 8.14f, 9.25f, 10.4f, 12.1f, 13.6f };
            static const float wood[kModes]   { 1.0f, 3.93f, 9.37f, 16.6f, 2.71f, 5.4f, 7.2f, 11.1f, 13.4f, 19.0f, 23.1f, 27.5f };
            static const float indus[kModes]  { 1.0f, 1.37f, 2.11f, 2.83f, 3.71f, 4.93f, 5.46f, 6.89f, 8.33f, 9.71f, 11.92f, 14.3f };
            const float* r = body == 1 ? plate : (body == 4 ? wood : indus);
            const float stretch = 0.85f + p.material * 0.35f;
            const float sizeScale = 0.6f + (1.0f - p.size) * 0.8f;
            for (int c = 0; c < 2; ++c)
                for (int m = 0; m < kModes; ++m)
                {
                    const float ratio = std::pow (r[m], stretch);
                    const float fm = fb * ratio * (c ? 1.002f : 0.998f) * (m == 0 ? 1.0f : sizeScale);
                    float dec = decaySec * (body == 4 ? 0.35f : 1.0f) / (1.0f + (float) m * (0.15f + p.damping * 0.9f));
                    modeGain[m] = 1.0f / (1.0f + (float) m * 0.35f);
                    if (fm > sr * 0.45f) { modeGain[m] = 0.0f; }
                    modes[c][(size_t) m].set (std::min (fm, sr * 0.45f), dec, sr);
                }
        }
        if (body == 0)
        {   // cello body formants (scaled by BODY SIZE)
            const float s = 0.6f + (1.0f - p.size) * 0.9f;
            const float fr[3] { 200.0f * s, 520.0f * s, 1250.0f * s };
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 3; ++i) formant[c][(size_t) i].set (fr[i] * (c ? 1.01f : 0.99f), 0.012f, sr);
        }
    }

    inline float string (int c, DelayLine& dl, float ex) noexcept
    {
        float y = dl.read (period[c]);
        y = loss[c].lp (y);
        for (auto& a : ap[c]) y = a.process (y);
        const float out = y;
        dl.push (fastTanh (ex + y * fbGain));
        return out * 0.8f;
    }
    inline float tube (int c, DelayLine& dl, float ex) noexcept
    {
        float y = dl.read (period[c]);
        y = loss[c].lp (y);
        dl.push (fastTanh (ex - y * fbGain));        // inverting reflection → odd harmonics
        return y * 0.9f;
    }
    inline float modal (int c, float ex) noexcept
    {
        float s = 0.0f;
        for (int m = 0; m < kModes; ++m) s += modes[c][(size_t) m].process (ex) * modeGain[m];
        return s * modalMakeup;
    }
    inline float bodyFormants (int c, float x) noexcept
    {
        float s = x * 0.5f;
        for (auto& f : formant[c]) s += f.process (x) * 3.0f;
        return s;
    }

    float sr = 48000.0f;
    Rng rl, rr;
    Adsr env;
    DelayLine dlL, dlR;
    OnePole loss[2], exLp[2];
    std::array<Allpass1, 4> ap[2];
    std::array<Resonator, kModes> modes[2];
    std::array<Resonator, 3> formant[2];
    float modeGain[kModes] {};
    DcBlock dc[2];
    float period[2] { 100.0f, 100.0f }, fbGain = 0.99f, fieldPh = 0.0f, pulsePh = 0.0f, tailEnergy = 0.0f, modalMakeup = 4.0f;
    int body = 0;
    uint32_t counter = 0;
};
} // namespace bby
