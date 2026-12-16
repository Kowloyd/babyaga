// BABYAGA — BabyagaSynth.h
// Top level of the platform-independent core: owns both engines, dispatches
// MIDI sample-accurately, applies global controls (bend, ribbon, mod wheel),
// master volume and the zero-latency output safety stage.
#pragma once
#include "SynthParams.h"
#include "ejch/EjchEngine.h"
#include "zed/ZedEngine.h"
#include <vector>

namespace bby
{
struct MidiEvent
{
    enum Type : uint8_t { NoteOn, NoteOff, PitchBend, Controller, AllNotesOff };
    int     sampleOffset = 0;
    Type    type = NoteOn;
    int     note = 0;      // or CC number
    float   value = 0.0f;  // velocity 0..1, bend −1..+1, CC 0..1
    int     channel = 1;
};

struct OutMidiEvent { int sampleOffset; bool noteOn; int note; float velocity; };

class BabyagaSynth
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        ejch.prepare (sampleRate); zed.prepare (sampleRate);
        scratchL.assign ((size_t) maxBlock, 0.0f); scratchR.assign ((size_t) maxBlock, 0.0f);
        limEnv = 0.0f;
        limRelease = std::exp (-1.0f / (0.12f * (float) sampleRate));
        outDcL.prepare (sampleRate); outDcR.prepare (sampleRate);
        volSm.prepare (sampleRate, 20.0f);
    }

    void setParams (const SynthParams& p)
    {
        params = p;
        applyRibbonToParams (params);
        ejch.setParams (params); zed.setParams (params);
    }

    /** Render a block. `out` arrays are overwritten. Events must be sorted by sampleOffset. */
    void process (float* outL, float* outR, int n, const Transport& t,
                  const MidiEvent* ev, int numEv, std::vector<OutMidiEvent>* midiOut = nullptr)
    {
        std::fill (outL, outL + n, 0.0f); std::fill (outR, outR + n, 0.0f);
        applyGlobalControls();
        int pos = 0, e = 0;
        while (pos < n)
        {
            while (e < numEv && ev[e].sampleOffset <= pos) handle (ev[e++]);
            const int next = e < numEv ? std::min (n, std::max (pos + 1, ev[e].sampleOffset)) : n;
            renderSegment (outL + pos, outR + pos, next - pos, t, t.ppqAtStart + t.ppqPerSample() * pos);
            pos = next;
        }
        while (e < numEv) handle (ev[e++]);

        // self-oscillator MIDI OUT (note changes reported at block start)
        if (midiOut && params.ejch.selfOsc && params.ejch.selfMidiOut)
        {
            const int nn = ejch.selfOscMidiNote();
            if (nn != lastOutNote)
            {
                if (lastOutNote >= 0) midiOut->push_back ({ 0, false, lastOutNote, 0.0f });
                if (nn >= 0)          midiOut->push_back ({ 0, true, nn, 0.8f });
                lastOutNote = nn;
            }
        }
        else if (midiOut && lastOutNote >= 0) { midiOut->push_back ({ 0, false, lastOutNote, 0.0f }); lastOutNote = -1; }

        // master + output safety: DC block → peak limiter (instant attack, 120 ms release) → soft ceiling
        volSm.set (params.global.masterVolume);
        for (int i = 0; i < n; ++i)
        {
            const float v = volSm.next();
            float l = outDcL.process (outL[i]) * v, r = outDcR.process (outR[i]) * v;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0f; }
            const float pk = std::max (std::abs (l), std::abs (r));
            limEnv = pk > limEnv ? pk : limEnv * limRelease + pk * (1.0f - limRelease);
            const float g = limEnv > kCeiling ? kCeiling / limEnv : 1.0f;
            outL[i] = fastTanh (l * g * 1.05f) * 0.97f;
            outR[i] = fastTanh (r * g * 1.05f) * 0.97f;
        }
    }

    int activeVoices() const { return ejch.activeVoices() + zed.activeVoices(); }
    float zedModuleLevel (int i) const { return zed.moduleLevel (i); }

