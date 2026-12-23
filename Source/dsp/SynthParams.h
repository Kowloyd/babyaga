// BABYAGA — SynthParams.h
// Plain-data snapshot of every parameter the DSP core reads. The plugin
// wrapper fills this once per block from the host-automatable parameter tree,
// so the core never touches JUCE or any OS API.
#pragma once
#include "core/Envelope.h"
#include "core/Arpeggiator.h"
#include "ejch/MatrixLooper.h"
#include "fx/FxRack.h"
#include <array>
#include <algorithm>
#include <cmath>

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

/** Modulation destinations shared by ZED LFOs and the mod envelope. */
enum ZedModDest : int { ModOff = 0, ModPitch, ModOsc2Pitch, ModCutoff, ModReso, ModWave, ModColor, ModAmp, ModPan, ZedModDestCount };
inline const char* zedModDestName (int d)
{
    static const char* n[] { "OFF", "PITCH", "OSC2 PITCH", "CUTOFF", "RESO", "WAVE", "COLOR", "AMP", "PAN" };
    return n[std::clamp (d, 0, (int) ZedModDestCount - 1)];
}
enum LfoShape : int { LfoSine = 0, LfoTri, LfoSaw, LfoSquare, LfoSH, LfoShapeCount };
inline const char* lfoShapeName (int s) { static const char* n[] { "SINE", "TRI", "SAW", "SQUARE", "S&H" }; return n[std::clamp (s, 0, 4)]; }

struct ZedLfoParams
{
    int   shape = LfoSine;
    float rate = 4.0f;        // Hz (free)
    bool  sync = false;
    int   division = 4;       // kSyncDivisions index when synced
    int   dest = ModOff;
    float amount = 0.0f;      // −1..+1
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
    float wave = 0.5f;         // engine-specific (see ZedEngine.h) — oscillator 1
    float color = 0.0f;        // engine-specific
    int   chorus = 1;          // JUNO only: 0 off, 1 = I, 2 = II

    // ---- EDIT page -------------------------------------------------------
    int   o1Oct = 0, o2Oct = 0;       // −2..+2 octaves
    float o1Fine = 0.0f, o2Fine = 0.0f; // cents −50..+50
    float o1Level = 1.0f, o2Level = 1.0f;
    float o2Wave = 0.5f;              // oscillator 2 wave (independent of osc 1)
    float noise = 0.0f;               // white noise into the filter
    float drive = 0.2f;               // filter drive
    ZedLfoParams lfo[2];
    AdsrParams modEnv { 0.01f, 0.5f, 0.0f, 0.4f };
    int   modEnvDest = 0;             // ZedModDest
    float modEnvAmt = 0.0f;           // −1..+1
    float velAmp = 0.7f, velCut = 0.2f, keyTrack = 0.5f, spread = 0.4f;
};

