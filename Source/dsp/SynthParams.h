// BABYAGA — SynthParams.h
// Plain-data snapshot of every parameter the DSP core reads. The plugin
// wrapper fills this once per block from the host-automatable parameter tree,
// so the core never touches JUCE or any OS API.
#pragma once
#include "core/Envelope.h"
#include "core/Arpeggiator.h"
#include "ejch/MatrixLooper.h"
#include <array>

namespace bby
{
constexpr int kNumEmModules  = 6;
constexpr int kNumEmModels   = 25;
constexpr int kNumTextureGen = 6;
constexpr int kNumBodies     = 6;
constexpr int kNumZedModules = 3;

struct EmModuleParams
{
    bool  on = true;
    int   model = 0;        // 0..24, see EmSources.h
    float level = 0.7f;     // 0..1
    float tune = 0.0f;      // semitones −36..+36
    float pan = 0.0f;       // −1..+1   (individual output placement)
    float rate = 0.5f;      // 0..1 → division (sync) or 0.1..40 Hz (free)
    bool  sync = true;      // DAW tempo sync for pulsing sources
};

struct TextureParams
{
    bool  on = false;
    std::array<float, kNumTextureGen> gen { 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    float freq = 0.5f;       // 0..1 → ratio 1/8..8 (free, unquantised)
    float tune = 0.0f;       // semitones −36..+36 (musical)
    float harmonics = 0.3f, modulation = 0.2f, width = 0.5f, density = 0.5f,
          intensity = 0.4f, texture = 0.3f, volume = 0.6f;
    bool  sync = true;
};

struct HybridParams
{
    bool  on = false;
    int   body = 0;          // 0 Cello · 1 Metal Plate · 2 Resonant Tube · 3 Metallic String · 4 Wooden Body · 5 Industrial
    AdsrParams env { 0.02f, 0.4f, 0.7f, 0.8f };
    float volume = 0.7f, tune = 0.0f, excite = 0.5f, resonance = 0.7f, damping = 0.4f,
          material = 0.5f, size = 0.5f, modulation = 0.2f, blend = 0.85f;
};

struct EjchMasterParams
{
    float volume = 0.8f;
    bool  glideOn = false; float glideTime = 0.15f; float glidePitch = 0.0f;   // glide pitch −24..+24
    AdsrParams env { 0.005f, 0.3f, 0.85f, 0.5f };
    float morph = 0.0f;   // 0..5 position across the six EM modules
    float spread = 0.3f;  // 0 = single source, 1 = all six equally
    // Self-oscillator
    bool  selfOsc = false, selfSync = false, selfQuantize = true, selfMidiOut = false;
    float selfFreq = 0.4f;  // 0..1 → 20 Hz .. 4 kHz (log)
    float selfRate = 0.5f;  // sync division for re-articulation
};

struct ZedModuleParams
{
    bool  on = true, osc1 = true, osc2 = true;
    float volume = 0.7f;
    float tune = 0.0f;         // −36..+36 semis (osc 1 and 2)
    float detune = 0.07f;      // osc 2 offset in semis (−24..+24)
    float glide = 0.0f;        // −36..+36 semis: start offset the note glides from
    float glideTime = 0.0f;    // seconds
    AdsrParams env { 0.005f, 0.4f, 0.7f, 0.35f };
    float cutoff = 0.65f;      // 0..1 → 20 Hz..20 kHz (log)
    float resonance = 0.2f;    // 0..1
    float hpf = 0.0f;          // 0..1 → 20 Hz..4 kHz
    bool  lpf24 = true;        // LPF slope 24 / 12 dB
    float envAmt = 0.3f;       // −1..+1 envelope → cutoff
    float wave = 0.5f;         // engine-specific (see ZedModule.h)
    float color = 0.0f;        // engine-specific
    int   chorus = 1;          // JUNO only: 0 off, 1 = I, 2 = II
};

struct ZedMasterParams
{
    float volume = 0.8f;
    AdsrParams env { 0.001f, 0.1f, 1.0f, 0.05f };
    float morph = 1.0f;     // 0..2 position across PEAK · PROPHET · JUNO
    float spread = 1.0f;    // 0 = only the morph-selected module, 1 = all equal
    float glideScale = 1.0f;// global glide multiplier on module glide times
};

enum class RibbonTarget { Pitch = 0, Glide, Filter, Modulation, Morph };

struct GlobalParams
{
    float masterVolume = 0.8f;
    float bendRange = 2.0f;    // semitones, 0..24
    float ribbon = 0.5f;       // 0..1, centre = neutral for bipolar targets
    int   ribbonTarget = 0;
    bool  ejchOn = true, zedOn = true;
};

/** EJCH arpeggiator source routing (dropdown). Masks: bits 0–5 EM 1–6, bit 6 texture, bit 7 hybrid. */
inline uint8_t arpTargetMask (int choice)
{
    switch (choice)
    {
        case 0: return 0xFF;               // ALL SOURCES
        case 1: return 0x3F;               // EM MODULES
        case 2: return 0x40;               // TEXTURE
        case 3: return 0x80;               // HYBRID PM
        default: return (uint8_t) (1u << std::clamp (choice - 4, 0, 5));   // EM 1 … EM 6
    }
}

struct SynthParams
{
    std::array<EmModuleParams, kNumEmModules> em;
    TextureParams    texture;
    HybridParams     hybrid;
    EjchMasterParams ejch;
    std::array<ZedModuleParams, kNumZedModules> zed;
    ZedMasterParams  zedMaster;
    GlobalParams     global;
    ArpParams        ejchArp;
    int              ejchArpTarget = 0;     // see arpTargetMask
    std::array<ArpParams, kNumZedModules> zedArp;
    bool             zedArpLink = false;    // DURMITOR arp drives all three (shared settings + phase)
    LooperParams     looper;
};
} // namespace bby
