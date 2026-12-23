// BABYAGA — Parameters.cpp
#include "Parameters.h"
#include "dsp/ejch/EmSources.h"
#include "dsp/ejch/HybridModel.h"
#include "gui/Palette.h"

namespace bby::params
{
namespace
{
using R = juce::NormalisableRange<float>;

R lin (float lo, float hi, float step = 0.0f) { return R (lo, hi, step); }
R skew (float lo, float hi, float centre) { R r (lo, hi); r.setSkewForCentre (centre); return r; }

struct Builder
{
    std::vector<Def> v;

    void f (const juce::String& id, const juce::String& name, R range, float def, const juce::String& unit,
            std::function<float& (SynthParams&)> ref)
    {
        Def d; d.id = id; d.name = name; d.kind = Kind::Float; d.range = range; d.def = def; d.unit = unit;
        d.set = [ref] (SynthParams& p, float x) { ref (p) = x; };
        d.get = [ref] (const SynthParams& p) { return ref (const_cast<SynthParams&> (p)); };
        v.push_back (std::move (d));
    }
    void b (const juce::String& id, const juce::String& name, bool def, std::function<bool& (SynthParams&)> ref)
    {
        Def d; d.id = id; d.name = name; d.kind = Kind::Bool; d.range = lin (0, 1, 1); d.def = def ? 1.0f : 0.0f;
        d.set = [ref] (SynthParams& p, float x) { ref (p) = x >= 0.5f; };
        d.get = [ref] (const SynthParams& p) { return ref (const_cast<SynthParams&> (p)) ? 1.0f : 0.0f; };
        v.push_back (std::move (d));
    }
    /** Choice parameter; `offset` maps choice index → stored value (e.g. octaves 1–4). */
    void c (const juce::String& id, const juce::String& name, juce::StringArray choices, int def, std::function<int& (SynthParams&)> ref, int offset = 0)
    {
        Def d; d.id = id; d.name = name; d.kind = Kind::Choice; d.choices = choices;
        d.range = lin (0, (float) choices.size() - 1, 1); d.def = (float) def;
        d.set = [ref, offset] (SynthParams& p, float x) { ref (p) = (int) std::lround (x) + offset; };
        d.get = [ref, offset] (const SynthParams& p) { return (float) (ref (const_cast<SynthParams&> (p)) - offset); };
        v.push_back (std::move (d));
    }
    /** Integer stored in a stepped float parameter. */
    void i (const juce::String& id, const juce::String& name, int lo, int hi, int def, const juce::String& unit, std::function<int& (SynthParams&)> ref)
    {
        Def d; d.id = id; d.name = name; d.kind = Kind::Float; d.range = lin ((float) lo, (float) hi, 1.0f); d.def = (float) def; d.unit = unit;
        d.set = [ref] (SynthParams& p, float x) { ref (p) = (int) std::lround (x); };
        d.get = [ref] (const SynthParams& p) { return (float) ref (const_cast<SynthParams&> (p)); };
        v.push_back (std::move (d));
    }
    /** Full arpeggiator parameter set for one arp. */
    void arp (const juce::String& pre, const juce::String& name, std::function<ArpParams& (SynthParams&)> ref)
    {
        juce::StringArray modes; for (int m = 0; m < ArpModeCount; ++m) modes.add (arpModeName (m));
        juce::StringArray divs;  for (int i = 0; i < 12; ++i) divs.add (syncDivisionName (i));
        b (pre + "_on", name + " Arp On", false, [ref] (SynthParams& p) -> bool& { return ref (p).on; });
        c (pre + "_mode", name + " Arp Direction", modes, 0, [ref] (SynthParams& p) -> int& { return ref (p).mode; });
        c (pre + "_oct", name + " Arp Octaves", { "1", "2", "3", "4" }, 0, [ref] (SynthParams& p) -> int& { return ref (p).octaves; }, 1);
        f (pre + "_gate", name + " Arp Gate", lin (0.05f, 1.0f), 0.5f, "", [ref] (SynthParams& p) -> float& { return ref (p).gate; });
        b (pre + "_sync", name + " Arp MIDI Sync", true, [ref] (SynthParams& p) -> bool& { return ref (p).sync; });
        c (pre + "_div", name + " Arp Division", divs, 7, [ref] (SynthParams& p) -> int& { return ref (p).division; });
        f (pre + "_rate", name + " Arp Rate", skew (0.5f, 30.0f, 6.0f), 8.0f, "Hz", [ref] (SynthParams& p) -> float& { return ref (p).rate; });
        f (pre + "_swing", name + " Arp Swing", lin (0.0f, 0.75f), 0.0f, "", [ref] (SynthParams& p) -> float& { return ref (p).swing; });
        b (pre + "_hold", name + " Arp Hold", false, [ref] (SynthParams& p) -> bool& { return ref (p).hold; });
        b (pre + "_latch", name + " Arp Latch", false, [ref] (SynthParams& p) -> bool& { return ref (p).latch; });
        b (pre + "_midi", name + " Arp MIDI Out", false, [ref] (SynthParams& p) -> bool& { return ref (p).midiOut; });
    }
    /** ADSR helper (times in seconds, skewed). */
    void adsr (const juce::String& pre, const juce::String& name, std::function<AdsrParams& (SynthParams&)> ref, AdsrParams d)
    {
        f (pre + "_a", name + " Attack",  skew (0.001f, 10.0f, 0.3f), d.attack,  "s", [ref] (SynthParams& p) -> float& { return ref (p).attack; });
        f (pre + "_d", name + " Decay",   skew (0.005f, 10.0f, 0.6f), d.decay,   "s", [ref] (SynthParams& p) -> float& { return ref (p).decay; });
        f (pre + "_s", name + " Sustain", lin (0, 1),                 d.sustain, "",  [ref] (SynthParams& p) -> float& { return ref (p).sustain; });
        f (pre + "_r", name + " Release", skew (0.005f, 12.0f, 0.8f), d.release, "s", [ref] (SynthParams& p) -> float& { return ref (p).release; });
    }
};

std::vector<Def> build()
{
    Builder B;
    const SynthParams D;   // defaults

    juce::StringArray models; for (int i = 0; i < kNumEmModels; ++i) models.add (emModelName (i));
    juce::StringArray bodies; for (int i = 0; i < kNumBodies; ++i) bodies.add (bodyName (i));

    // ---- EJCH · six electromagnetic modules --------------------------------
    const int defModels[] { CrtFlyback, HddSeek, TransformerHum, GsmBurst, GeigerCounter, VinylSurface };
    for (int i = 0; i < kNumEmModules; ++i)
    {
        const auto pre = "em" + juce::String (i + 1), nm = "EM " + juce::String (i + 1);
        const size_t k = (size_t) i;
        B.b (pre + "_on", nm + " On", i == 0, [k] (SynthParams& p) -> bool& { return p.em[k].on; });
        B.c (pre + "_model", nm + " Source", models, defModels[i], [k] (SynthParams& p) -> int& { return p.em[k].model; });
        B.f (pre + "_level", nm + " Volume", lin (0, 1), 0.7f, "", [k] (SynthParams& p) -> float& { return p.em[k].level; });
        B.f (pre + "_tune", nm + " Tune", lin (-36, 36, 0.01f), 0.0f, "st", [k] (SynthParams& p) -> float& { return p.em[k].tune; });
        B.f (pre + "_pan", nm + " Output Pan", lin (-1, 1), 0.0f, "", [k] (SynthParams& p) -> float& { return p.em[k].pan; });
        B.f (pre + "_rate", nm + " Rate", lin (0, 1), 0.5f, "", [k] (SynthParams& p) -> float& { return p.em[k].rate; });
        B.b (pre + "_sync", nm + " DAW Sync", true, [k] (SynthParams& p) -> bool& { return p.em[k].sync; });
    }

    // ---- EJCH · Texture generator ------------------------------------------
    B.b ("tex_on", "Texture On", D.texture.on, [] (SynthParams& p) -> bool& { return p.texture.on; });
    const char* genNames[] { "EMF Noise", "Magnetic Interference", "Coil Whine", "Digital Burst", "Transformer Drone", "Field Modulation" };
    for (int g = 0; g < kNumTextureGen; ++g)
    {
        const size_t k = (size_t) g;
        B.f ("tex_g" + juce::String (g + 1), juce::String ("Texture ") + genNames[g], lin (0, 1), D.texture.gen[k], "",
             [k] (SynthParams& p) -> float& { return p.texture.gen[k]; });
    }
    B.f ("tex_freq", "Texture Frequency", lin (0, 1), 0.5f, "", [] (SynthParams& p) -> float& { return p.texture.freq; });
    B.f ("tex_tune", "Texture Tune", lin (-36, 36, 1), 0.0f, "st", [] (SynthParams& p) -> float& { return p.texture.tune; });
    B.f ("tex_harm", "Texture Harmonics", lin (0, 1), D.texture.harmonics, "", [] (SynthParams& p) -> float& { return p.texture.harmonics; });
    B.f ("tex_mod", "Texture Modulation", lin (0, 1), D.texture.modulation, "", [] (SynthParams& p) -> float& { return p.texture.modulation; });
    B.f ("tex_width", "Texture Spectrum Width", lin (0, 1), D.texture.width, "", [] (SynthParams& p) -> float& { return p.texture.width; });
    B.f ("tex_dens", "Texture Pulse Density", lin (0, 1), D.texture.density, "", [] (SynthParams& p) -> float& { return p.texture.density; });
    B.f ("tex_int", "Texture Intensity", lin (0, 1), D.texture.intensity, "", [] (SynthParams& p) -> float& { return p.texture.intensity; });
    B.f ("tex_tex", "Texture Grain", lin (0, 1), D.texture.texture, "", [] (SynthParams& p) -> float& { return p.texture.texture; });
    B.f ("tex_vol", "Texture Volume", lin (0, 1), D.texture.volume, "", [] (SynthParams& p) -> float& { return p.texture.volume; });
    B.b ("tex_sync", "Texture DAW Sync", true, [] (SynthParams& p) -> bool& { return p.texture.sync; });

    // ---- EJCH · Hybrid physical modelling ----------------------------------
    B.b ("hyb_on", "Hybrid On", D.hybrid.on, [] (SynthParams& p) -> bool& { return p.hybrid.on; });
    B.c ("hyb_body", "Hybrid Body", bodies, 0, [] (SynthParams& p) -> int& { return p.hybrid.body; });
    B.adsr ("hyb", "Hybrid", [] (SynthParams& p) -> AdsrParams& { return p.hybrid.env; }, D.hybrid.env);
    B.f ("hyb_vol", "Hybrid Volume", lin (0, 1), D.hybrid.volume, "", [] (SynthParams& p) -> float& { return p.hybrid.volume; });
    B.f ("hyb_tune", "Hybrid Tune", lin (-36, 36, 0.01f), 0.0f, "st", [] (SynthParams& p) -> float& { return p.hybrid.tune; });
    B.f ("hyb_excite", "Hybrid Excitation", lin (0, 1), D.hybrid.excite, "", [] (SynthParams& p) -> float& { return p.hybrid.excite; });
    B.f ("hyb_res", "Hybrid Resonance", lin (0, 1), D.hybrid.resonance, "", [] (SynthParams& p) -> float& { return p.hybrid.resonance; });
    B.f ("hyb_damp", "Hybrid Damping", lin (0, 1), D.hybrid.damping, "", [] (SynthParams& p) -> float& { return p.hybrid.damping; });
    B.f ("hyb_mat", "Hybrid Material", lin (0, 1), D.hybrid.material, "", [] (SynthParams& p) -> float& { return p.hybrid.material; });
    B.f ("hyb_size", "Hybrid Body Size", lin (0, 1), D.hybrid.size, "", [] (SynthParams& p) -> float& { return p.hybrid.size; });
    B.f ("hyb_mod", "Hybrid Modulation", lin (0, 1), D.hybrid.modulation, "", [] (SynthParams& p) -> float& { return p.hybrid.modulation; });
    B.f ("hyb_blend", "Hybrid Blend", lin (0, 1), D.hybrid.blend, "", [] (SynthParams& p) -> float& { return p.hybrid.blend; });

    // ---- EJCH · master & self-oscillator ------------------------------------
    B.f ("ejch_vol", "EJCH Volume", lin (0, 1), D.ejch.volume, "", [] (SynthParams& p) -> float& { return p.ejch.volume; });
    B.b ("ejch_glide_on", "EJCH Glide", false, [] (SynthParams& p) -> bool& { return p.ejch.glideOn; });
    B.f ("ejch_glide_time", "EJCH Glide Speed", skew (0.001f, 5.0f, 0.3f), D.ejch.glideTime, "s", [] (SynthParams& p) -> float& { return p.ejch.glideTime; });
    B.f ("ejch_glide_pitch", "EJCH Glide Pitch", lin (-24, 24, 1), 0.0f, "st", [] (SynthParams& p) -> float& { return p.ejch.glidePitch; });
    B.adsr ("ejch", "EJCH", [] (SynthParams& p) -> AdsrParams& { return p.ejch.env; }, D.ejch.env);
    B.f ("ejch_morph", "EJCH Blend/Morph", lin (0, 5), 0.0f, "", [] (SynthParams& p) -> float& { return p.ejch.morph; });
    B.f ("ejch_spread", "EJCH Morph Spread", lin (0, 1), D.ejch.spread, "", [] (SynthParams& p) -> float& { return p.ejch.spread; });
    B.b ("self_on", "Self-Oscillator", false, [] (SynthParams& p) -> bool& { return p.ejch.selfOsc; });
    B.b ("self_sync", "Self-Osc DAW Sync", false, [] (SynthParams& p) -> bool& { return p.ejch.selfSync; });
    B.b ("self_quant", "Self-Osc Quantise", true, [] (SynthParams& p) -> bool& { return p.ejch.selfQuantize; });
    B.b ("self_midi", "Self-Osc MIDI Out", false, [] (SynthParams& p) -> bool& { return p.ejch.selfMidiOut; });
    B.f ("self_freq", "Self-Osc Frequency", lin (0, 1), D.ejch.selfFreq, "", [] (SynthParams& p) -> float& { return p.ejch.selfFreq; });
    B.f ("self_rate", "Self-Osc Rate", lin (0, 1), D.ejch.selfRate, "", [] (SynthParams& p) -> float& { return p.ejch.selfRate; });

    // ---- ZED · three modules ----------------------------------------------
    for (int i = 0; i < kNumZedModules; ++i)
    {
        const auto pre = "z" + juce::String (i + 1), nm = bby::ui::zedDisplayName (i);
        const size_t k = (size_t) i;
        const ZedModuleParams d;
        B.b (pre + "_on", nm + " On", true, [k] (SynthParams& p) -> bool& { return p.zed[k].on; });
        B.b (pre + "_osc1", nm + " Osc 1", true, [k] (SynthParams& p) -> bool& { return p.zed[k].osc1; });
        B.b (pre + "_osc2", nm + " Osc 2", true, [k] (SynthParams& p) -> bool& { return p.zed[k].osc2; });
        B.f (pre + "_vol", nm + " Volume", lin (0, 1), d.volume, "", [k] (SynthParams& p) -> float& { return p.zed[k].volume; });
        B.f (pre + "_tune", nm + " Tune", lin (-36, 36, 0.01f), 0.0f, "st", [k] (SynthParams& p) -> float& { return p.zed[k].tune; });
        B.f (pre + "_detune", nm + " Osc 2 Tune", lin (-24, 24, 0.01f), d.detune, "st", [k] (SynthParams& p) -> float& { return p.zed[k].detune; });
        B.f (pre + "_glide", nm + " Glide", lin (-36, 36, 1), 0.0f, "st", [k] (SynthParams& p) -> float& { return p.zed[k].glide; });
        B.f (pre + "_gtime", nm + " Glide Time", skew (0.0f, 3.0f, 0.25f), 0.0f, "s", [k] (SynthParams& p) -> float& { return p.zed[k].glideTime; });
        B.adsr (pre, nm, [k] (SynthParams& p) -> AdsrParams& { return p.zed[k].env; }, d.env);
        B.f (pre + "_cut", nm + " Cutoff", lin (0, 1), d.cutoff, "", [k] (SynthParams& p) -> float& { return p.zed[k].cutoff; });
        B.f (pre + "_res", nm + " Resonance", lin (0, 1), d.resonance, "", [k] (SynthParams& p) -> float& { return p.zed[k].resonance; });
        B.f (pre + "_hpf", nm + " HPF", lin (0, 1), 0.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].hpf; });
        B.b (pre + "_lpf24", nm + " LPF 24dB", true, [k] (SynthParams& p) -> bool& { return p.zed[k].lpf24; });
        B.f (pre + "_env", nm + " Env > Cutoff", lin (-1, 1), d.envAmt, "", [k] (SynthParams& p) -> float& { return p.zed[k].envAmt; });
        B.f (pre + "_wave", nm + " Wave", lin (0, 1), d.wave, "", [k] (SynthParams& p) -> float& { return p.zed[k].wave; });
        B.f (pre + "_color", nm + (i == 0 ? " FM" : i == 1 ? " Sync" : " Sub/Noise"), lin (0, 1), 0.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].color; });
    }
    // ---- ZED EDIT pages --------------------------------------------------------
    {
        juce::StringArray octs { "-2", "-1", "0", "+1", "+2" }, shapes, dests, divs;
        for (int i = 0; i < LfoShapeCount; ++i) shapes.add (lfoShapeName (i));
        for (int i = 0; i < ZedModDestCount; ++i) dests.add (zedModDestName (i));
        for (int i = 0; i < 12; ++i) divs.add (syncDivisionName (i));
        for (int i = 0; i < kNumZedModules; ++i)
        {
            const auto pre = "z" + juce::String (i + 1), nm = bby::ui::zedDisplayName (i);
            const size_t k = (size_t) i;
            B.c (pre + "_o1oct", nm + " Osc 1 Octave", octs, 2, [k] (SynthParams& p) -> int& { return p.zed[k].o1Oct; }, -2);
            B.f (pre + "_o1fine", nm + " Osc 1 Fine", lin (-50, 50, 0.1f), 0.0f, "ct", [k] (SynthParams& p) -> float& { return p.zed[k].o1Fine; });
            B.f (pre + "_o1lvl", nm + " Osc 1 Level", lin (0, 1), 1.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].o1Level; });
            B.f (pre + "_o2wave", nm + " Osc 2 Wave", lin (0, 1), 0.5f, "", [k] (SynthParams& p) -> float& { return p.zed[k].o2Wave; });
            B.c (pre + "_o2oct", nm + " Osc 2 Octave", octs, 2, [k] (SynthParams& p) -> int& { return p.zed[k].o2Oct; }, -2);
            B.f (pre + "_o2fine", nm + " Osc 2 Fine", lin (-50, 50, 0.1f), 0.0f, "ct", [k] (SynthParams& p) -> float& { return p.zed[k].o2Fine; });
            B.f (pre + "_o2lvl", nm + " Osc 2 Level", lin (0, 1), 1.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].o2Level; });
            B.f (pre + "_noise", nm + " Noise", lin (0, 1), 0.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].noise; });
            B.f (pre + "_drive", nm + " Filter Drive", lin (0, 1), 0.2f, "", [k] (SynthParams& p) -> float& { return p.zed[k].drive; });
            for (int l = 0; l < 2; ++l)
            {
                const auto lp = pre + "_l" + juce::String (l + 1), ln = nm + " LFO " + juce::String (l + 1);
                const size_t li = (size_t) l;
                B.c (lp + "shape", ln + " Shape", shapes, 0, [k, li] (SynthParams& p) -> int& { return p.zed[k].lfo[li].shape; });
                B.f (lp + "rate", ln + " Rate", skew (0.05f, 30.0f, 3.0f), 4.0f, "Hz", [k, li] (SynthParams& p) -> float& { return p.zed[k].lfo[li].rate; });
                B.b (lp + "sync", ln + " Sync", false, [k, li] (SynthParams& p) -> bool& { return p.zed[k].lfo[li].sync; });
                B.c (lp + "div", ln + " Division", divs, 4, [k, li] (SynthParams& p) -> int& { return p.zed[k].lfo[li].division; });
                B.c (lp + "dest", ln + " Destination", dests, 0, [k, li] (SynthParams& p) -> int& { return p.zed[k].lfo[li].dest; });
                B.f (lp + "amt", ln + " Amount", lin (-1, 1), 0.0f, "", [k, li] (SynthParams& p) -> float& { return p.zed[k].lfo[li].amount; });
            }
            B.adsr (pre + "_me", nm + " Mod Env", [k] (SynthParams& p) -> AdsrParams& { return p.zed[k].modEnv; }, ZedModuleParams().modEnv);
            B.c (pre + "_medest", nm + " Mod Env Destination", dests, 0, [k] (SynthParams& p) -> int& { return p.zed[k].modEnvDest; });
            B.f (pre + "_meamt", nm + " Mod Env Amount", lin (-1, 1), 0.0f, "", [k] (SynthParams& p) -> float& { return p.zed[k].modEnvAmt; });
            B.f (pre + "_velamp", nm + " Velocity > Amp", lin (0, 1), 0.7f, "", [k] (SynthParams& p) -> float& { return p.zed[k].velAmp; });
            B.f (pre + "_velcut", nm + " Velocity > Cutoff", lin (0, 1), 0.2f, "", [k] (SynthParams& p) -> float& { return p.zed[k].velCut; });
            B.f (pre + "_keytrk", nm + " Key Tracking", lin (0, 1), 0.5f, "", [k] (SynthParams& p) -> float& { return p.zed[k].keyTrack; });
            B.f (pre + "_spread", nm + " Stereo Spread", lin (0, 1), 0.4f, "", [k] (SynthParams& p) -> float& { return p.zed[k].spread; });
        }
        // ---- ZED routing ----
        for (int a = 0; a < 3; ++a)
            for (int b = 0; b < 3; ++b)
            {
                if (a == b) continue;
                const size_t ia = (size_t) a, ib = (size_t) b;
                B.f ("zr_" + juce::String (a + 1) + juce::String (b + 1), bby::ui::zedDisplayName (a) + " > " + bby::ui::zedDisplayName (b),
                     lin (0, 1), 0.0f, "", [ia, ib] (SynthParams& p) -> float& { return p.zedRouting.link[ia][ib]; });
            }
        for (int m = 0; m < 3; ++m)
        {
            const size_t im = (size_t) m;
            B.b ("zr_out" + juce::String (m + 1), bby::ui::zedDisplayName (m) + " To Mix", true, [im] (SynthParams& p) -> bool& { return p.zedRouting.out[im]; });
        }
    }
    B.c ("z3_chorus", "PROKLETIJE Chorus", { "OFF", "I", "II" }, 1, [] (SynthParams& p) -> int& { return p.zed[2].chorus; });

    // ---- ZED master --------------------------------------------------------
    B.f ("zm_vol", "ZED Volume", lin (0, 1), D.zedMaster.volume, "", [] (SynthParams& p) -> float& { return p.zedMaster.volume; });
    B.adsr ("zm", "ZED Master", [] (SynthParams& p) -> AdsrParams& { return p.zedMaster.env; }, D.zedMaster.env);
    B.f ("zm_morph", "ZED Blend/Morph", lin (0, 2), D.zedMaster.morph, "", [] (SynthParams& p) -> float& { return p.zedMaster.morph; });
    B.f ("zm_spread", "ZED Morph Spread", lin (0, 1), D.zedMaster.spread, "", [] (SynthParams& p) -> float& { return p.zedMaster.spread; });
    B.f ("zm_glide", "ZED Global Glide", skew (0.0f, 4.0f, 1.0f), 1.0f, "x", [] (SynthParams& p) -> float& { return p.zedMaster.glideScale; });

    // ---- Arpeggiators ------------------------------------------------------
    B.arp ("earp", "EJCH", [] (SynthParams& p) -> ArpParams& { return p.ejchArp; });
    B.c ("earp_target", "EJCH Arp Sources",
         { "ALL SOURCES", "EM MODULES", "TEXTURE", "HYBRID PM", "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6" }, 0,
         [] (SynthParams& p) -> int& { return p.ejchArpTarget; });
    for (int i = 0; i < kNumZedModules; ++i)
    {
        const size_t k = (size_t) i;
        B.arp ("z" + juce::String (i + 1) + "arp", bby::ui::zedDisplayName (i), [k] (SynthParams& p) -> ArpParams& { return p.zedArp[k]; });
    }
    B.b ("zarp_link", "ZED Arps Linked", false, [] (SynthParams& p) -> bool& { return p.zedArpLink; });

    // ---- EJCH Matrix Looper --------------------------------------------------
    {
        juce::StringArray lens, res; for (int i = 0; i < 5; ++i) { lens.add (loopLengthName (i)); res.add (loopResName (i)); }
        B.b ("loop_on", "Looper On", false, [] (SynthParams& p) -> bool& { return p.looper.on; });
        B.b ("loop_rec", "Looper Record", false, [] (SynthParams& p) -> bool& { return p.looper.rec; });
        B.b ("loop_play", "Looper Play", false, [] (SynthParams& p) -> bool& { return p.looper.play; });
        B.b ("loop_clear", "Looper Clear", false, [] (SynthParams& p) -> bool& { return p.looper.clear; });
        B.b ("loop_sync", "Looper Tempo Sync", true, [] (SynthParams& p) -> bool& { return p.looper.sync; });
        B.c ("loop_len", "Looper Length", lens, 1, [] (SynthParams& p) -> int& { return p.looper.length; });
        B.c ("loop_res", "Looper Resolution", res, 0, [] (SynthParams& p) -> int& { return p.looper.resolution; });
        B.f ("loop_fb", "Looper Feedback", lin (0, 1), 0.85f, "", [] (SynthParams& p) -> float& { return p.looper.feedback; });
        B.f ("loop_vol", "Looper Volume", lin (0, 1), 0.8f, "", [] (SynthParams& p) -> float& { return p.looper.volume; });
        B.c ("loop_src", "Looper Source",
             { "ALL SOURCES", "EM MODULES", "TEXTURE", "HYBRID PM", "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6" }, 0,
             [] (SynthParams& p) -> int& { return p.looper.source; });
    }

    // ---- Master effects ------------------------------------------------------
    {
        juce::StringArray dmodes, dist, divs;
        for (int i = 0; i < DelayModeCount; ++i) dmodes.add (delayModeName (i));
        for (int i = 0; i < DistModeCount; ++i) dist.add (distModeName (i));
        for (int i = 0; i < 12; ++i) divs.add (syncDivisionName (i));
        B.c ("fx_mode", "FX Routing", { "SEND", "INSERT" }, 0, [] (SynthParams& p) -> int& { return p.fx.mode; });
        const char* fxn[] { "Delay", "Reverb", "Distortion", "Saturation" };
        const char* fxi[] { "dly", "rev", "dist", "sat" };
        for (int k = 0; k < FxCount; ++k)
        {
            const size_t i = (size_t) k;
            const float defs[] { 0.2f, 0.25f, 0.0f, 0.0f };
            B.f (juce::String ("fxs_e_") + fxi[k], juce::String ("EJCH Send ") + fxn[k], lin (0, 1), defs[k], "", [i] (SynthParams& p) -> float& { return p.fx.sendEjch[i]; });
            B.f (juce::String ("fxs_z_") + fxi[k], juce::String ("ZED Send ") + fxn[k],  lin (0, 1), defs[k], "", [i] (SynthParams& p) -> float& { return p.fx.sendZed[i]; });
        }
        // delay
        B.b ("dly_on", "Delay On", false, [] (SynthParams& p) -> bool& { return p.fx.delay.on; });
        B.c ("dly_mode", "Delay Stereo Mode", dmodes, 0, [] (SynthParams& p) -> int& { return p.fx.delay.mode; });
        B.b ("dly_sync", "Delay Sync", true, [] (SynthParams& p) -> bool& { return p.fx.delay.sync; });
        B.f ("dly_time", "Delay Time", skew (1.0f, 2000.0f, 300.0f), 375.0f, "ms", [] (SynthParams& p) -> float& { return p.fx.delay.timeMs; });
        B.c ("dly_div", "Delay Division", divs, 3, [] (SynthParams& p) -> int& { return p.fx.delay.division; });
        B.f ("dly_fb", "Delay Feedback", lin (0, 1), 0.4f, "", [] (SynthParams& p) -> float& { return p.fx.delay.feedback; });
        B.f ("dly_mix", "Delay Mix", lin (0, 1), 0.35f, "", [] (SynthParams& p) -> float& { return p.fx.delay.mix; });
        B.f ("dly_width", "Delay Width", lin (0, 1), 1.0f, "", [] (SynthParams& p) -> float& { return p.fx.delay.width; });
        B.f ("dly_lowcut", "Delay Low Cut", skew (20.0f, 2000.0f, 200.0f), 120.0f, "Hzf", [] (SynthParams& p) -> float& { return p.fx.delay.lowCut; });
        B.f ("dly_highcut", "Delay High Cut", skew (800.0f, 20000.0f, 5000.0f), 6500.0f, "Hzf", [] (SynthParams& p) -> float& { return p.fx.delay.highCut; });
        B.f ("dly_moddepth", "Delay Mod Depth", lin (0, 1), 0.15f, "", [] (SynthParams& p) -> float& { return p.fx.delay.modDepth; });
        B.f ("dly_modrate", "Delay Mod Rate", skew (0.05f, 8.0f, 1.0f), 0.35f, "Hz", [] (SynthParams& p) -> float& { return p.fx.delay.modRate; });
        // reverb
        B.b ("rev_on", "Reverb On", false, [] (SynthParams& p) -> bool& { return p.fx.reverb.on; });
        B.f ("rev_decay", "Reverb Decay", skew (0.2f, 20.0f, 2.5f), 2.5f, "s", [] (SynthParams& p) -> float& { return p.fx.reverb.decay; });
        B.f ("rev_predelay", "Reverb Pre-Delay", lin (0, 250), 20.0f, "ms", [] (SynthParams& p) -> float& { return p.fx.reverb.preDelay; });
        B.f ("rev_size", "Reverb Size", lin (0, 1), 0.6f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.size; });
        B.f ("rev_damp", "Reverb Damping", lin (0, 1), 0.45f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.damping; });
        B.f ("rev_diff", "Reverb Diffusion", lin (0, 1), 0.7f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.diffusion; });
        B.f ("rev_width", "Reverb Width", lin (0, 1), 1.0f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.width; });
        B.f ("rev_er", "Reverb Early Reflections", lin (0, 1), 0.35f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.early; });
        B.f ("rev_lowcut", "Reverb Low Cut", skew (20.0f, 1000.0f, 150.0f), 80.0f, "Hzf", [] (SynthParams& p) -> float& { return p.fx.reverb.lowCut; });
        B.f ("rev_highcut", "Reverb High Cut", skew (1000.0f, 20000.0f, 7000.0f), 12000.0f, "Hzf", [] (SynthParams& p) -> float& { return p.fx.reverb.highCut; });
        B.f ("rev_mix", "Reverb Mix", lin (0, 1), 0.3f, "", [] (SynthParams& p) -> float& { return p.fx.reverb.mix; });
        // distortion
        B.b ("dist_on", "Distortion On", false, [] (SynthParams& p) -> bool& { return p.fx.dist.on; });
        B.c ("dist_mode", "Distortion Mode", dist, 0, [] (SynthParams& p) -> int& { return p.fx.dist.mode; });
        B.f ("dist_drive", "Distortion Drive", lin (0, 48, 0.1f), 12.0f, "dB", [] (SynthParams& p) -> float& { return p.fx.dist.drive; });
        B.f ("dist_tone", "Distortion Tone", lin (-1, 1), 0.0f, "", [] (SynthParams& p) -> float& { return p.fx.dist.tone; });
        B.f ("dist_char", "Distortion Character", lin (0, 1), 0.5f, "", [] (SynthParams& p) -> float& { return p.fx.dist.character; });
        B.f ("dist_sym", "Distortion Symmetry", lin (-1, 1), 0.0f, "", [] (SynthParams& p) -> float& { return p.fx.dist.symmetry; });
        B.f ("dist_mix", "Distortion Mix", lin (0, 1), 1.0f, "", [] (SynthParams& p) -> float& { return p.fx.dist.mix; });
        B.f ("dist_out", "Distortion Output", lin (-24, 12, 0.1f), -6.0f, "dB", [] (SynthParams& p) -> float& { return p.fx.dist.output; });
        // saturation
        B.b ("sat_on", "Saturation On", false, [] (SynthParams& p) -> bool& { return p.fx.sat.on; });
        B.f ("sat_drive", "Saturation Drive", lin (0, 24, 0.1f), 6.0f, "dB", [] (SynthParams& p) -> float& { return p.fx.sat.drive; });
        B.f ("sat_warmth", "Saturation Warmth", lin (0, 1), 0.4f, "", [] (SynthParams& p) -> float& { return p.fx.sat.warmth; });
        B.f ("sat_harm", "Saturation Harmonics", lin (0, 1), 0.3f, "", [] (SynthParams& p) -> float& { return p.fx.sat.harmonics; });
        B.f ("sat_bias", "Saturation Bias", lin (-1, 1), 0.1f, "", [] (SynthParams& p) -> float& { return p.fx.sat.bias; });
        B.f ("sat_tone", "Saturation Tone", lin (-1, 1), 0.0f, "", [] (SynthParams& p) -> float& { return p.fx.sat.tone; });
        B.f ("sat_mix", "Saturation Mix", lin (0, 1), 1.0f, "", [] (SynthParams& p) -> float& { return p.fx.sat.mix; });
        B.f ("sat_out", "Saturation Output", lin (-24, 12, 0.1f), -3.0f, "dB", [] (SynthParams& p) -> float& { return p.fx.sat.output; });
    }

    // ---- Global ------------------------------------------------------------
    B.f ("g_vol", "Master Volume", lin (0, 1), D.global.masterVolume, "", [] (SynthParams& p) -> float& { return p.global.masterVolume; });
    B.f ("g_bend", "Pitch Bend Range", lin (0, 24, 1), 2.0f, "st", [] (SynthParams& p) -> float& { return p.global.bendRange; });
    B.f ("g_ribbon", "Ribbon", lin (0, 1), 0.5f, "", [] (SynthParams& p) -> float& { return p.global.ribbon; });
    B.c ("g_ribbon_target", "Ribbon Target", { "PITCH", "GLIDE", "FILTER", "MODULATION", "MORPH" }, 0, [] (SynthParams& p) -> int& { return p.global.ribbonTarget; });
    B.b ("g_ejch_on", "EJCH Engine On", true, [] (SynthParams& p) -> bool& { return p.global.ejchOn; });
    B.b ("g_zed_on", "ZED Engine On", true, [] (SynthParams& p) -> bool& { return p.global.zedOn; });

    // ---- GLOBAL PATCH MATRIX -------------------------------------------------
    {
        const char* srcId[] { "em1", "em2", "em3", "em4", "em5", "em6", "tex", "hyb", "dur", "lov", "pro", "loop" };
        const char* dstId[] { "dur", "lov", "pro", "fld", "lp", "out" };
        const juce::String srcNm[] { "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6", "Texture", "Hybrid",
                                     bby::ui::zedDisplayName (0), bby::ui::zedDisplayName (1), bby::ui::zedDisplayName (2), "Looper" };
        const juce::String dstNm[] { bby::ui::zedDisplayName (0), bby::ui::zedDisplayName (1), bby::ui::zedDisplayName (2), "Field", "Looper", "Out" };
        const PatchParams P;
        for (int s = 0; s < kPatchSources; ++s)
            for (int d = 0; d < kPatchDests; ++d)
            {
                if (! patchCellValid (s, d)) continue;
                const int is = s, id = d;
                B.f (juce::String ("pm_") + srcId[s] + "_" + dstId[d], "Patch " + srcNm[s] + " > " + dstNm[d], lin (0, 1), P.send[s][d], "",
                     [is, id] (SynthParams& p) -> float& { return p.patch.send[is][id]; });
            }
        for (int a = 0; a < kNumEmModules; ++a)
            for (int b = a + 1; b < kNumEmModules; ++b)
            {
                const int ia = a, ib = b;
                B.f ("rm_" + juce::String (a + 1) + juce::String (b + 1), "Ring EM " + juce::String (a + 1) + " > EM " + juce::String (b + 1), lin (0, 1), 0.0f, "",
                     [ia, ib] (SynthParams& p) -> float& { return p.patch.ring[ia][ib]; });
            }
        B.c ("fld_type", "Field Type", { "LOWPASS", "BANDPASS", "HIGHPASS", "COMB" }, P.fieldType, [] (SynthParams& p) -> int& { return p.patch.fieldType; });
        B.f ("fld_freq", "Field Frequency", lin (0, 1), P.fieldFreq, "", [] (SynthParams& p) -> float& { return p.patch.fieldFreq; });
        B.f ("fld_res", "Field Resonance", lin (0, 1), P.fieldRes, "", [] (SynthParams& p) -> float& { return p.patch.fieldRes; });
        B.f ("fld_lvl", "Field Level", lin (0, 1), P.fieldLevel, "", [] (SynthParams& p) -> float& { return p.patch.fieldLevel; });
    }

    // ---- MPE -------------------------------------------------------------------
    {
        juce::StringArray dests; for (int k = 0; k < MpeDestCount; ++k) dests.add (mpeDestName (k));
        juce::StringArray members; for (int k = 1; k <= 15; ++k) members.add (juce::String (k));
        const MpeParams M;
        B.b ("mpe_on", "MPE On", M.on, [] (SynthParams& p) -> bool& { return p.mpe.on; });
        B.c ("mpe_zone", "MPE Zone", { "LOWER", "UPPER" }, M.zone, [] (SynthParams& p) -> int& { return p.mpe.zone; });
        B.c ("mpe_members", "MPE Member Channels", members, M.members - 1, [] (SynthParams& p) -> int& { return p.mpe.members; }, 1);
        B.f ("mpe_pbr", "MPE Pitch Bend Range", lin (0, 96, 1), M.bendRange, "st", [] (SynthParams& p) -> float& { return p.mpe.bendRange; });
        B.f ("mpe_smooth", "MPE Smoothing", lin (0, 1), M.smoothing, "", [] (SynthParams& p) -> float& { return p.mpe.smoothing; });
        struct DimDef { const char* id; const char* nm; MpeDim MpeParams::* dim; };
        const DimDef dims[] { { "p", "Pressure", &MpeParams::pressure }, { "s", "Slide", &MpeParams::slide }, { "v", "Strike", &MpeParams::strike } };
        for (const auto& dd : dims)
        {
            const auto dm = dd.dim; const auto def = M.*dm;
            const juce::String pre = juce::String ("mpe_") + dd.id;
            B.c (pre + "_dest", juce::String ("MPE ") + dd.nm + " Destination", dests, def.dest, [dm] (SynthParams& p) -> int& { return (p.mpe.*dm).dest; });
            B.f (pre + "_amt", juce::String ("MPE ") + dd.nm + " Amount", lin (-1, 1), def.amount, "", [dm] (SynthParams& p) -> float& { return (p.mpe.*dm).amount; });
            B.f (pre + "_curve", juce::String ("MPE ") + dd.nm + " Curve", lin (-1, 1), def.curve, "", [dm] (SynthParams& p) -> float& { return (p.mpe.*dm).curve; });
        }
    }

    // ---- KEYBOARD SPLIT ----------------------------------------------------------
    {
        juce::StringArray notes; for (int n = 0; n < 128; ++n) notes.add (juce::MidiMessage::getMidiNoteName (n, true, true, 3));
        juce::StringArray chans { "OMNI" }; for (int c = 1; c <= 16; ++c) chans.add (juce::String (c));
        const juce::String zn[] { "EJCH", bby::ui::zedDisplayName (0), bby::ui::zedDisplayName (1), bby::ui::zedDisplayName (2) };
        B.b ("split_on", "Split On", false, [] (SynthParams& p) -> bool& { return p.split.on; });
        for (int k = 0; k < 4; ++k)
        {
            const size_t z = (size_t) k;
            const juce::String pre = "sp" + juce::String (k + 1), nm = "Split " + zn[k];
            B.b (pre + "_on", nm + " On", true, [z] (SynthParams& p) -> bool& { return p.split.zone[z].on; });
            B.c (pre + "_lo", nm + " Low Key", notes, 0, [z] (SynthParams& p) -> int& { return p.split.zone[z].lo; });
            B.c (pre + "_hi", nm + " High Key", notes, 127, [z] (SynthParams& p) -> int& { return p.split.zone[z].hi; });
            B.c (pre + "_ch", nm + " MIDI Channel", chans, 0, [z] (SynthParams& p) -> int& { return p.split.zone[z].channel; });
            B.i (pre + "_tr", nm + " Transpose", -24, 24, 0, "st", [z] (SynthParams& p) -> int& { return p.split.zone[z].transpose; });
            B.c (pre + "_oct", nm + " Octave", { "-3", "-2", "-1", "0", "+1", "+2", "+3" }, 3, [z] (SynthParams& p) -> int& { return p.split.zone[z].octave; }, -3);
            B.i (pre + "_vlo", nm + " Velocity Low", 1, 127, 1, "", [z] (SynthParams& p) -> int& { return p.split.zone[z].velLo; });
            B.i (pre + "_vhi", nm + " Velocity High", 1, 127, 127, "", [z] (SynthParams& p) -> int& { return p.split.zone[z].velHi; });
            B.f (pre + "_vol", nm + " Volume", lin (0, 1), 1.0f, "", [z] (SynthParams& p) -> float& { return p.split.zone[z].volume; });
        }
    }

    // ---- LOCK (random protection) ---------------------------------------------------
    for (int k = 0; k < kNumLockSections; ++k)
    {
        const size_t z = (size_t) k;
        B.b ("lock_" + juce::String (k), juce::String ("Lock ") + juce::CharPointer_UTF8 (lockSectionName (k)), false,
             [z] (SynthParams& p) -> bool& { return p.locks[z]; });
    }
    return std::move (B.v);
}
} // namespace