private:
    static constexpr float kCeiling = 0.89f;   // ≈ −1 dBFS

    void handle (const MidiEvent& m)
    {
        switch (m.type)
        {
            case MidiEvent::NoteOn:
                if (m.value <= 0.0f) { noteOff (m.note); break; }
                if (params.global.ejchOn) ejch.noteOn ({ m.note, m.value, m.channel });
                if (params.global.zedOn)  zed.noteOn ({ m.note, m.value, m.channel });
                break;
            case MidiEvent::NoteOff: noteOff (m.note); break;
            case MidiEvent::PitchBend: bend = clampf (m.value, -1.0f, 1.0f); applyGlobalControls(); break;
            case MidiEvent::Controller:
                if (m.note == 64) { const bool on = m.value >= 0.5f; ejch.sustain (on); zed.sustain (on); }
                else if (m.note == 1) { modWheel = m.value; applyGlobalControls(); }
                else if (m.note == 120 || m.note == 123) { ejch.allNotesOff(); zed.allNotesOff(); }
                break;
            case MidiEvent::AllNotesOff: ejch.allNotesOff(); zed.allNotesOff(); break;
        }
    }
    void noteOff (int n) { ejch.noteOff (n); zed.noteOff (n); }

    void applyGlobalControls()
    {
        const auto& g = params.global;
        const float rib = clampf (g.ribbon, 0.0f, 1.0f) * 2.0f - 1.0f;   // bipolar
        float ribPitch = 0.0f, ribCut = 0.0f;
        switch ((RibbonTarget) g.ribbonTarget)
        {
            case RibbonTarget::Pitch:      ribPitch = rib * 12.0f; break;
            case RibbonTarget::Filter:     ribCut = rib * 4.0f; break;
            default: break;   // Glide / Modulation / Morph are applied to the params snapshot by the wrapper
        }
        const float bendSemis = bend * g.bendRange + ribPitch;
        ejch.setPitchOffset (bendSemis);
        zed.setPitchOffset (bendSemis);
        zed.setCutoffOffset (ribCut);
        zed.setVibrato (modWheel * 0.6f);
    }

    /** Ribbon targets that act on parameters rather than on pitch/cutoff offsets. */
    static void applyRibbonToParams (SynthParams& p)
    {
        const float rib = clampf (p.global.ribbon, 0.0f, 1.0f) * 2.0f - 1.0f;
        switch ((RibbonTarget) p.global.ribbonTarget)
        {
            case RibbonTarget::Glide:
            {
                const float k = std::exp2 (rib * 3.0f);
                p.ejch.glideTime *= k;
                for (auto& z : p.zed) z.glideTime *= k;
                break;
            }
            case RibbonTarget::Modulation:
                p.texture.modulation = clampf (p.texture.modulation + rib * 0.5f, 0.0f, 1.0f);
                p.hybrid.modulation  = clampf (p.hybrid.modulation + rib * 0.5f, 0.0f, 1.0f);
                break;
            case RibbonTarget::Morph:
                p.ejch.morph      = clampf (p.ejch.morph + rib * 2.5f, 0.0f, 5.0f);
                p.zedMaster.morph = clampf (p.zedMaster.morph + rib * 1.0f, 0.0f, 2.0f);
                break;
            default: break;
        }
    }

    void renderSegment (float* L, float* R, int n, const Transport& t, double ppq)
    {
        if (n <= 0) return;
        if (params.global.ejchOn) ejch.render (L, R, n, t, ppq);
        if (params.global.zedOn)  zed.render (L, R, n);
    }

    double sr = 48000.0;
    SynthParams params;
    EjchEngine ejch;
    ZedEngine zed;
    std::vector<float> scratchL, scratchR;
    float bend = 0.0f, modWheel = 0.0f;
    float limEnv = 0.0f, limRelease = 0.999f;
    DcBlock outDcL, outDcR;
    Smoother volSm;
    int lastOutNote = -1;
};
} // namespace bby
