// BABYAGA — VoicePool.h
// Generic polyphonic voice allocation used by EJCH and by each ZED module.
//  · 10 voices (kMaxVoices)
//  · retrigger of an already sounding note reuses its voice
//  · steal order: oldest released voice → oldest held voice
//  · stolen voices get a 3 ms fade before restarting (click-free stealing)
//  · sustain pedal (CC64) and glide source tracking
#pragma once
#include "DspCommon.h"
#include <array>

namespace bby
{
constexpr int kMaxVoices = 10;

struct NoteInfo { int note = 60; float velocity = 1.0f; int channel = 1; };

/** VoiceT must provide:
      void start (const NoteInfo&, float glideFromNote, bool legato)
      void release()
      void steal()          — fast fade, voice reports !isActive() when done
      bool isActive() const
      bool isReleasing() const
*/
template <typename VoiceT>
class VoicePool
{
public:
    std::array<VoiceT, kMaxVoices> voices;

    void noteOn (const NoteInfo& n)
    {
        const float from = lastNote < 0 ? (float) n.note : (float) lastNote;
        lastNote = n.note;

        int idx = findVoiceFor (n.note);
        if (idx < 0) idx = findFree();
        if (idx < 0) idx = findSteal();

        auto& v = voices[(size_t) idx];
        if (v.isActive() && owner[(size_t) idx] != n.note)
        {
            v.steal();
            pending[(size_t) idx] = n; hasPending[(size_t) idx] = true; pendingFrom[(size_t) idx] = from;
        }
        else
        {
            v.start (n, from, false);
        }
        owner[(size_t) idx] = n.note;
        held[(size_t) idx]  = true;
        sustained[(size_t) idx] = false;
        age[(size_t) idx]   = ++clock;
    }

    void noteOff (int note)
    {
        for (int i = 0; i < kMaxVoices; ++i)
            if (owner[(size_t) i] == note && held[(size_t) i])
            {
                held[(size_t) i] = false;
                if (sustainOn) sustained[(size_t) i] = true;
                else { voices[(size_t) i].release(); hasPending[(size_t) i] = false; }
            }
    }

    void setSustain (bool on)
    {
        sustainOn = on;
        if (! on)
            for (int i = 0; i < kMaxVoices; ++i)
                if (sustained[(size_t) i]) { sustained[(size_t) i] = false; voices[(size_t) i].release(); }
    }

    void allNotesOff()
    {
        for (int i = 0; i < kMaxVoices; ++i) { voices[(size_t) i].release(); held[(size_t) i] = sustained[(size_t) i] = hasPending[(size_t) i] = false; }
    }

    /** Call once per block before rendering: starts voices whose steal-fade finished. */
    void servicePending()
    {
        for (int i = 0; i < kMaxVoices; ++i)
            if (hasPending[(size_t) i] && ! voices[(size_t) i].isActive())
            {
                voices[(size_t) i].start (pending[(size_t) i], pendingFrom[(size_t) i], false);
                hasPending[(size_t) i] = false;
            }
    }

    int activeCount() const
    {
        int c = 0; for (auto& v : voices) c += v.isActive() ? 1 : 0; return c;
    }

private:
    int findVoiceFor (int note) const
    {
        for (int i = 0; i < kMaxVoices; ++i) if (owner[(size_t) i] == note && voices[(size_t) i].isActive()) return i;
        return -1;
    }
    int findFree() const
    {
        for (int i = 0; i < kMaxVoices; ++i) if (! voices[(size_t) i].isActive() && ! hasPending[(size_t) i]) return i;
        return -1;
    }
    int findSteal() const
    {
        int best = -1; uint64_t bestAge = ~0ull;
        for (int i = 0; i < kMaxVoices; ++i)   // released voices first
            if (! held[(size_t) i] && ! sustained[(size_t) i] && age[(size_t) i] < bestAge) { bestAge = age[(size_t) i]; best = i; }
        if (best >= 0) return best;
        for (int i = 0; i < kMaxVoices; ++i)
            if (age[(size_t) i] < bestAge) { bestAge = age[(size_t) i]; best = i; }
        return best;
    }

    std::array<int, kMaxVoices>      owner { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
    std::array<bool, kMaxVoices>     held {}, sustained {}, hasPending {};
    std::array<NoteInfo, kMaxVoices> pending {};
    std::array<float, kMaxVoices>    pendingFrom {};
    std::array<uint64_t, kMaxVoices> age {};
    uint64_t clock = 0;
    int lastNote = -1;
    bool sustainOn = false;
};

/** Exponential glide in semitone space (constant time regardless of interval). */
struct Glide
{
    float cur = 60.0f, target = 60.0f, coeff = 0.0f;
    void set (float from, float to, float seconds, double sr)
    {
        cur = from; target = to;
        coeff = seconds <= 0.0005f ? 0.0f : std::exp (-4.6f / (seconds * (float) sr));
    }
    inline float next() noexcept { cur = target + (cur - target) * coeff; return cur; }
};
} // namespace bby
