// BABYAGA — Oversampler.h
// 2× and 4× oversampling with elliptic, minimum-phase IIR filters (96 dB image/alias rejection,
// passband 0.45 fs). IIR keeps the group delay at about 2 samples at the base rate, so the
// distortion buses need no host latency compensation and stay phase-coherent with the dry signal
// in the audible range. Coefficients: tools/design_oversampler.py → OversamplerCoeffs.h.
#pragma once
#include "OversamplerCoeffs.h"
#include <cstring>

namespace bby
{
template <int N>
struct SosCascade
{
    const double (*c)[5] = nullptr;
    double z1[(size_t) N] {}, z2[(size_t) N] {};
    void reset() { std::memset (z1, 0, sizeof (z1)); std::memset (z2, 0, sizeof (z2)); }
    inline double process (double x) noexcept
    {
        for (int i = 0; i < N; ++i)
        {   // transposed direct form II
            const double y = c[i][0] * x + z1[i];
            z1[i] = c[i][1] * x - c[i][3] * y + z2[i];
            z2[i] = c[i][2] * x - c[i][4] * y;
            x = y;
        }
        return x;
    }
};

/** One channel. `nl` is applied at the oversampled rate. */
class Oversampler
{
public:
    Oversampler() { up1.c = down1.c = os::kStage1; up2.c = down2.c = os::kStage2; }
    void reset() { up1.reset(); down1.reset(); up2.reset(); down2.reset(); }

    template <typename F>
    inline float process2x (float x, F&& nl) noexcept
    {
        const double a = up1.process (2.0 * x), b = up1.process (0.0);       // zero-stuff + image filter
        const double ya = nl ((float) a), yb = nl ((float) b);
        down1.process (ya);                                                  // anti-alias, keep every 2nd
        return (float) down1.process (yb);
    }

    template <typename F>
    inline float process4x (float x, F&& nl) noexcept
    {
        const double s[2] { up1.process (2.0 * x), up1.process (0.0) };
        double d1[2];
        for (int k = 0; k < 2; ++k)
        {   // stage 2 runs as one continuous stream at 4 fs
            const double u0 = up2.process (2.0 * s[k]), u1 = up2.process (0.0);
            const double y0 = nl ((float) u0), y1 = nl ((float) u1);
            down2.process (y0);
            d1[k] = down2.process (y1);
        }
        down1.process (d1[0]);
        return (float) down1.process (d1[1]);
    }

private:
    SosCascade<os::kStage1Sections> up1, down1;
    SosCascade<os::kStage2Sections> up2, down2;
};
} // namespace bby
