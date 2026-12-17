// BABYAGA — master effects tests (no JUCE).
//   c++ -std=c++17 -O2 -ISource tests/fx_tests.cpp -o fx_tests && ./fx_tests
#include "dsp/BabyagaSynth.h"
#include <cstdio>
#include <complex>
#include <string>
#include <vector>

using namespace bby;
static constexpr double SR = 48000.0;
static int failures = 0;
static constexpr double kPiD = 3.14159265358979323846;   // M_PI is not standard (MSVC)
static void check (const std::string& name, bool ok, const std::string& d = {})
{ if (! ok) ++failures; std::printf ("  %-52s %s %s\n", name.c_str(), ok ? "OK  " : "FAIL", d.c_str()); }
static std::string f2 (double x) { char b[40]; std::snprintf (b, 40, "%.2f", x); return b; }

/** Run an effect stage on a mono-or-stereo signal through FxRack in INSERT mode. */
static void runRack (FxParams p, const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& oL, std::vector<float>& oR)
{
    FxRack r; r.prepare (SR, 512);
    const size_t n = inL.size(); oL.assign (n, 0); oR.assign (n, 0);
    std::vector<float> z (512, 0.0f);
    for (size_t s = 0; s < n; s += 512)
    {
        const int len = (int) std::min<size_t> (512, n - s);
        r.process (inL.data() + s, inR.data() + s, z.data(), z.data(), oL.data() + s, oR.data() + s, len, p, 120.0);
    }
}
static double rms (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) v[i] * v[i]; return std::sqrt (s / std::max<size_t> (1, b - a)); }

/** Magnitude spectrum (Hann) via naive DFT on a few bins of interest. */
static double binDb (const std::vector<float>& x, size_t a, size_t N, double hz)
{
    std::complex<double> acc = 0;
    for (size_t i = 0; i < N; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * kPiD * i / (N - 1));
        acc += std::polar (w * x[a + i], -2 * kPiD * hz * (double) i / SR);
    }
    return 20 * std::log10 (std::abs (acc) / (N * 0.25) + 1e-12);
}

