// BABYAGA — FactoryPresets.h
// Preset banks, scopes and the 1200 factory sounds.
//
//   GLOBAL        100 factory / 100 user   — complete instrument
//   ENGINE ONE    300 factory / 300 user   — EJCH (6 EM modules, texture, hybrid, master, arp, looper settings)
//   HYBRID PM     200 factory / 200 user   — hybrid physical-modelling generator
//   DURMITOR      200 factory / 200 user   — ZED module 1 (+ its arpeggiator)
//   LOVĆEN        200 factory / 200 user   — ZED module 2
//   PROKLETIJE    200 factory / 200 user   — ZED module 3
//
// Factory sounds are built from hand-designed category recipes (sound-design
// "archetypes" per category and per engine) with deterministic, musically
// constrained variation — every preset is a distinct, playable sound; the
// test-suite renders all 1200 and checks level, silence and distinctness.
// Within each category presets are sorted alphabetically.
#pragma once
#include "../SynthParams.h"
#include "../core/DspCommon.h"
#include "FactoryPresetGains.h"
#include <initializer_list>
#include <set>
#include <string>
#include <vector>

namespace bby::presets
{
enum Bank : int { Global = 0, EngineOne, Hybrid, Durmitor, Lovcen, Prokletije, BankCount };

struct BankInfo { const char* name; const char* id; int factory; int user; std::vector<const char*> categories; };

inline const BankInfo& bankInfo (int b)
{
    static const BankInfo info[] {
        { "GLOBAL",      "global",     100, 100, { "BASS", "LEAD", "PAD", "PIANO", "STRINGS", "DRUMS", "FX", "SEQUENCE" } },
        { "ENGINE ONE",  "engine_one", 300, 300, { "BASS", "DRUMS", "LEAD", "PIANO", "PAD", "STRINGS", "FX" } },
        { "HYBRID PM",   "hybrid",     200, 200, { "STRINGS", "BRASS", "WINDS", "PADS", "DRUMS", "BASS" } },
        { "DURMITOR",    "durmitor",   200, 200, { "BASS", "LEAD", "PAD", "DRUMS", "PIANO", "STRINGS" } },
        { "LOV\xc4\x86" "EN", "lovcen", 200, 200, { "BASS", "LEAD", "PAD", "DRUMS", "PIANO", "STRINGS" } },
        { "PROKLETIJE",  "prokletije", 200, 200, { "BASS", "LEAD", "PAD", "DRUMS", "PIANO", "STRINGS" } },
    };
    return info[std::clamp (b, 0, (int) BankCount - 1)];
}

struct Preset { std::string name; int category = 0; SynthParams p; int genIndex = 0; };

// ============================================================== scopes
/** Copy the part of `src` that belongs to bank `b` into `dst`. Locks and looper transport are never touched. */
inline void applyScope (int b, const SynthParams& src, SynthParams& dst)
{
    auto looperSettings = [] (const LooperParams& s, LooperParams& d)
    { d.sync = s.sync; d.length = s.length; d.resolution = s.resolution; d.feedback = s.feedback; d.volume = s.volume; d.source = s.source; };
    switch (b)
    {
        case Global:
        {
            const auto locks = dst.locks;
            const auto lp = dst.looper;
            dst = src;
            dst.locks = locks;
            dst.looper = lp; looperSettings (src.looper, dst.looper); dst.looper.on = src.looper.on;
            break;
        }
        case EngineOne:
            dst.em = src.em; dst.texture = src.texture; dst.hybrid = src.hybrid; dst.ejch = src.ejch;
            dst.ejchArp = src.ejchArp; dst.ejchArpTarget = src.ejchArpTarget;
            std::copy (&src.patch.ring[0][0], &src.patch.ring[0][0] + kNumEmModules * kNumEmModules, &dst.patch.ring[0][0]);
            looperSettings (src.looper, dst.looper);
            break;
        case Hybrid: dst.hybrid = src.hybrid; break;
        default:
        {
            const size_t k = (size_t) (b - Durmitor);
            dst.zed[k] = src.zed[k]; dst.zedArp[k] = src.zedArp[k];
            break;
        }
    }
}

// ============================================================== generator
namespace detail
{
struct Gen
{
    Rng r;
    explicit Gen (uint32_t seed) : r (seed * 2654435761u + 977u) { for (int i = 0; i < 4; ++i) r.nextU(); }
    float u() { return r.uni(); }
    float range (float a, float b) { return a + (b - a) * r.uni(); }
    int   pick (int n) { return (int) (r.nextU() % (uint32_t) n); }
    bool  chance (float p) { return r.uni() < p; }
    std::vector<std::string> hint;   // nouns that fit the sound actually generated (drums)
    template <typename T, size_t N> T of (const T (&a)[N]) { return a[r.nextU() % N]; }
    template <typename T> T of (std::initializer_list<T> l) { return *(l.begin() + (r.nextU() % l.size())); }
};

inline const std::vector<std::string>& adjectives()
{
    static const std::vector<std::string> a {
        "Amber", "Arc", "Ash", "Bent", "Bitter", "Black", "Brass", "Bright", "Broken", "Burnt", "Carbon", "Chrome", "Clear",
        "Cobalt", "Cold", "Copper", "Dark", "Dead", "Deep", "Distant", "Dirty", "Dust", "Electric", "Feral", "Ferrous",
        "Frozen", "Ghost", "Glass", "Grave", "Grey", "Hard", "Heavy", "Hidden", "High", "Hollow", "Hot", "Inner", "Iron",
        "Live", "Lost", "Low", "Lunar", "Magnetic", "Midnight", "Molten", "Morning", "Mountain", "Narrow", "Neon", "Night",
        "Northern", "Oak", "Old", "Outer", "Pale", "Pine", "Polar", "Raven", "Raw", "Rural", "Rusty", "Sacred", "Salt",
        "Shielded", "Signal", "Silent", "Slate", "Slow", "Smoke", "Soft", "Solar", "Southern", "Static", "Stone", "Storm",
        "Sweet", "Tidal", "Twin", "Urban", "Velvet", "Wide", "Wild", "Wolf", "Zinc", "Quiet", "Sharp", "Faded", "Golden",
        "Silver", "Rough", "Warm", "Lazy", "Restless", "Humming", "Buried", "Floating", "Winter", "Summer", "Autumn", "Spring" };
    return a;
}

inline const std::vector<std::string>& nouns (const std::string& cat)
{
    static const std::vector<std::string> bass { "Bass", "Sub", "Floor", "Anchor", "Root", "Rumble", "Weight", "Keel", "Mover", "Groove",
                                                 "Thump", "Undertow", "Bottom", "Slab", "Engine", "Trunk", "Bedrock", "Ballast", "Cellar", "Furnace" };
    static const std::vector<std::string> lead { "Lead", "Whistle", "Cry", "Blade", "Beam", "Voice", "Spark", "Needle", "Flare", "Call",
                                                 "Siren", "Arrow", "Solo", "Wire", "Hook", "Edge", "Lance", "Comet", "Laser", "Howl" };
    static const std::vector<std::string> pad  { "Pad", "Field", "Fog", "Haze", "Cloud", "Drift", "Horizon", "Glow", "Veil", "Halo",
                                                 "Bloom", "Tide", "Aura", "Dawn", "Mist", "Plain", "Valley", "Expanse", "Ether", "Aurora" };
    static const std::vector<std::string> piano{ "Piano", "Keys", "Tines", "Hammer", "Felt", "Upright", "Grand", "Clav", "Bell", "Mallet",
                                                 "Toybox", "Harp", "Celesta", "Chime", "Ivory", "Cabinet", "Parlour", "Studio", "Music Box", "Dulcimer" };
    static const std::vector<std::string> str  { "Strings", "Bow", "Ensemble", "Section", "Quartet", "Viola", "Cello", "Fiddle", "Orchestra", "Legato",
                                                 "Tremolo", "Gut", "Bridge", "Arco", "Lament", "Swell", "Consort", "Chamber", "Elegy", "Serenade" };
    static const std::vector<std::string> drum { "Kick", "Snare", "Hat", "Tom", "Clap", "Perc", "Rim", "Shaker", "Gong", "Anvil",
                                                 "Click", "Knock", "Hit", "Crash", "Tick", "Thud", "Clang", "Block", "Zap", "Tabla" };
    static const std::vector<std::string> fx   { "Static", "Glitch", "Radio", "Burst", "Interference", "Noise", "Transmission", "Hum", "Crackle", "Swarm",
                                                 "Machine", "Relay", "Scanner", "Warning", "Fault", "Surge", "Leak", "Drone", "Pylon", "Antenna" };
    static const std::vector<std::string> brass{ "Brass", "Horn", "Trumpet", "Tuba", "Fanfare", "Bugle", "Trombone", "Flugel", "Cornet", "Herald",
                                                 "Sousaphone", "Euphonium", "Clarion", "Signal Horn", "Alphorn", "Mellophone", "Brass Choir", "Blast", "Salute", "Parade" };
    static const std::vector<std::string> wind { "Flute", "Reed", "Breath", "Pipe", "Ocarina", "Clarinet", "Whistle", "Shawm", "Duduk", "Pan Flute",
                                                 "Kaval", "Frula", "Gajde", "Recorder", "Oboe", "Bassoon", "Fife", "Zurna", "Dvojnice", "Piccolo" };
    static const std::vector<std::string> seq  { "Sequence", "Arp", "Cycle", "Pattern", "Loop", "Ostinato", "Run", "Spiral", "Motor", "Clockwork",
                                                 "Pulse", "Stepper", "Carousel", "Ticker", "Conveyor", "Shuttle", "Turbine", "Generator", "Relay Chain", "Dynamo" };
    if (cat == "BASS") return bass;
    if (cat == "LEAD") return lead;
    if (cat == "PAD" || cat == "PADS") return pad;
    if (cat == "PIANO") return piano;
    if (cat == "STRINGS") return str;
    if (cat == "DRUMS") return drum;
    if (cat == "BRASS") return brass;
    if (cat == "WINDS") return wind;
    if (cat == "SEQUENCE") return seq;
    return fx;
}

// ---------------------------------------------------------------- EJCH helpers
/** Light up `n` consecutive EM modules starting at `start` and centre the morph window on them. */
inline void emWindow (SynthParams& p, int start, int n)
{
    n = std::clamp (n, 1, 6); start = std::clamp (start, 0, 6 - n);
    for (int i = 0; i < 6; ++i) p.em[(size_t) i].on = i >= start && i < start + n;
    p.ejch.morph = (float) start + (float) (n - 1) * 0.5f;
    p.ejch.spread = std::clamp (((float) n * 0.5f + 0.35f - 0.75f) / 5.25f + 0.04f, 0.0f, 1.0f);
}
inline void emSet (SynthParams& p, int i, int model, float level, float tune, float pan, float rate = 0.5f, bool sync = true)
{
    auto& m = p.em[(size_t) i]; m.model = model; m.level = level; m.tune = tune; m.pan = pan; m.rate = rate; m.sync = sync;
}

constexpr int kTonal[] { 0, 2, 4, 6, 8, 9, 10, 12, 13, 15 };
constexpr int kPerc[]  { 1, 3, 5, 7, 11, 14, 16, 17, 18, 23 };
constexpr int kNoise[] { 19, 20, 21, 22, 24 };

inline void ejchRecipe (SynthParams& p, const std::string& cat, Gen& g)
{
    p.texture.on = false; p.hybrid.on = false; p.ejchArp = ArpParams {};
    for (auto& row : p.patch.ring) for (auto& c : row) c = 0.0f;
    p.ejch.glideOn = false; p.ejch.selfOsc = false;
    auto& e = p.ejch;
    const float spreadPan = g.range (0.1f, 0.6f);
    auto tonalSet = [&] (int start, int n, const float* tunes, int nt, float lvlLo, float lvlHi)
    {
        emWindow (p, start, n);
        for (int i = start; i < start + n; ++i)
        {   // one RNG call per statement: identical presets on every compiler (argument order is unspecified)
            const int model = g.of (kTonal);
            const float lvl = g.range (lvlLo, lvlHi);
            const float tn = tunes[g.pick (nt)];
            const float rate = g.range (0.2f, 0.7f);
            const bool sync = g.chance (0.8f);
            emSet (p, i, model, lvl, tn, (i - start - (n - 1) * 0.5f) * spreadPan, rate, sync);
        }
    };
    if (cat == "BASS")
    {
        const float t[] { -24, -12, -12, -12, -5, 0 };
        { const int st0 = g.pick (4); const int cnt = 1 + g.pick (3); tonalSet (st0, cnt, t, 6, 0.6f, 0.9f); }
        { const auto t0_ = g.range (0.001f, 0.012f); const auto t1_ = g.range (0.15f, 0.7f); const auto t2_ = g.range (0.25f, 0.8f); const auto t3_ = g.range (0.08f, 0.3f); e.env = { t0_, t1_, t2_, t3_ }; }
        if (g.chance (0.4f)) { p.hybrid.on = true; p.hybrid.body = g.chance (0.5f) ? 0 : 3; p.hybrid.tune = -12; p.hybrid.volume = g.range (0.25f, 0.45f);
                               p.hybrid.env = { 0.003f, g.range (0.2f, 0.6f), 0.4f, 0.2f }; p.hybrid.excite = g.range (0.5f, 0.8f); }
        if (g.chance (0.3f)) { e.glideOn = true; e.glideTime = g.range (0.04f, 0.15f); e.glidePitch = g.chance (0.5f) ? -12.0f : 0.0f; }
        e.volume = g.range (0.7f, 0.85f);
    }
    else if (cat == "DRUMS")
    {
        const int n = 1 + g.pick (3), start = g.pick (7 - n);
        emWindow (p, start, n);
        for (int i = start; i < start + n; ++i)
        {
            const int model = g.chance (0.7f) ? g.of (kPerc) : g.of (kNoise);
            const float lvl = g.range (0.6f, 0.95f);
            const float tn = g.range (-12.0f, 12.0f);
            const float pan = g.range (-0.4f, 0.4f);
            const float rate = g.range (0.3f, 0.9f);
            const bool sync = g.chance (0.5f);
            emSet (p, i, model, lvl, tn, pan, rate, sync);
        }
        { const auto t0_ = 0.001f; const auto t1_ = g.range (0.15f, 0.7f); const auto t2_ = g.chance (0.2f) ? g.range (0.05f, 0.2f) : 0.0f; const auto t3_ = g.range (0.12f, 0.4f); e.env = { t0_, t1_, t2_, t3_ }; }
        g.hint = { "Perc", "Click", "Knock", "Hit", "Tick", "Glitch Kit", "Static Hit", "Spark", "Crackle", "Snap" };
        if (g.chance (0.55f))
        {
            p.hybrid.on = true; p.hybrid.body = g.of<int> ({ 1, 4, 5, 5 });
            g.hint = p.hybrid.body == 1 ? std::vector<std::string> { "Gong", "Crash", "Clang", "Cymbal" }
                   : p.hybrid.body == 4 ? std::vector<std::string> { "Block", "Knock", "Tom", "Cajon" }
                                        : std::vector<std::string> { "Anvil", "Hit", "Clank", "Forge" };
            { const auto t0_ = 0.001f; const auto t1_ = g.range (0.2f, 0.8f); const auto t2_ = 0.0f; const auto t3_ = g.range (0.15f, 0.5f); p.hybrid.env = { t0_, t1_, t2_, t3_ }; }
            p.hybrid.excite = g.range (0.7f, 1.0f); p.hybrid.damping = g.range (0.2f, 0.8f); p.hybrid.material = g.u();
            p.hybrid.size = g.u(); p.hybrid.tune = g.range (-12.0f, 12.0f); p.hybrid.volume = g.range (0.35f, 0.6f);
        }
        if (g.chance (0.3f)) { p.texture.on = true; for (auto& x : p.texture.gen) x = 0; p.texture.gen[3] = g.range (0.5f, 0.9f); p.texture.volume = 0.45f; p.texture.density = g.range (0.4f, 0.9f); }
        e.volume = g.range (0.7f, 0.85f);
    }
    else if (cat == "LEAD")
    {
        const float t[] { 0, 0, 12, 7, -12, 12 };
        { const int st0 = g.pick (5); const int cnt = 1 + g.pick (2); tonalSet (st0, cnt, t, 6, 0.65f, 0.9f); }
        { const auto t0_ = g.range (0.002f, 0.03f); const auto t1_ = g.range (0.2f, 0.6f); const auto t2_ = g.range (0.65f, 0.95f); const auto t3_ = g.range (0.12f, 0.45f); e.env = { t0_, t1_, t2_, t3_ }; }
        if (g.chance (0.5f)) { e.glideOn = true; e.glideTime = g.range (0.03f, 0.18f); e.glidePitch = 0.0f; }
        if (g.chance (0.35f)) { const int a = g.pick (5); p.patch.ring[a][a + 1] = g.range (0.25f, 0.7f); p.em[(size_t) a].on = true; p.em[(size_t) a + 1].on = true; }
        e.volume = g.range (0.65f, 0.8f);
    }
    else if (cat == "PIANO")
    {
        const float t[] { 0, 0, 12, -12, 19 };
        { const int st0 = g.pick (5); const int cnt = 1 + g.pick (2); tonalSet (st0, cnt, t, 5, 0.45f, 0.7f); }
        { const auto t0_ = 0.001f; const auto t1_ = g.range (0.8f, 2.5f); const auto t2_ = g.range (0.0f, 0.12f); const auto t3_ = g.range (0.25f, 0.7f); e.env = { t0_, t1_, t2_, t3_ }; }
        p.hybrid.on = true; p.hybrid.body = g.chance (0.6f) ? 4 : 3;
        { const auto t0_ = 0.001f; const auto t1_ = g.range (1.0f, 3.0f); const auto t2_ = 0.0f; const auto t3_ = g.range (0.3f, 0.8f); p.hybrid.env = { t0_, t1_, t2_, t3_ }; }
        p.hybrid.excite = g.range (0.6f, 0.95f); p.hybrid.resonance = g.range (0.6f, 0.9f); p.hybrid.damping = g.range (0.2f, 0.5f);
        p.hybrid.material = g.range (0.3f, 0.9f); p.hybrid.size = g.range (0.3f, 0.7f); p.hybrid.blend = g.range (0.8f, 1.0f); p.hybrid.volume = g.range (0.45f, 0.65f);
        e.volume = g.range (0.7f, 0.85f);
    }
    else if (cat == "PAD")
    {
        const float t[] { 0, 0, 7, 12, -12, 5, 19 };
        { const int st0 = g.pick (3); const int cnt = 3 + g.pick (3); tonalSet (st0, cnt, t, 7, 0.45f, 0.75f); }
        { const auto t0_ = g.range (0.5f, 2.2f); const auto t1_ = g.range (0.8f, 2.0f); const auto t2_ = g.range (0.75f, 1.0f); const auto t3_ = g.range (1.5f, 4.0f); e.env = { t0_, t1_, t2_, t3_ }; }
        p.texture.on = g.chance (0.6f);
        for (auto& x : p.texture.gen) x = 0.0f;
        p.texture.gen[5] = g.range (0.4f, 0.8f); { const size_t k = (size_t) g.pick (5); p.texture.gen[k] = g.range (0.2f, 0.5f); }
        p.texture.modulation = g.range (0.2f, 0.6f); p.texture.width = g.range (0.5f, 0.9f); p.texture.volume = g.range (0.3f, 0.5f);
        if (g.chance (0.35f)) { p.hybrid.on = true; p.hybrid.body = g.chance (0.5f) ? 1 : 3; { const auto t0_ = g.range (0.8f, 2.0f); const auto t1_ = 1.0f; const auto t2_ = 0.8f; const auto t3_ = g.range (2.0f, 4.0f); p.hybrid.env = { t0_, t1_, t2_, t3_ }; }
                                p.hybrid.excite = g.range (0.25f, 0.45f); p.hybrid.volume = 0.35f; p.hybrid.modulation = g.range (0.3f, 0.6f); }
        e.volume = g.range (0.65f, 0.8f);
    }
    else if (cat == "STRINGS")
    {
        const float t[] { 0, 0, 12, -12 };
        { const int st0 = g.pick (4); const int cnt = 1 + g.pick (3); tonalSet (st0, cnt, t, 4, 0.35f, 0.6f); }
        { const auto t0_ = g.range (0.08f, 0.45f); const auto t1_ = g.range (0.5f, 1.5f); const auto t2_ = g.range (0.85f, 1.0f); const auto t3_ = g.range (0.5f, 1.3f); e.env = { t0_, t1_, t2_, t3_ }; }
        p.hybrid.on = true; p.hybrid.body = g.chance (0.65f) ? 0 : 3;
        { const auto t0_ = g.range (0.1f, 0.5f); const auto t1_ = 1.0f; const auto t2_ = 0.9f; const auto t3_ = g.range (0.6f, 1.4f); p.hybrid.env = { t0_, t1_, t2_, t3_ }; }
        p.hybrid.excite = g.range (0.35f, 0.6f); p.hybrid.resonance = g.range (0.7f, 0.95f); p.hybrid.damping = g.range (0.15f, 0.4f);
        p.hybrid.material = g.range (0.2f, 0.6f); p.hybrid.size = g.range (0.4f, 0.8f); p.hybrid.modulation = g.range (0.15f, 0.4f);
        p.hybrid.blend = g.range (0.85f, 1.0f); p.hybrid.volume = g.range (0.5f, 0.7f);
        e.volume = g.range (0.7f, 0.85f);
    }
    else   // FX
    {
        const int n = 2 + g.pick (4), start = g.pick (7 - n);
        emWindow (p, start, n);
        for (int i = start; i < start + n; ++i)
        {
            const int model = g.pick (25);
            const float lvl = g.range (0.5f, 0.9f);
            const float tn = g.range (-24.0f, 24.0f);
            const float pan = g.range (-0.8f, 0.8f);
            const float rate = g.u();
            const bool sync = g.chance (0.5f);
            emSet (p, i, model, lvl, tn, pan, rate, sync);
        }
        { const auto t0_ = g.range (0.01f, 1.5f); const auto t1_ = g.range (0.3f, 2.0f); const auto t2_ = g.range (0.4f, 1.0f); const auto t3_ = g.range (0.5f, 3.0f); e.env = { t0_, t1_, t2_, t3_ }; }
        p.texture.on = true;
        for (auto& x : p.texture.gen) x = g.chance (0.4f) ? g.range (0.3f, 0.9f) : 0.0f;
        { const size_t k = (size_t) g.pick (6); p.texture.gen[k] = g.range (0.5f, 0.9f); }
        p.texture.freq = g.u(); p.texture.harmonics = g.u(); p.texture.modulation = g.u(); p.texture.intensity = g.range (0.2f, 0.8f);
        p.texture.density = g.u(); p.texture.texture = g.u(); p.texture.volume = g.range (0.35f, 0.6f); p.texture.sync = g.chance (0.5f);
        if (g.chance (0.5f)) { const int a = start; p.patch.ring[a][std::min (5, a + 1)] = g.range (0.3f, 0.9f); }
        if (g.chance (0.4f)) { e.glideOn = true; e.glideTime = g.range (0.2f, 1.5f); e.glidePitch = g.range (-24.0f, 24.0f); }
        e.volume = g.range (0.6f, 0.75f);
    }
}

// ---------------------------------------------------------------- HYBRID recipes
inline void hybridRecipe (HybridParams& h, const std::string& cat, Gen& g)
{
    h.on = true; h.blend = g.range (0.75f, 1.0f);
    if (cat == "STRINGS")
    {
        h.body = g.chance (0.6f) ? 0 : 3; h.excite = g.range (0.35f, 0.62f); h.resonance = g.range (0.7f, 0.95f);
        h.damping = g.range (0.15f, 0.4f); h.material = g.range (0.2f, 0.65f); h.size = g.range (0.35f, 0.8f);
        h.modulation = g.range (0.1f, 0.4f); { const auto t0_ = g.range (0.04f, 0.4f); const auto t1_ = 1.0f; const auto t2_ = g.range (0.8f, 1.0f); const auto t3_ = g.range (0.4f, 1.4f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.of<float> ({ 0, 0, 0, -12, 12 });
    }
    else if (cat == "BRASS")
    {
        h.body = g.chance (0.75f) ? 2 : 5; h.excite = g.range (0.65f, 0.95f); h.resonance = g.range (0.6f, 0.9f);
        h.damping = g.range (0.25f, 0.55f); h.material = g.range (0.5f, 0.95f); h.size = g.range (0.3f, 0.7f);
        h.modulation = g.range (0.05f, 0.25f); { const auto t0_ = g.range (0.02f, 0.12f); const auto t1_ = g.range (0.3f, 0.8f); const auto t2_ = g.range (0.7f, 0.95f); const auto t3_ = g.range (0.15f, 0.5f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.of<float> ({ 0, 0, -12, 12 });
    }
    else if (cat == "WINDS")
    {
        h.body = g.chance (0.65f) ? 2 : 4; h.excite = g.range (0.4f, 0.65f); h.resonance = g.range (0.55f, 0.85f);
        h.damping = g.range (0.3f, 0.65f); h.material = g.range (0.05f, 0.45f); h.size = g.range (0.15f, 0.55f);
        h.modulation = g.range (0.2f, 0.55f); { const auto t0_ = g.range (0.05f, 0.2f); const auto t1_ = g.range (0.3f, 0.8f); const auto t2_ = g.range (0.75f, 0.95f); const auto t3_ = g.range (0.15f, 0.45f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.of<float> ({ 0, 12, 12, 0, 24 });
    }
    else if (cat == "PADS")
    {
        h.body = g.of<int> ({ 0, 1, 3, 1 }); h.excite = g.range (0.35f, 0.6f); h.resonance = g.range (0.75f, 0.97f);
        h.damping = g.range (0.1f, 0.35f); h.material = g.u(); h.size = g.range (0.6f, 1.0f);
        h.modulation = g.range (0.3f, 0.7f); { const auto t0_ = g.range (0.6f, 2.5f); const auto t1_ = 1.5f; const auto t2_ = g.range (0.8f, 1.0f); const auto t3_ = g.range (2.0f, 4.5f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.of<float> ({ 0, 0, 12, -12, 7 });
    }
    else if (cat == "DRUMS")
    {
        h.body = g.of<int> ({ 1, 4, 5, 5, 2 }); h.excite = g.range (0.7f, 1.0f);
        static const std::vector<std::string> hn[] { {}, { "Gong", "Crash", "Bell Plate", "Cymbal" }, { "Thud", "Pipe Hit", "Boom", "Barrel" },
                                                     {}, { "Block", "Knock", "Tom", "Cajon" }, { "Anvil", "Hit", "Clank", "Forge" } };
        g.hint = hn[h.body]; h.resonance = g.range (0.3f, 0.85f);
        h.damping = g.range (0.25f, 0.85f); h.material = g.u(); h.size = g.u();
        h.modulation = g.range (0.0f, 0.4f); { const auto t0_ = 0.001f; const auto t1_ = g.range (0.2f, 0.9f); const auto t2_ = 0.0f; const auto t3_ = g.range (0.15f, 0.6f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.range (-18.0f, 12.0f);
    }
    else   // BASS
    {
        h.body = g.of<int> ({ 0, 3, 4, 5 }); h.excite = g.range (0.5f, 0.85f); h.resonance = g.range (0.6f, 0.9f);
        h.damping = g.range (0.25f, 0.55f); h.material = g.range (0.2f, 0.8f); h.size = g.range (0.5f, 0.95f);
        h.modulation = g.range (0.0f, 0.25f); { const auto t0_ = g.range (0.001f, 0.02f); const auto t1_ = g.range (0.25f, 0.9f); const auto t2_ = g.range (0.2f, 0.7f); const auto t3_ = g.range (0.1f, 0.35f); h.env = { t0_, t1_, t2_, t3_ }; }
        h.tune = g.of<float> ({ -12, -12, -24, 0 });
    }
    h.volume = g.range (0.55f, 0.75f);
}

// ---------------------------------------------------------------- ZED recipes
inline void zedRecipe (ZedModuleParams& z, ArpParams& arp, int type, const std::string& cat, Gen& g)
{
    z = ZedModuleParams {}; arp = ArpParams {};
    z.on = true; z.osc1 = true; z.osc2 = true;
    for (auto& l : z.lfo) l = ZedLfoParams {};
    z.modEnvDest = ModOff; z.modEnvAmt = 0.0f; z.noise = 0.0f; z.glide = 0.0f; z.glideTime = 0.0f;
    z.chorus = type == 2 ? 1 + g.pick (2) : 0;
    auto waveFor = [&] { return type == 0 ? g.range (0.3f, 0.75f) : type == 1 ? g.range (0.0f, 0.6f) : g.range (0.1f, 0.8f); };
    if (cat == "BASS")
    {
        z.o1Oct = -1; z.o2Oct = g.chance (0.4f) ? -1 : 0;
        z.detune = g.of<float> ({ 0.07f, -0.08f, 0.0f, -12.0f, 7.0f, 0.12f });
        { const auto t0_ = g.range (0.001f, 0.008f); const auto t1_ = g.range (0.15f, 0.7f); const auto t2_ = g.range (0.2f, 0.75f); const auto t3_ = g.range (0.06f, 0.25f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = g.range (0.28f, 0.5f); z.resonance = g.range (0.05f, 0.65f); z.envAmt = g.range (0.25f, 0.65f); z.lpf24 = g.chance (0.8f);
        z.wave = waveFor(); z.o2Wave = waveFor();
        z.color = type == 2 ? g.range (0.3f, 0.8f) : g.chance (0.3f) ? g.range (0.1f, 0.4f) : 0.0f;
        z.drive = g.range (0.1f, 0.6f); z.keyTrack = 0.3f; z.velCut = g.range (0.1f, 0.4f);
        if (g.chance (0.3f)) { z.glide = g.chance (0.5f) ? -12.0f : 12.0f; z.glideTime = g.range (0.04f, 0.12f); }
        z.chorus = type == 2 && g.chance (0.5f) ? 1 : 0;
        z.volume = g.range (0.7f, 0.85f);
    }
    else if (cat == "LEAD")
    {
        z.detune = g.of<float> ({ 0.07f, 0.12f, 7.0f, 12.0f, -12.0f, 0.05f });
        { const auto t0_ = g.range (0.002f, 0.02f); const auto t1_ = g.range (0.2f, 0.6f); const auto t2_ = g.range (0.65f, 0.95f); const auto t3_ = g.range (0.1f, 0.4f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = g.range (0.5f, 0.8f); z.resonance = g.range (0.15f, 0.55f); z.envAmt = g.range (0.1f, 0.45f);
        z.wave = waveFor(); z.o2Wave = waveFor();
        z.color = type == 1 && g.chance (0.4f) ? g.range (0.2f, 0.7f) : type == 0 ? g.range (0.0f, 0.4f) : g.range (0.0f, 0.3f);
        z.glideTime = g.chance (0.6f) ? g.range (0.03f, 0.12f) : 0.0f;
        { const auto t0_ = LfoSine; const auto t1_ = g.range (4.5f, 6.0f); const auto t2_ = false; const auto t3_ = 4; const auto t4_ = ModPitch; const auto t5_ = g.range (0.03f, 0.08f); z.lfo[0] = { t0_, t1_, t2_, t3_, t4_, t5_ }; }
        z.drive = g.range (0.1f, 0.5f); z.velCut = 0.3f;
        z.volume = g.range (0.6f, 0.78f);
    }
    else if (cat == "PAD")
    {
        z.detune = g.of<float> ({ 0.08f, 0.12f, 0.15f, 7.0f, 12.0f, -12.0f });
        { const auto t0_ = g.range (0.4f, 2.0f); const auto t1_ = g.range (0.8f, 2.0f); const auto t2_ = g.range (0.75f, 1.0f); const auto t3_ = g.range (1.2f, 3.5f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = g.range (0.42f, 0.7f); z.resonance = g.range (0.05f, 0.45f); z.envAmt = g.range (0.0f, 0.25f);
        z.wave = waveFor(); z.o2Wave = waveFor(); z.color = type == 0 ? g.range (0.0f, 0.3f) : type == 2 ? g.range (0.0f, 0.3f) : 0.0f;
        { const auto t0_ = g.chance (0.5f) ? LfoTri : LfoSine; const auto t1_ = g.range (0.1f, 0.6f); const auto t2_ = false; const auto t3_ = 4; const auto t4_ = ModCutoff; const auto t5_ = g.range (0.1f, 0.3f); z.lfo[0] = { t0_, t1_, t2_, t3_, t4_, t5_ }; }
        { const auto t0_ = LfoSine; const auto t1_ = g.range (0.08f, 0.3f); const auto t2_ = false; const auto t3_ = 4; const auto t4_ = ModPan; const auto t5_ = g.range (0.3f, 0.7f); if (g.chance (0.4f)) z.lfo[1] = { t0_, t1_, t2_, t3_, t4_, t5_ }; }
        z.spread = g.range (0.6f, 0.95f); z.chorus = type == 2 ? 2 : 0;
        z.volume = g.range (0.6f, 0.78f);
    }
    else if (cat == "DRUMS")
    {
        // 0 kick · 1 snare · 2 hat · 3 tom · 4 zap/perc — hats only on DURMITOR (the ladder engines dull them)
        const int kind = type == 0 ? g.pick (5) : g.of<int> ({ 0, 1, 3, 4 });
        static const std::vector<std::string> kn[] { { "Kick", "Thud", "Boom", "Drop" }, { "Snare", "Clap", "Crack", "Rim" },
                                                     { "Hat", "Tick", "Shaker", "Sizzle" }, { "Tom", "Tabla", "Bongo", "Conga" },
                                                     { "Zap", "Perc", "Laser", "Blip" } };
        g.hint = kn[kind];
        z.osc2 = kind == 1 || kind == 4; z.detune = g.range (5.0f, 19.0f);
        z.wave = kind == 2 ? 1.0f : g.range (0.0f, 0.15f); z.o2Wave = z.wave;
        { const auto t0_ = 0.001f; const auto t1_ = kind == 2 ? g.range (0.12f, 0.4f) : g.range (0.25f, 0.8f); const auto t2_ = 0.0f; const auto t3_ = kind == 2 ? 0.12f : g.range (0.15f, 0.4f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = kind == 2 ? 1.0f : g.range (0.55f, 0.9f); z.resonance = g.range (0.0f, 0.3f); z.envAmt = g.range (0.0f, 0.4f);
        z.noise = kind == 1 ? g.range (0.4f, 0.8f) : kind == 2 ? 0.9f : kind == 4 ? g.range (0.0f, 0.3f) : 0.0f;
        z.hpf = kind == 2 ? g.range (0.55f, 0.8f) : kind == 1 ? g.range (0.1f, 0.3f) : 0.0f;
        if (kind == 2) { z.osc2 = true; z.o1Oct = 2; z.o2Oct = 2; z.detune = g.range (5.0f, 8.5f); z.noise = g.range (0.4f, 0.7f); }   // metallic hats: two detuned squares + noise
        z.modEnvDest = kind == 2 ? ModOff : ModPitch;
        { const auto t0_ = 0.0005f; const auto t1_ = kind == 0 ? g.range (0.03f, 0.08f) : g.range (0.02f, 0.15f); const auto t2_ = 0.0f; const auto t3_ = 0.05f; z.modEnv = { t0_, t1_, t2_, t3_ }; }
        z.modEnvAmt = kind == 0 ? g.range (0.6f, 0.9f) : kind == 4 ? g.range (0.7f, 1.0f) : g.range (0.3f, 0.6f);
        if (kind != 2) z.o1Oct = kind == 0 || kind == 3 ? -1 : 0;
        z.tune = g.range (-7.0f, 7.0f);
        z.velAmp = 0.8f; z.chorus = 0; z.lpf24 = true;
        if (type > 0) { z.osc2 = true; z.o2Level = 1.0f; z.drive = g.range (0.45f, 0.8f); z.cutoff = std::min (1.0f, z.cutoff + 0.12f); z.lpf24 = type == 1;
                        if (type == 2) z.color = g.range (0.5f, 0.9f); }   // ladder engines: hotter, sub-reinforced hits
        z.volume = g.range (0.8f, 0.95f);
    }
    else if (cat == "PIANO")
    {
        z.detune = g.of<float> ({ 0.05f, 12.0f, 0.0f, 19.0f, 0.07f });
        { const auto t0_ = 0.001f; const auto t1_ = g.range (0.7f, 2.2f); const auto t2_ = g.range (0.0f, 0.2f); const auto t3_ = g.range (0.25f, 0.6f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = g.range (0.4f, 0.65f); z.resonance = g.range (0.0f, 0.3f); z.envAmt = g.range (0.25f, 0.5f);
        z.wave = type == 0 ? g.range (0.0f, 0.4f) : waveFor(); z.o2Wave = type == 0 ? 0.0f : waveFor();
        z.color = type == 0 ? g.range (0.2f, 0.6f) : 0.0f;   // DURMITOR FM: bell / e-piano tines
        z.o2Level = g.range (0.4f, 0.8f);
        z.velAmp = 0.9f; z.velCut = g.range (0.35f, 0.7f); z.keyTrack = 0.7f;
        { const auto t0_ = LfoSine; const auto t1_ = g.range (3.5f, 5.5f); const auto t2_ = false; const auto t3_ = 4; const auto t4_ = ModAmp; const auto t5_ = g.range (0.1f, 0.3f); if (g.chance (0.4f)) z.lfo[0] = { t0_, t1_, t2_, t3_, t4_, t5_ }; }   // tremolo
        z.chorus = type == 2 ? 1 : 0;
        if (type == 2) { z.drive = g.range (0.3f, 0.6f); z.cutoff = std::min (1.0f, z.cutoff + 0.1f); z.o2Level = 1.0f; }
        z.volume = g.range (0.75f, 0.9f);
    }
    else   // STRINGS
    {
        z.detune = g.of<float> ({ 0.1f, 0.14f, 0.08f, 12.0f, -12.0f });
        { const auto t0_ = g.range (0.12f, 0.5f); const auto t1_ = g.range (0.5f, 1.2f); const auto t2_ = g.range (0.85f, 1.0f); const auto t3_ = g.range (0.5f, 1.3f); z.env = { t0_, t1_, t2_, t3_ }; }
        z.cutoff = g.range (0.5f, 0.75f); z.resonance = g.range (0.0f, 0.3f); z.envAmt = g.range (0.0f, 0.2f);
        z.wave = type == 1 ? g.range (0.0f, 0.2f) : type == 0 ? g.range (0.6f, 0.75f) : g.range (0.2f, 0.6f);
        z.o2Wave = z.wave;
        { const auto t0_ = LfoSine; const auto t1_ = g.range (4.5f, 5.8f); const auto t2_ = false; const auto t3_ = 4; const auto t4_ = ModPitch; const auto t5_ = g.range (0.02f, 0.06f); z.lfo[0] = { t0_, t1_, t2_, t3_, t4_, t5_ }; }
        z.spread = g.range (0.5f, 0.9f); z.chorus = type == 2 ? 2 : 0;
        z.volume = g.range (0.65f, 0.8f);
    }
    // arpeggiated variations (Juno-style) for a few bass/lead patches
    if ((cat == "BASS" || cat == "LEAD") && g.chance (0.15f))
    {
        arp.on = true; arp.mode = g.pick (4); arp.octaves = 1 + g.pick (2); arp.gate = g.range (0.3f, 0.7f);
        arp.division = g.of<int> ({ 6, 7, 7, 8 }); arp.swing = g.chance (0.4f) ? g.range (0.1f, 0.3f) : 0.0f;
    }
}

inline void fxRecipe (FxParams& f, Gen& g, int style)
{
    f = FxParams {};
    f.mode = 0;
    for (int k = 0; k < FxCount; ++k) { f.sendEjch[k] = 0.0f; f.sendZed[k] = 0.0f; }
    switch (style)
    {
        case 0: break;   // dry
        case 1: f.reverb.on = true; f.reverb.decay = g.range (0.6f, 1.4f); f.reverb.size = g.range (0.3f, 0.5f); f.sendEjch[1] = f.sendZed[1] = g.range (0.2f, 0.35f); break;
        case 2: f.reverb.on = true; f.reverb.decay = g.range (2.5f, 6.0f); f.reverb.size = g.range (0.7f, 0.95f); f.reverb.preDelay = g.range (20, 60);
                f.sendEjch[1] = f.sendZed[1] = g.range (0.3f, 0.5f); break;
        case 3: f.delay.on = true; f.delay.mode = g.pick (3); f.delay.division = g.of<int> ({ 3, 4, 5 }); f.delay.feedback = g.range (0.3f, 0.55f);
                f.sendEjch[0] = f.sendZed[0] = g.range (0.2f, 0.35f);
                f.reverb.on = true; f.reverb.decay = g.range (1.5f, 3.0f); f.sendEjch[1] = f.sendZed[1] = g.range (0.15f, 0.3f); break;
        default: f.sat.on = true; f.sat.drive = g.range (3.0f, 9.0f); f.sendEjch[3] = f.sendZed[3] = g.range (0.3f, 0.6f);
                 f.dist.on = g.chance (0.5f); f.dist.mode = g.pick (6); f.dist.drive = g.range (6.0f, 18.0f); f.dist.mix = 0.5f;
                 f.sendEjch[2] = f.sendZed[2] = f.dist.on ? g.range (0.15f, 0.35f) : 0.0f;
                 f.reverb.on = true; f.reverb.decay = 1.2f; f.sendEjch[1] = f.sendZed[1] = 0.2f; break;
    }
}

inline SynthParams makeOne (int bank, const std::string& cat, uint32_t seed, std::vector<std::string>* hint = nullptr)
{
    Gen g (seed);
    SynthParams p;
    switch (bank)
    {
        case EngineOne: ejchRecipe (p, cat, g); break;
        case Hybrid:    hybridRecipe (p.hybrid, cat, g); break;
        case Durmitor: case Lovcen: case Prokletije:
        {
            const int k = bank - Durmitor;
            zedRecipe (p.zed[(size_t) k], p.zedArp[(size_t) k], k, cat, g);
            break;
        }
        default:
        {   // GLOBAL: one or both engines, matrix, effects, arps
            const std::string ec = cat == "SEQUENCE" ? (g.chance (0.5f) ? "LEAD" : "BASS") : cat;
            const bool useEjch = cat == "FX" || cat == "DRUMS" || g.chance (0.65f);
            const bool useZed = ! useEjch || g.chance (0.6f) || cat == "SEQUENCE";
            p.global.ejchOn = useEjch; p.global.zedOn = useZed;
            if (useEjch) ejchRecipe (p, ec == "STRINGS" || ec == "PIANO" || ec == "PAD" || ec == "BASS" || ec == "LEAD" || ec == "DRUMS" ? ec : "FX", g);
            const char* zcat = ec == "FX" ? "PAD" : ec.c_str();
            for (int k = 0; k < 3; ++k) zedRecipe (p.zed[(size_t) k], p.zedArp[(size_t) k], k, zcat, g);
            // ZED blend: one module or a morph between two
            p.zedMaster.morph = (float) g.pick (3);
            p.zedMaster.morph += g.chance (0.4f) ? 0.5f : 0.0f;
            p.zedMaster.morph = std::min (p.zedMaster.morph, 2.0f);
            p.zedMaster.spread = g.range (0.0f, 0.5f);
            for (auto& o : p.zedRouting.out) o = true;
            if (useEjch && useZed) { p.ejch.volume *= 0.75f; p.zedMaster.volume = 0.6f; }
            if (useEjch && useZed && g.chance (0.35f))
            {   // EM → ZED filter
                const int s = g.pick (6); const int d = g.pick (3);
                p.patch.send[s][d] = g.range (0.2f, 0.5f);
            }
            if (useEjch && g.chance (0.25f)) { const int s = g.pick (8); p.patch.send[s][PdField] = g.range (0.25f, 0.6f); p.patch.fieldType = g.pick (FieldTypeCount);
                                               p.patch.fieldFreq = g.range (0.3f, 0.75f); p.patch.fieldRes = g.range (0.4f, 0.8f); p.patch.fieldLevel = 0.6f; }
            if (cat == "SEQUENCE")
            {
                ArpParams a; a.on = true; a.mode = g.pick (4); a.octaves = 1 + g.pick (3); a.gate = g.range (0.3f, 0.7f);
                a.division = g.of<int> ({ 6, 7, 7, 8 }); a.swing = g.chance (0.5f) ? g.range (0.1f, 0.35f) : 0.0f;
                if (useEjch) p.ejchArp = a;
                p.zedArp[0] = a; p.zedArpLink = true;
            }
            if (g.chance (0.3f)) { p.mpe.pressure = { MpeCutoff, g.range (0.3f, 0.7f), 0.0f }; p.mpe.slide = { MpeWave, g.range (0.2f, 0.5f), 0.0f }; }
            const int style = cat == "PAD" || cat == "STRINGS" ? 2 : cat == "SEQUENCE" || cat == "LEAD" ? 3 : cat == "DRUMS" ? (g.chance (0.5f) ? 4 : 1)
                            : cat == "FX" ? 2 + g.pick (3) : g.pick (2) == 0 ? 1 : 0;
            fxRecipe (p.fx, g, style);
            break;
        }
    }
    if (hint) *hint = g.hint;
    return p;
}

/** Level-match a generated preset (table measured by tools/calibrate_presets.cpp). */
inline void calibrate (int bank, int index, SynthParams& p)
{
    const float db = index >= 0 && index < 300 ? kPresetGainDb[bank][index] : 0.0f;
    const float g = std::pow (10.0f, db / 20.0f);
    switch (bank)
    {
        case Global:    p.global.masterVolume = clampf (p.global.masterVolume * g, 0.05f, 1.0f); break;
        case EngineOne: p.ejch.volume = clampf (p.ejch.volume * g, 0.02f, 1.0f); break;
        case Hybrid:    p.hybrid.volume = clampf (p.hybrid.volume * g, 0.02f, 1.0f); break;
        default:        { auto& v = p.zed[(size_t) (bank - Durmitor)].volume; v = clampf (v * g, 0.02f, 1.0f); break; }
    }
}

/** Spread `total` presets over the categories (as evenly as possible). */
inline int perCategory (int total, int cats, int c) { return total / cats + (c < total % cats ? 1 : 0); }
} // namespace detail

namespace detail
{
inline std::vector<Preset> buildBank (int bank)
{
    std::vector<Preset> v;
    const auto& info = bankInfo (bank);
    const int nc = (int) info.categories.size();
    std::set<std::string> used;
    uint32_t seed = 1000u * (uint32_t) (bank + 1);
    for (int c = 0; c < nc; ++c)
    {
        const std::string cat = info.categories[(size_t) c];
        const int n = perCategory (info.factory, nc, c);
        std::vector<Preset> cv;
        const auto& adj = adjectives();
        const auto& nn = nouns (cat);
        for (int i = 0; i < n; ++i)
        {
            Preset pr; pr.category = c;
            std::vector<std::string> hint;
            const int gi = (int) (seed - 1000u * (uint32_t) (bank + 1));
            pr.p = makeOne (bank, cat, seed + 100003u * (uint32_t) kPresetReroll[bank][gi], &hint);
            const auto& pool = hint.empty() ? nn : hint;
            Gen ng (seed * 31u + 7u);
            ++seed;
            for (int tries = 0; tries < 4000; ++tries)
            {
                const auto& a = adj[(size_t) ng.pick ((int) adj.size())];
                const auto& b = pool[(size_t) ng.pick ((int) pool.size())];
                const std::string name = a + " " + b;
                if (used.insert (name).second) { pr.name = name; break; }
            }
            pr.genIndex = gi;
            calibrate (bank, pr.genIndex, pr.p);
            cv.push_back (std::move (pr));
        }
        std::sort (cv.begin(), cv.end(), [] (const Preset& x, const Preset& y) { return x.name < y.name; });
        for (auto& pr : cv) v.push_back (std::move (pr));
    }
    return v;
}
} // namespace detail

/** All factory presets of a bank, sorted by category, then alphabetically.
    Built once (thread-safe static initialisation), in well under a second for all six banks. */
inline const std::vector<Preset>& factory (int bank)
{
    static const std::array<std::vector<Preset>, BankCount> banks = []
    {
        std::array<std::vector<Preset>, BankCount> a;
        for (int b = 0; b < BankCount; ++b) a[(size_t) b] = detail::buildBank (b);
        return a;
    }();
    return banks[(size_t) std::clamp (bank, 0, (int) BankCount - 1)];
}
} // namespace bby::presets
