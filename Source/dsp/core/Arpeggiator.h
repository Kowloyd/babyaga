// BABYAGA — Arpeggiator.h
// Juno-60-style arpeggiator (functional/musical reference only, original code).
//   · modes: UP · DOWN · UP/DOWN (Juno: ends not repeated) · RANDOM · CHORD
//   · octave range 1–4, gate, swing, HOLD, LATCH
//   · sample-accurate: steps are derived from the host ppq position while the
//     transport plays (DAW-locked), or from a free clock (tempo division at host
//     tempo, or a free rate in Hz) when stopped / unsynced
// Pure C++17, no JUCE. The engine feeds note on/off in and receives generated
// note on/off through a callback, one sample at a time.
#pragma once
#include "DspCommon.h"
#include <array>

namespace bby
{
enum ArpMode : int { ArpUp = 0, ArpDown, ArpUpDown, ArpRandom, ArpChord, ArpModeCount };

inline const char* arpModeName (int m)
{
    static const char* n[] { "UP", "DOWN", "UP/DOWN", "RANDOM", "CHORD" };
    return n[std::clamp (m, 0, (int) ArpModeCount - 1)];
}

struct ArpParams
{
    bool  on = false;
    int   mode = ArpUp;
    int   octaves = 1;        // 1..4
    float gate = 0.5f;        // fraction of a step, 0.05..1
    bool  sync = true;        // tempo division (true) or free rate in Hz (false)
    int   division = 7;       // index into kSyncDivisions (7 = 1/16)
    float rate = 8.0f;        // Hz, free mode
    float swing = 0.0f;       // 0..0.75 (delays every second step by up to 3/8 of a step)
    bool  hold = false;       // keep released notes while on (Juno HOLD)
    bool  latch = false;      // pattern continues after release; next chord replaces it
    bool  midiOut = false;
};

class Arpeggiator
{
public:
    static constexpr int kMaxHeld = 32;

    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset()
    {
        numPhys = numSet = numSounding = 0;
        stepCounter = 0; pairPos = 0.0; lastPairPos = -1.0; freeRunning = false; dirUp = true; offCountdown = 0;
    }

    /** Called every block; turning the arp off schedules release of sounding notes. */
    void setParams (const ArpParams& p)
    {
        if (prm.on && ! p.on) pendingAllOff = true;
        if (prm.hold && ! p.hold) dropUnheld = true;
        prm = p;
        prm.octaves = std::clamp (prm.octaves, 1, 4);
        prm.gate = clampf (prm.gate, 0.02f, 1.0f);
        prm.swing = clampf (prm.swing, 0.0f, 0.75f);
    }
    const ArpParams& params() const { return prm; }

    void noteOn (int note, float vel)
    {
        // LATCH: the first key after a full release starts a new pattern.
        // HOLD: notes accumulate until HOLD is switched off (then unheld notes drop out).
        if (prm.latch && ! prm.hold && numPhys == 0) numSet = 0;
        addUnique (phys, numPhys, note);
        addUnique (set, numSet, note);
        velocity = vel;
        if (numSet == 1) restartPattern = true;
    }

    void noteOff (int note)
    {
        removeNote (phys, numPhys, note);
        if (! prm.hold && ! prm.latch) removeNote (set, numSet, note);
    }

    void allNotesOff() { numPhys = 0; numSet = 0; pendingAllOff = true; }

    /** Advance one sample. `emit (bool noteOn, int note, float velocity)` is called for generated events. */
    template <typename Emit>
    void tick (double ppq, bool playing, double bpm, Emit&& emit)
    {
        if (pendingAllOff) { releaseSounding (emit); pendingAllOff = false; }
        if (dropUnheld)
        {
            numSet = 0;
            for (int i = 0; i < numPhys; ++i) addUnique (set, numSet, phys[(size_t) i]);
            dropUnheld = false;
        }
        if (! prm.on) return;

        // gate: note-off countdown
        if (offCountdown > 0 && --offCountdown == 0) releaseSounding (emit);

        if (numSet == 0)
        {
            if (numSounding > 0) releaseSounding (emit);
            freeRunning = false;
            return;
        }

        // ---- step clock, expressed in "pair units" (2 steps) so swing can delay the off-beat step
        const double stepQn = (double) kSyncDivisions[(size_t) std::clamp (prm.division, 0, 11)];
        const double stepSeconds = prm.sync ? stepQn * 60.0 / std::max (1.0, bpm) : 1.0 / std::max (0.05, (double) prm.rate);
        bool fire = false;

        if (prm.sync && playing)
        {
            const double x = std::fmod (ppq / stepQn, 2.0);
            pairPos = x < 0 ? x + 2.0 : x;
            if (restartPattern)
            {   // grid-locked start: wait for the next step, unless the key came just after one (late-key tolerance)
                restartPattern = false; stepCounter = 0; dirUp = true;
                const double intoStep = pairPos < 1.0 ? pairPos : pairPos - (1.0 + (double) prm.swing * 0.5);
                lastPairPos = (intoStep >= 0.0 && intoStep < 0.12) ? -1.0 : pairPos;
            }
            fire = crossed (lastPairPos, pairPos);
            freeRunning = false;
        }
        else
        {
            if (restartPattern || ! freeRunning)
            {   // Juno behaviour when free: the first key fires immediately
                restartPattern = false; freeRunning = true; stepCounter = 0; dirUp = true;
                pairPos = 0.0; lastPairPos = -1.0;
            }
            else
            {
                pairPos += 1.0 / (stepSeconds * sr);
                if (pairPos >= 2.0 - 1.0e-9) pairPos -= 2.0;
                if (pairPos < 0.0) pairPos = 0.0;
            }
            fire = crossed (lastPairPos, pairPos);
        }
        lastPairPos = pairPos;

        if (fire)
        {
            releaseSounding (emit);
            playStep (emit);
            const double gateSamples = stepSeconds * sr * (double) prm.gate;
            offCountdown = std::max (1, (int) gateSamples);
        }
    }