int main()
{
    std::printf ("DELAY\n");
    {
        FxParams p; p.mode = 1; p.delay.on = true; p.delay.sync = true; p.delay.division = 2;   // 1/4 at 120 BPM = 24 000
        p.delay.feedback = 0.5f; p.delay.mix = 1.0f; p.delay.modDepth = 0.0f; p.delay.lowCut = 20.0f; p.delay.highCut = 20000.0f;
        std::vector<float> in (80000, 0.0f), oL, oR; in[100] = 0.3f;   // stays in the linear range of the feedback saturator
        runRack (p, in, in, oL, oR);
        size_t pk = 0; for (size_t i = 1000; i < 40000; ++i) if (std::abs (oL[i]) > std::abs (oL[pk])) pk = i;
        check ("synced 1/4 → echo exactly one beat later", std::abs ((long) pk - (100 + 24000)) <= 2, "at +" + std::to_string ((long) pk - 100));
        size_t pk2 = 40000; for (size_t i = 40000; i < 60000; ++i) if (std::abs (oL[i]) > std::abs (oL[pk2])) pk2 = i;
        const double ratio = rms (oL, pk2 - 200, pk2 + 200) / rms (oL, pk - 200, pk + 200);   // energy, robust to filter smearing
        check ("feedback 0.5 → second repeat ≈ half", ratio > 0.4 && ratio < 0.55, f2 (ratio));
    }
    {
        FxParams p; p.mode = 1; p.delay.on = true; p.delay.mode = DelayPingPong; p.delay.division = 2; p.delay.feedback = 0.6f;
        p.delay.mix = 1.0f; p.delay.modDepth = 0.0f; p.delay.width = 1.0f;
        std::vector<float> in (80000, 0.0f), oL, oR; in[100] = 1.0f;
        runRack (p, in, in, oL, oR);
        const double l1 = rms (oL, 23000, 26000), r1 = rms (oR, 23000, 26000), l2 = rms (oL, 47000, 50000), r2 = rms (oR, 47000, 50000);
        check ("PING-PONG alternates L → R", l1 > r1 * 10 && r2 > l2 * 10, "L1 " + f2 (l1 * 1e3) + " R1 " + f2 (r1 * 1e3) + " L2 " + f2 (l2 * 1e3) + " R2 " + f2 (r2 * 1e3));
    }

    std::printf ("REVERB\n");
    {
        FxParams p; p.mode = 1; p.reverb.on = true; p.reverb.decay = 2.0f; p.reverb.mix = 1.0f; p.reverb.preDelay = 0.0f; p.reverb.early = 0.0f;
        p.reverb.lowCut = 20.0f; p.reverb.highCut = 20000.0f; p.reverb.damping = 0.0f;
        std::vector<float> in (48000 * 4, 0.0f), oL, oR; in[10] = 1.0f;
        runRack (p, in, in, oL, oR);
        // energy decay between 0.3 s and 1.3 s → extrapolate RT60
        const double e1 = rms (oL, 14400, 19200), e2 = rms (oL, 62400, 67200);
        const double dbPerSec = 20 * std::log10 (e1 / e2) / 1.0;
        const double rt60 = 60.0 / dbPerSec;
        check ("RT60 follows DECAY (2.0 s)", rt60 > 1.6 && rt60 < 2.5, f2 (rt60) + " s");
        double sab = 0, saa = 0, sbb = 0; for (size_t i = 4800; i < 48000; ++i) { sab += oL[i] * oR[i]; saa += oL[i] * oL[i]; sbb += oR[i] * oR[i]; }
        const double c = sab / std::sqrt (saa * sbb);
        check ("stereo tail is decorrelated (|corr| < 0.3)", std::abs (c) < 0.3, f2 (c));
    }
    {
        FxParams p; p.mode = 1; p.reverb.on = true; p.reverb.decay = 20.0f; p.reverb.size = 1.0f; p.reverb.mix = 1.0f; p.reverb.diffusion = 1.0f; p.reverb.damping = 0.0f;
        std::vector<float> in (48000 * 6, 0.0f), oL, oR; Rng r (5); for (size_t i = 0; i < 48000; ++i) in[i] = r.bi() * 0.5f;
        runRack (p, in, in, oL, oR);
        float pk = 0; bool fin = true; for (float v : oL) { pk = std::max (pk, std::abs (v)); fin &= std::isfinite (v); }
        const double late = rms (oL, 48000 * 5, 48000 * 6);
        check ("20 s decay, size 1, full diffusion: stable", fin && pk < 4.0f && late < 1.0, "peak " + f2 (pk) + " late rms " + f2 (late));
    }

    std::printf ("DISTORTION / SATURATION\n");
    {
        // 4.5 kHz sine, hard clip at high drive: aliases land in 0.5–4 kHz where no harmonic exists
        const size_t N = 16384; std::vector<float> in (N + 4096), oL, oR;
        for (size_t i = 0; i < in.size(); ++i) in[i] = 0.5f * (float) std::sin (2 * kPiD * 4500.0 * i / SR);
        FxParams p; p.mode = 1; p.dist.on = true; p.dist.mode = DistHard; p.dist.character = 1.0f; p.dist.drive = 30.0f; p.dist.mix = 1.0f; p.dist.output = 0.0f;
        runRack (p, in, in, oL, oR);
        std::vector<float> naive (in.size());
        for (size_t i = 0; i < in.size(); ++i) naive[i] = Distortion::shape (DistHard, in[i] * dbToGain (30.0f), 1.0f);
        auto worstAlias = [&] (const std::vector<float>& x)
        {
            const double ref = binDb (x, 4096, N, 4500.0); double worst = -200;
            for (double hz = 500; hz < 4000; hz += 23.4375) worst = std::max (worst, binDb (x, 4096, N, hz) - ref);
            return worst;
        };
        const double os = worstAlias (oL), nv = worstAlias (naive);
        check ("4× oversampling: aliasing below −60 dBc", os < -60.0, f2 (os) + " dBc (no oversampling: " + f2 (nv) + " dBc)");
        check ("oversampling improves aliasing by > 25 dB", nv - os > 25.0, f2 (nv - os) + " dB");
    }
    {
        bool allOk = true; std::string info;
        for (int m = 0; m < DistModeCount; ++m)
        {
            std::vector<float> in (48000), oL, oR; Rng r (7); for (auto& v : in) v = r.bi() * 0.8f;
            FxParams p; p.mode = 1; p.dist.on = true; p.dist.mode = m; p.dist.drive = 48.0f; p.dist.symmetry = 1.0f; p.dist.character = 1.0f; p.dist.output = 0.0f;
            runRack (p, in, in, oL, oR);
            double dc = 0; float pk = 0; bool fin = true; for (size_t i = 4800; i < oL.size(); ++i) { dc += oL[i]; pk = std::max (pk, std::abs (oL[i])); fin &= std::isfinite (oL[i]); }
            dc /= (double) (oL.size() - 4800);
            allOk &= fin && std::abs (dc) < 0.02 && pk < 3.0f;
            info += std::string (distModeName (m)).substr (0, 4) + " dc " + f2 (dc) + "  ";
        }
        check ("6 modes, max drive + full symmetry: finite, DC removed", allOk, info);
    }
    {
        const size_t N = 16384; std::vector<float> in (N + 4096), oL, oR;
        for (size_t i = 0; i < in.size(); ++i) in[i] = 0.5f * (float) std::sin (2 * kPiD * 440.0 * i / SR);
        FxParams p; p.mode = 1; p.sat.on = true; p.sat.drive = 12.0f; p.sat.bias = 0.0f; p.sat.harmonics = 0.0f; p.sat.warmth = 0.0f; p.sat.mix = 1.0f;
        runRack (p, in, in, oL, oR);
        const double h2a = binDb (oL, 4096, N, 880) - binDb (oL, 4096, N, 440);
        p.sat.harmonics = 1.0f; p.sat.bias = 0.5f;
        runRack (p, in, in, oL, oR);
        const double h2b = binDb (oL, 4096, N, 880) - binDb (oL, 4096, N, 440);
        check ("HARMONICS + BIAS raise the 2nd harmonic", h2b > h2a + 20.0, f2 (h2a) + " → " + f2 (h2b) + " dBc");
    }
    {
        // latency: dist with MIX 0 must be bit-transparent; with MIX 1 at low drive the LF delay must be ≤ 3 samples
        std::vector<float> in (8000, 0.0f), oL, oR; for (size_t i = 0; i < in.size(); ++i) in[i] = (float) std::sin (2 * kPiD * 200.0 * i / SR) * 0.1f;
        FxParams p; p.mode = 1; p.dist.on = true; p.dist.drive = 0.0f; p.dist.mix = 0.0f; p.dist.output = 0.0f;
        runRack (p, in, in, oL, oR);
        double md = 0; for (size_t i = 0; i < in.size(); ++i) md = std::max (md, (double) std::abs (oL[i] - in[i]));
        check ("MIX 0 is transparent", md < 1e-6, f2 (md * 1e6) + " µ");
        p.dist.mix = 1.0f; p.dist.mode = DistSoft; p.dist.character = 0.0f;
        runRack (p, in, in, oL, oR);
        int bestLag = 0; double best = -1;
        for (int lag = 0; lag < 10; ++lag) { double c = 0; for (size_t i = 2000; i < 7000; ++i) c += oL[i] * in[i - lag]; if (c > best) { best = c; bestLag = lag; } }
        check ("oversampled path latency at 200 Hz ≤ 3 samples", bestLag <= 3, std::to_string (bestLag) + " samples");
    }

    std::printf ("SENDS / RACK\n");
    {
        // EJCH note, then silence: reverb tail exists only when the EJCH send is up
        auto tail = [&] (float sendE)
        {
            BabyagaSynth s; s.prepare (SR, 512);
            SynthParams p; p.global.zedOn = false; p.fx.reverb.on = true; p.fx.reverb.mix = 1.0f; p.fx.reverb.decay = 3.0f;
            p.fx.sendEjch[FxReverb] = sendE; p.ejch.env.release = 0.01f;
            s.setParams (p);
            Transport t; t.sampleRate = SR; std::vector<float> L (512), R (512), out;
            for (int b = 0; b < 200; ++b)
            {
                std::vector<MidiEvent> ev; MidiEvent m; m.note = 48; m.value = 0.9f;
                if (b == 0) { m.type = MidiEvent::NoteOn; ev.push_back (m); }
                if (b == 40) { m.type = MidiEvent::NoteOff; ev.push_back (m); }
                s.process (L.data(), R.data(), 512, t, ev.data(), (int) ev.size());
                out.insert (out.end(), L.begin(), L.end());
            }
            return rms (out, 512 * 60, 512 * 120);
        };
        const double off = tail (0.0f), on = tail (1.0f);
        check ("EJCH send → reverb tail after note-off", on > 5e-4 && off < 1e-5, f2 (on * 1e3) + "m vs " + f2 (off * 1e3) + "m");
    }
    {
        // a 2000-sample host block must equal 512-sample processing (internal chunking)
        auto run = [&] (int block)
        {
            BabyagaSynth s; s.prepare (SR, 512);
            SynthParams p; p.fx.delay.on = true; p.fx.reverb.on = true; s.setParams (p);
            Transport t; t.sampleRate = SR; t.playing = true; std::vector<float> L (2000), R (2000), out;
            for (int pos = 0; pos < 8000; pos += block)
            {
                std::vector<MidiEvent> ev; if (pos == 0) { MidiEvent m; m.note = 55; m.value = 0.8f; ev.push_back (m); }
                t.ppqAtStart = pos * t.ppqPerSample();
                s.process (L.data(), R.data(), block, t, ev.data(), (int) ev.size());
                out.insert (out.end(), L.begin(), L.begin() + block);
            }
            return out;
        };
        const auto a = run (2000), b = run (500);
        double md = 0; for (size_t i = 0; i < 8000; ++i) md = std::max (md, (double) std::abs (a[i] - b[i]));
        check ("oversized host blocks are chunked safely", md < 1e-3, "max diff " + f2 (md * 1e3) + "m");
    }

    std::printf ("\n%s — %d failure(s)\n", failures ? "FX TESTS FAILED" : "ALL FX TESTS PASSED", failures);
    return failures ? 1 : 0;
}
