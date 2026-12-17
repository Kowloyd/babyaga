// BABYAGA — MatrixLooper.h
// Compact stereo looper for ENGINE ONE.
//   · input: any EJCH source (selected by mask), tapped pre-master inside the engine,
//     so the looper output can never feed back into its own input
//   · SYNC on: loop length = 1/2 … 8 bars at host tempo; the read/write head is derived
//     from the host ppq while the transport plays (phase-locked), otherwise from a
//     free clock at host tempo
//   · SYNC off: the first take defines the loop length (REC … then PLAY or REC off closes
//     the loop); with a RESOLUTION grid the length is rounded to that grid
//   · RESOLUTION: punch-in / punch-out (REC on/off) quantised to OFF · 1/16 · 1/8 · 1/4 · 1 BAR
//   · FEEDBACK: while overdubbing, old material is multiplied by FEEDBACK and passed through a gentle
//     tape-like tone + saturation stage; repeated passes build evolving, self-colouring textures
//   · click-free: 4 ms ramps on record and playback gain; CLEAR is done in chunks so no
//     single audio block clears the whole buffer
//   · 32-cell activity matrix for the GUI (per-cell peak + playhead)
#pragma once
#include "../core/DspCommon.h"
#include <vector>
#include <atomic>

namespace bby
{
struct LooperParams
{
    bool  on = false;
    bool  rec = false;
    bool  play = false;
    bool  clear = false;      // rising edge clears
    bool  sync = true;
    int   length = 1;         // 0: 1/2 bar · 1: 1 bar · 2: 2 bars · 3: 4 bars · 4: 8 bars
    int   resolution = 0;     // 0: off · 1: 1/16 · 2: 1/8 · 3: 1/4 · 4: 1 bar
    float feedback = 0.85f;   // 0..1
    float volume = 0.8f;
    int   source = 0;         // see arpTargetMask (same source list)
};

inline const char* loopLengthName (int i) { static const char* n[] { "1/2 BAR", "1 BAR", "2 BARS", "4 BARS", "8 BARS" }; return n[std::clamp (i, 0, 4)]; }
inline const char* loopResName (int i)    { static const char* n[] { "OFF", "1/16", "1/8", "1/4", "1 BAR" }; return n[std::clamp (i, 0, 4)]; }

class MatrixLooper
{
public:
    static constexpr int kCells = 32;
    static constexpr double kMaxSeconds = 64.0;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        capacity = (int) std::min (kMaxSeconds * sampleRate, 8388608.0);   // ≤ 64 MB total at any rate
        bufL.assign ((size_t) capacity, 0.0f); bufR.assign ((size_t) capacity, 0.0f);
        recGain.prepare (sampleRate, 4.0f); playGain.prepare (sampleRate, 4.0f);
        toneL.setCutoff (9000.0f, sampleRate); toneR.setCutoff (9000.0f, sampleRate);
        resetState();
    }

    void setParams (const LooperParams& p)
    {
        if (p.clear && ! prm.clear) requestClear();
        prm = p;
    }

    /** Process a block: `inL/inR` is the tapped EJCH source signal, output is ADDED to outL/outR. */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const Transport& t)
    {
        serviceClear();
        if (! prm.on && ! running) { decayMeters(); return; }

        const double qnPerSample = t.ppqPerSample();
        const double loopQn = lengthQn();
        const double gridQn = resolutionQn();
        const float fb = clampf (prm.feedback, 0.0f, 1.0f);
        // playback runs while PLAY is on, and also while recording (overdub monitoring of earlier passes)
        playGain.set (prm.on && (prm.play || recActive) && hasContent && ! clearing ? 1.0f : 0.0f);
        toneL.setCutoff (18000.0f - 9000.0f * fb, sr); toneR.setCutoff (18000.0f - 9000.0f * fb, sr);

        for (int i = 0; i < n; ++i)
        {
            const double q = t.ppqAtStart + qnPerSample * i;

            // ---- punch in/out on the RESOLUTION grid -----------------------------------
            const bool wantRec = prm.on && prm.rec && ! clearing;
            if (wantRec != recActive)
            {
                bool now = true;
                if (gridQn > 0.0)
                {
                    const double gq = prm.sync && t.playing ? q : freeQn;
                    const double prev = gq - qnPerSample;
                    now = (long long) std::floor (gq / gridQn) != (long long) std::floor (prev / gridQn);
                }
                if (now) toggleRecording (wantRec, t.bpm);
            }

            // ---- head position ---------------------------------------------------------
            int idx = 0;
            if (prm.sync)
            {
                length = std::clamp ((int) std::lround (loopQn * 60.0 / std::max (1.0, t.bpm) * sr), 1, capacity);
                const double x = (t.playing ? q : freeQn) / loopQn;
                // round (not truncate): floating-point ppq must never make the head jitter by one sample
                idx = (int) (std::llround ((x - std::floor (x)) * (double) length) % (long long) length);
            }
            else if (firstTake)
            {
                idx = takeLen;
                if (takeLen < capacity - 1) ++takeLen; else closeFirstTake (t.bpm);
            }
            else if (length > 0)
            {
                idx = freeIdx; freeIdx = (freeIdx + 1) % length;
            }
            freeQn += qnPerSample;

            // ---- read → write (overdub with feedback) ----------------------------------
            const float rg = recGain.next(), pg = playGain.next();
            const float oldL = bufL[(size_t) idx], oldR = bufR[(size_t) idx];
            if (rg > 1.0e-5f)
            {
                const float keep = lerp (1.0f, fb, rg);
                const float nl = softClip (toneL.lp (oldL) * keep + inL[i] * rg);
                const float nr = softClip (toneR.lp (oldR) * keep + inR[i] * rg);
                bufL[(size_t) idx] = nl; bufR[(size_t) idx] = nr;
                maxUsed = std::max (maxUsed, idx + 1);
                hasContent = true;
                const int cell = cellOf (idx);
                cellPeak[(size_t) cell] = std::max (cellPeak[(size_t) cell], std::max (std::abs (nl), std::abs (nr)));
            }
            if (pg > 1.0e-5f)
            {
                outL[i] += oldL * pg * prm.volume;
                outR[i] += oldR * pg * prm.volume;
            }
            headIdx = idx;
        }
        running = prm.on || recGain.cur > 1.0e-5f || playGain.cur > 1.0e-5f;
        publishMeters();
    }

    // ---- GUI read-outs (written on the audio thread, read on the message thread) ----
    std::atomic<float> position { 0.0f };          // 0..1
    std::atomic<int>   state { 0 };                // 0 empty · 1 stopped · 2 playing · 3 recording · 4 overdubbing · 5 clearing
    std::array<std::atomic<float>, kCells> cells {};

    int loopLengthSamples() const { return length; }
    bool content() const { return hasContent; }