    int heldCount() const { return numSet; }
    /** True while the arp must be ticked (running, or still has notes to release). */
    bool busy() const { return prm.on || numSounding > 0 || pendingAllOff || dropUnheld; }

private:
    /** Did the pair position pass a trigger point (0 = on-beat, 1+swing/2 = off-beat)? */
    bool crossed (double prev, double now) const
    {
        const double off = 1.0 + (double) prm.swing * 0.5;
        if (prev < 0.0) return true;                         // fresh start
        if (now < prev) return true;                         // wrapped through 0 (on-beat)
        return prev < off - 1.0e-9 && now >= off - 1.0e-9;
    }

    template <typename Emit>
    void releaseSounding (Emit& emit)
    {
        for (int i = 0; i < numSounding; ++i) emit (false, sounding[(size_t) i], 0.0f);
        numSounding = 0; offCountdown = 0;
    }

    template <typename Emit>
    void playStep (Emit& emit)
    {
        // sorted, octave-expanded pattern
        std::array<int, kMaxHeld> sorted {}; int n = numSet;
        for (int i = 0; i < n; ++i) sorted[(size_t) i] = set[(size_t) i];
        std::sort (sorted.begin(), sorted.begin() + n);

        if (prm.mode == ArpChord)
        {
            const int oct = stepCounter % prm.octaves;
            for (int i = 0; i < n; ++i) start (emit, sorted[(size_t) i] + 12 * oct);
            ++stepCounter;
            return;
        }

        const int L = n * prm.octaves;
        auto noteAt = [&] (int idx) { return sorted[(size_t) (idx % n)] + 12 * (idx / n); };
        int idx = 0;
        switch (prm.mode)
        {
            case ArpUp:   idx = stepCounter % L; break;
            case ArpDown: idx = L - 1 - (stepCounter % L); break;
            case ArpUpDown:
            {
                if (L == 1) { idx = 0; break; }
                const int period = 2 * L - 2, k = stepCounter % period;
                idx = k < L ? k : period - k;
                break;
            }
            case ArpRandom: idx = (int) (rng.nextU() % (uint32_t) L); break;
            default: break;
        }
        start (emit, noteAt (idx));
        ++stepCounter;
    }

    template <typename Emit>
    void start (Emit& emit, int note)
    {
        note = std::clamp (note, 0, 127);
        emit (true, note, velocity);
        if (numSounding < kMaxHeld) sounding[(size_t) numSounding++] = note;
    }

    static void addUnique (std::array<int, kMaxHeld>& a, int& n, int note)
    {
        for (int i = 0; i < n; ++i) if (a[(size_t) i] == note) return;
        if (n < kMaxHeld) a[(size_t) n++] = note;
    }
    static void removeNote (std::array<int, kMaxHeld>& a, int& n, int note)
    {
        for (int i = 0; i < n; ++i)
            if (a[(size_t) i] == note) { a[(size_t) i] = a[(size_t) (n - 1)]; --n; return; }
    }

    double sr = 48000.0;
    ArpParams prm;
    std::array<int, kMaxHeld> phys {}, set {}, sounding {};
    int numPhys = 0, numSet = 0, numSounding = 0;
    int stepCounter = 0, offCountdown = 0;
    double pairPos = 0.0, lastPairPos = -1.0;
    bool freeRunning = false, restartPattern = false, dirUp = true, pendingAllOff = false, dropUnheld = false;
    float velocity = 0.8f;
    Rng rng { 0xA59E77u };
};
} // namespace bby