/** ZED internal routing: link[from][to] amount (0..1) and whether each module reaches the mix. */
struct ZedRoutingParams
{
    float link[3][3] {};      // diagonal unused
    bool  out[3] { true, true, true };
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


// ---------------------------------------------------------------- global patch matrix
/** Sources: 0–5 EM 1–6 · 6 TEXTURE · 7 HYBRID · 8–10 DURMITOR/LOVĆEN/PROKLETIJE · 11 LOOPER.
    Destinations: 0–2 ZED module inputs (their filter) · 3 FIELD resonator · 4 LOOPER input · 5 OUTPUT.
    ZED→ZED links and ZED→OUT live in ZedRoutingParams; EJCH→LOOPER is the looper source selector.
    External inputs are processed by the destination and go to the output only (never re-sent),
    so no audio feedback loop can be built through the matrix. */
constexpr int kPatchSources = 12, kPatchDests = 6;
enum PatchSrc : int { PsEm1 = 0, PsTex = 6, PsHyb = 7, PsZed1 = 8, PsLoop = 11 };
enum PatchDst : int { PdZed1 = 0, PdField = 3, PdLoop = 4, PdOut = 5 };
inline bool patchCellValid (int s, int d)
{
    if (d < 3) return ! (s >= PsZed1 && s < PsLoop);        // ZED→ZED handled by ZedRoutingParams
    if (d == PdLoop) return s >= PsZed1 && s < PsLoop;       // EJCH→loop via source selector; loop→loop invalid
    if (d == PdOut) return s < PsZed1 || s == PsLoop;        // ZED→OUT via ZedRoutingParams
    return true;                                              // FIELD accepts everything
}
enum FieldType : int { FieldLow = 0, FieldBand, FieldHigh, FieldComb, FieldTypeCount };
struct PatchParams
{
    float send[kPatchSources][kPatchDests] {};
    float ring[kNumEmModules][kNumEmModules] {};   // [from][to] ring modulation, only from < to (per voice)
    int   fieldType = FieldBand;
    float fieldFreq = 0.5f, fieldRes = 0.5f, fieldLevel = 0.8f;
    PatchParams() { for (int s = 0; s < 8; ++s) send[s][PdOut] = 1.0f; send[PsLoop][PdOut] = 1.0f; }
};

// ---------------------------------------------------------------- MPE
enum MpeDest : int { MpeOff = 0, MpeAmp, MpeCutoff, MpePitch, MpeVibrato, MpeWave, MpeReso, MpeDestCount };
inline const char* mpeDestName (int d)
{
    static const char* n[] { "OFF", "AMP", "CUTOFF", "PITCH", "VIBRATO", "WAVE", "RESO" };
    return n[std::clamp (d, 0, (int) MpeDestCount - 1)];
}
struct MpeDim { int dest = MpeOff; float amount = 0.5f; float curve = 0.0f; };   // amount −1..+1 · curve −1 (log) .. +1 (exp)
inline float mpeCurve (float x, float curve)
{
    x = std::clamp (x, 0.0f, 1.0f);
    return curve >= 0.0f ? std::pow (x, 1.0f + curve * 3.0f) : 1.0f - std::pow (1.0f - x, 1.0f - curve * 3.0f);
}
struct MpeParams
{
    bool  on = false;
    int   zone = 0;            // 0 LOWER (master ch 1, members 2…) · 1 UPPER (master ch 16, members 15…)
    int   members = 15;        // 1..15
    float bendRange = 48.0f;   // per-note pitch bend range, semitones
    MpeDim pressure { MpeCutoff, 0.5f, 0.0f };
    MpeDim slide    { MpeWave,   0.4f, 0.0f };
    MpeDim strike   { MpeOff,    0.5f, 0.0f };
    float smoothing = 0.3f;    // 0..1 → 1..40 ms
};

// ---------------------------------------------------------------- keyboard split
struct SplitZone
{
    bool  on = true;
    int   lo = 0, hi = 127;
    int   channel = 0;         // 0 = omni
    int   transpose = 0;       // −24..+24
    int   octave = 0;          // −3..+3
    int   velLo = 1, velHi = 127;
    float volume = 1.0f;
};
// ---------------------------------------------------------------- LOCK (protect from RANDOM)
enum LockSection : int { LkEm1 = 0, LkTex = 6, LkHyb, LkEjch, LkEjchArp, LkLooper, LkZed1, LkZedMaster = 14, LkZedArps, LkFx, LkPatch, LkMpeSplit, kNumLockSections };
inline const char* lockSectionName (int i)
{
    static const char* n[] { "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6", "TEXTURE", "HYBRID PM", "EJCH MASTER", "EJCH ARP",
                             "LOOPER", "DURMITOR", "LOV\xc4\x86" "EN", "PROKLETIJE", "ZED MASTER", "ZED ARPS", "EFFECTS", "PATCH MATRIX", "MPE + SPLIT" };
    return n[std::clamp (i, 0, (int) kNumLockSections - 1)];
}

/** Zone 0 → EJCH · 1 → DURMITOR · 2 → LOVĆEN · 3 → PROKLETIJE. Overlapping ranges layer. */
struct SplitParams { bool on = false; std::array<SplitZone, 4> zone; };

struct SynthParams
{
    std::array<EmModuleParams, kNumEmModules> em;
    TextureParams    texture;
    HybridParams     hybrid;
    EjchMasterParams ejch;
    std::array<ZedModuleParams, kNumZedModules> zed;
    ZedMasterParams  zedMaster;
    ZedRoutingParams zedRouting;
    GlobalParams     global;
    ArpParams        ejchArp;
    int              ejchArpTarget = 0;     // see arpTargetMask
    std::array<ArpParams, kNumZedModules> zedArp;
    bool             zedArpLink = false;    // DURMITOR arp drives all three (shared settings + phase)
    LooperParams     looper;
    FxParams         fx;
    PatchParams      patch;
    MpeParams        mpe;
    SplitParams      split;
    std::array<bool, kNumLockSections> locks {};   // GUI/random only — the DSP ignores them
};
} // namespace bby