private:
    /** Linear up to ±0.8, then a smooth knee towards ±1 (keeps overdubs bounded without colouring normal levels). */
    static inline float softClip (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= 0.8f) return x;
        return std::copysign (0.8f + 0.2f * fastTanh ((a - 0.8f) * 5.0f), x);
    }

    double lengthQn() const   { static const double q[] { 2.0, 4.0, 8.0, 16.0, 32.0 }; return q[std::clamp (prm.length, 0, 4)]; }
    double resolutionQn() const { static const double q[] { 0.0, 0.25, 0.5, 1.0, 4.0 }; return q[std::clamp (prm.resolution, 0, 4)]; }
    int cellOf (int idx) const { return length > 0 ? std::clamp ((int) ((int64_t) idx * kCells / length), 0, kCells - 1) : 0; }

    void toggleRecording (bool on, double bpm)
    {
        recActive = on;
        recGain.set (on ? 1.0f : 0.0f);
        if (on && ! prm.sync && ! hasContent && ! firstTake) { firstTake = true; takeLen = 0; length = 0; }
        if (! on && firstTake) closeFirstTake (bpm);
    }

    void closeFirstTake (double bpm)
    {
        firstTake = false;
        int len = std::max (1, takeLen);
        const double gq = resolutionQn();
        if (gq > 0.0)
        {   // round the free take to the resolution grid at host tempo
            const double gridSamples = gq * 60.0 / std::max (1.0, bpm) * sr;
            len = std::clamp ((int) std::lround (std::max (1.0, std::round (len / gridSamples)) * gridSamples), 1, capacity);
        }
        length = len; freeIdx = 0;
        recActive = prm.rec; recGain.set (prm.rec ? 1.0f : 0.0f);   // keep overdubbing if REC stays on
    }

    void requestClear() { clearing = true; clearPos = 0; recActive = false; recGain.reset (0.0f); }
    void serviceClear()
    {
        if (! clearing) return;
        const int end = std::min (maxUsed, clearPos + 131072);   // ≤ 1 MB per block
        std::fill (bufL.begin() + clearPos, bufL.begin() + end, 0.0f);
        std::fill (bufR.begin() + clearPos, bufR.begin() + end, 0.0f);
        clearPos = end;
        if (clearPos >= maxUsed)
        {
            clearing = false; hasContent = false; maxUsed = 0; firstTake = false; takeLen = 0;
            if (! prm.sync) length = 0;
            for (auto& c : cellPeak) c = 0.0f;
        }
    }

    void resetState()
    {
        length = 0; maxUsed = 0; takeLen = 0; freeIdx = 0; headIdx = 0; freeQn = 0.0;
        hasContent = recActive = firstTake = clearing = running = false;
        recGain.reset (0.0f); playGain.reset (0.0f);
        for (auto& c : cellPeak) c = 0.0f;
    }

    void decayMeters() { publishMeters(); }
    void publishMeters()
    {
        position = length > 0 ? (float) headIdx / (float) length : 0.0f;
        int s = 0;
        if (clearing) s = 5;
        else if (recActive) s = (hasContent && ! firstTake) ? 4 : 3;
        else if (prm.on && prm.play && hasContent) s = 2;
        else if (hasContent) s = 1;
        state = s;
        for (int i = 0; i < kCells; ++i) cells[(size_t) i] = cellPeak[(size_t) i];
    }

    double sr = 48000.0;
    LooperParams prm;
    std::vector<float> bufL, bufR;
    int capacity = 0, length = 0, maxUsed = 0, takeLen = 0, freeIdx = 0, headIdx = 0, clearPos = 0;
    double freeQn = 0.0;
    bool hasContent = false, recActive = false, firstTake = false, clearing = false, running = false;
    Smoother recGain, playGain;
    OnePole toneL, toneR;
    std::array<float, kCells> cellPeak {};
};
} // namespace bby