const std::vector<Def>& definitions()
{
    static const std::vector<Def> defs = build();
    return defs;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : definitions())
    {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case Kind::Float:
            {
                const auto unit = d.unit;
                auto attrs = juce::AudioParameterFloatAttributes()
                    .withLabel (unit)
                    .withStringFromValueFunction ([unit] (float v, int) {
                        if (unit == "s")  return v < 1.0f ? juce::String (v * 1000.0f, 0) + " ms" : juce::String (v, 2) + " s";
                        if (unit == "st") return (v > 0 ? "+" : "") + juce::String (v, 2) + " st";
                        if (unit == "x")  return juce::String (v, 2) + "x";
                        if (unit == "Hz") return juce::String (v, 2) + " Hz";
                        if (unit == "ms") return juce::String (v, v < 10 ? 1 : 0) + " ms";
                        if (unit == "dB") return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB";
                        if (unit == "Hzf") return v >= 1000 ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (v, 0) + " Hz";
                        if (unit == "ct") return (v > 0 ? "+" : "") + juce::String (v, 1) + " ct";
                        return juce::String (v, 3);
                    });
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, d.range, d.def, attrs));
                break;
            }
            case Kind::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def >= 0.5f));
                break;
            case Kind::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
                break;
        }
    }
    return layout;
}

void Binder::attach (juce::AudioProcessorValueTreeState& apvts)
{
    entries.clear();
    for (const auto& d : definitions())
    {
        auto* raw = apvts.getRawParameterValue (d.id);
        jassert (raw != nullptr);
        entries.push_back ({ &d, raw });
    }
}

void Binder::pull (SynthParams& p) const noexcept
{
    for (const auto& e : entries) e.def->set (p, e.raw->load (std::memory_order_relaxed));
}

void Binder::push (juce::AudioProcessorValueTreeState& apvts, const SynthParams& p) const
{
    for (const auto& e : entries)
    {
        const float v = e.def->get (p);
        if (std::abs (v - e.raw->load()) < 1.0e-6f) continue;
        if (auto* param = apvts.getParameter (e.def->id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (e.def->range.snapToLegalValue (v)));
            param->endChangeGesture();
        }
    }
}
} // namespace bby::params
