// BABYAGA — BabyagaSynth.h
// Top level of the platform-independent core: owns both engines, dispatches
// MIDI sample-accurately, applies global controls (bend, ribbon, mod wheel),
// master volume and the zero-latency output safety stage.
#pragma once
#include "SynthParams.h"
#include "ejch/EjchEngine.h"
#include "zed/ZedEngine.h"
#include "fx/FxRack.h"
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
    // internal routing (filled by the arpeggiator stage)
    uint8_t dest = 0x0F;   // bit 0 EJCH · bit 1 DURMITOR · bit 2 LOVĆEN · bit 3 PROKLETIJE
    int     tag = 0;       // 0 direct, 1 arpeggiated
    uint8_t mask = 0xFF;   // EJCH source mask
};

/** MIDI out channels: 1 self-oscillator · 2 EJCH arp · 3 DURMITOR arp · 4 LOVĆEN arp · 5 PROKLETIJE arp */
struct OutMidiEvent { int sampleOffset; bool noteOn; int note; float velocity; int channel = 1; };

class BabyagaSynth
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        ejch.prepare (sampleRate); zed.prepare (sampleRate);
        capacity = std::max (1, maxBlock);
        for (auto* v : { &scratchL, &scratchR, &engL, &engR, &zedL, &zedR }) v->assign ((size_t) capacity, 0.0f);
        fx.prepare (sampleRate, capacity);
        chunkEv.reserve (1024);
        limEnv = 0.0f;
        limRelease = std::exp (-1.0f / (0.12f * (float) sampleRate));
        outDcL.prepare (sampleRate); outDcR.prepare (sampleRate);
        volSm.prepare (sampleRate, 20.0f);
        ejchArp.prepare (sampleRate);
        looper.prepare (sampleRate);
        for (auto& a : zedArp) a.prepare (sampleRate);
        routed.reserve ((size_t) std::max (4096, maxBlock * 4));
    }

    void setParams (const SynthParams& p)
    {
        params = p;
        applyRibbonToParams (params);
        ejch.setParams (params); zed.setParams (params);
        ejchArp.setParams (params.ejchArp);
        looper.setParams (params.looper);
        for (int i = 0; i < kNumZedModules; ++i)
            zedArp[(size_t) i].setParams (params.zedArpLink ? params.zedArp[0] : params.zedArp[(size_t) i]);
    }

    /** Render a block. `out` arrays are overwritten. Events must be sorted by sampleOffset. */
    void process (float* outL, float* outR, int n, const Transport& t,
                  const MidiEvent* ev, int numEv, std::vector<OutMidiEvent>* midiOut = nullptr)
    {
        if (n <= capacity) { processChunk (outL, outR, n, t, ev, numEv, midiOut); return; }
        // host block larger than announced: process in capacity-sized chunks (no allocation)
        int e = 0;
        for (int start = 0; start < n; start += capacity)
        {
            const int len = std::min (capacity, n - start);
            chunkEv.clear();
            while (e < numEv && ev[e].sampleOffset < start + len)
            {
                MidiEvent m = ev[e++]; m.sampleOffset = std::max (0, m.sampleOffset - start);
                if (chunkEv.size() < chunkEv.capacity()) chunkEv.push_back (m);
            }
            Transport tc = t; tc.ppqAtStart = t.ppqAtStart + t.ppqPerSample() * start;
            const size_t before = midiOut ? midiOut->size() : 0;
            processChunk (outL + start, outR + start, len, tc, chunkEv.data(), (int) chunkEv.size(), midiOut);
            if (midiOut) for (size_t k = before; k < midiOut->size(); ++k) (*midiOut)[k].sampleOffset += start;
        }
    }

private:
    void processChunk (float* outL, float* outR, int n, const Transport& t,
                       const MidiEvent* ev, int numEv, std::vector<OutMidiEvent>* midiOut)
    {
        std::fill (outL, outL + n, 0.0f); std::fill (outR, outR + n, 0.0f);
        for (auto* v : { &engL, &engR, &zedL, &zedR }) std::fill (v->begin(), v->begin() + n, 0.0f);
        const int nTap = std::min (n, (int) scratchL.size());
        std::fill (scratchL.begin(), scratchL.begin() + nTap, 0.0f); std::fill (scratchR.begin(), scratchR.begin() + nTap, 0.0f);
        tapOffset = 0;
        applyGlobalControls();
        routeBlock (n, t, ev, numEv, midiOut);
        const int numR = (int) routed.size();
        int pos = 0, e = 0;
        while (pos < n)
        {
            while (e < numR && routed[(size_t) e].sampleOffset <= pos) handle (routed[(size_t) e++]);
            const int next = e < numR ? std::min (n, std::max (pos + 1, routed[(size_t) e].sampleOffset)) : n;
            tapOffset = pos;
            renderSegment (pos, next - pos, t, t.ppqAtStart + t.ppqPerSample() * pos);
            pos = next;
        }
        while (e < numR) handle (routed[(size_t) e++]);

        // Matrix Looper: records the tapped EJCH sources, plays back into the output (never into its own input)
        if (params.global.ejchOn && n <= nTap) looper.process (scratchL.data(), scratchR.data(), engL.data(), engR.data(), n, t);

        // master effects: EJCH and ZED buses → sends / insert chain → out
        fx.process (engL.data(), engR.data(), zedL.data(), zedR.data(), outL, outR, n, params.fx, t.bpm);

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

public:
    int activeVoices() const { return ejch.activeVoices() + zed.activeVoices(); }
    float zedModuleLevel (int i) const { return zed.moduleLevel (i); }

private:
    static constexpr float kCeiling = 0.89f;   // ≈ −1 dBFS

    // ------------------------------------------------------------------ routing
    /** Feeds incoming notes into the four arpeggiators (or straight through) and ticks the
        arpeggiators sample by sample, producing the time-ordered `routed` event list. */
    void routeBlock (int n, const Transport& t, const MidiEvent* ev, int numEv, std::vector<OutMidiEvent>* midiOut)
    {
        routed.clear();
        const double ppqInc = t.ppqPerSample();
        const bool anyArp = ejchArp.busy() || zedArp[0].busy() || zedArp[1].busy() || zedArp[2].busy();
        int e = 0;
        for (int i = 0; i < n; ++i)
        {
            while (e < numEv && ev[e].sampleOffset <= i) dispatch (ev[e++], i);
            if (! anyArp) { if (e >= numEv) break; continue; }
            const double q = t.ppqAtStart + ppqInc * i;
            auto out = [&] (uint8_t dest, uint8_t mask, int channel, bool midi)
            {
                return [this, i, dest, mask, channel, midi, midiOut] (bool on, int note, float vel)
                {
                    MidiEvent r; r.sampleOffset = i; r.type = on ? MidiEvent::NoteOn : MidiEvent::NoteOff;
                    r.note = note; r.value = vel; r.dest = dest; r.tag = 1; r.mask = mask;
                    if (routed.size() < routed.capacity()) routed.push_back (r);
                    if (midi && midiOut && midiOut->size() < midiOut->capacity()) midiOut->push_back ({ i, on, note, vel, channel });
                };
            };
            ejchArp.tick (q, t.playing, t.bpm, out (0x01, arpTargetMask (params.ejchArpTarget), 2, params.ejchArp.midiOut));
            for (int k = 0; k < kNumZedModules; ++k)
                zedArp[(size_t) k].tick (q, t.playing, t.bpm, out ((uint8_t) (2u << k), 0xFF, 3 + k, zedArp[(size_t) k].params().midiOut));
        }
        while (e < numEv) dispatch (ev[e++], n - 1);
    }

    void dispatch (const MidiEvent& m, int offset)
    {
        MidiEvent r = m; r.sampleOffset = offset;
        const bool isOn = m.type == MidiEvent::NoteOn && m.value > 0.0f;
        const bool isOff = m.type == MidiEvent::NoteOff || (m.type == MidiEvent::NoteOn && m.value <= 0.0f);
        if (isOn || isOff)
        {
            uint8_t direct = 0;
            if (params.global.ejchOn)
            {
                if (ejchArp.params().on)
                {
                    if (isOn) ejchArp.noteOn (m.note, m.value); else ejchArp.noteOff (m.note);
                    const uint8_t rest = (uint8_t) ~arpTargetMask (params.ejchArpTarget);
                    if (rest != 0) { MidiEvent d = r; d.dest = 0x01; d.mask = rest; push (d, isOn); }
                }
                else direct |= 0x01;
            }
            if (params.global.zedOn)
                for (int k = 0; k < kNumZedModules; ++k)
                {
                    auto& a = zedArp[(size_t) k];
                    if (a.params().on) { if (isOn) a.noteOn (m.note, m.value); else a.noteOff (m.note); }
                    else direct |= (uint8_t) (2u << k);
                }
            if (isOff) { direct = 0x0F; ejchArp.noteOff (m.note); for (auto& a : zedArp) a.noteOff (m.note); }   // offs always reach every pool
            if (direct) { r.dest = direct; push (r, isOn); }
            return;
        }
        if (m.type == MidiEvent::AllNotesOff || (m.type == MidiEvent::Controller && (m.note == 120 || m.note == 123)))
        {
            ejchArp.allNotesOff(); for (auto& a : zedArp) a.allNotesOff();
        }
        if (routed.size() < routed.capacity()) routed.push_back (r);
    }

    void push (MidiEvent r, bool on)
    {
        r.type = on ? MidiEvent::NoteOn : MidiEvent::NoteOff;
        if (routed.size() < routed.capacity()) routed.push_back (r);
    }

    void handle (const MidiEvent& m)
    {
        switch (m.type)
        {
            case MidiEvent::NoteOn:
            {
                const NoteInfo ni { m.note, m.value, m.channel, m.tag, m.mask };
                if (m.dest & 0x01) ejch.noteOn (ni);
                for (int k = 0; k < kNumZedModules; ++k) if (m.dest & (2u << k)) zed.noteOn (k, ni);
                break;
            }
            case MidiEvent::NoteOff:
                if (m.dest & 0x01) ejch.noteOff (m.note, m.tag);
                for (int k = 0; k < kNumZedModules; ++k) if (m.dest & (2u << k)) zed.noteOff (k, m.note, m.tag);
                break;
            case MidiEvent::PitchBend: bend = clampf (m.value, -1.0f, 1.0f); applyGlobalControls(); break;
            case MidiEvent::Controller:
                if (m.note == 64) { const bool on = m.value >= 0.5f; ejch.sustain (on); zed.sustain (on); }
                else if (m.note == 1) { modWheel = m.value; applyGlobalControls(); }
                else if (m.note == 120 || m.note == 123) { ejch.allNotesOff(); zed.allNotesOff(); }
                break;
            case MidiEvent::AllNotesOff: ejch.allNotesOff(); zed.allNotesOff(); break;
        }
    }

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

    void renderSegment (int pos, int n, const Transport& t, double ppq)
    {
        if (n <= 0) return;
        if (params.global.ejchOn)
        {
            const bool tap = params.looper.on && tapOffset + n <= (int) scratchL.size();
            ejch.render (engL.data() + pos, engR.data() + pos, n, t, ppq,
                         tap ? scratchL.data() + tapOffset : nullptr, tap ? scratchR.data() + tapOffset : nullptr,
                         arpTargetMask (params.looper.source));
        }
        if (params.global.zedOn) zed.render (zedL.data() + pos, zedR.data() + pos, n, t, ppq);
    }

    double sr = 48000.0;
    SynthParams params;
    EjchEngine ejch;
    ZedEngine zed;
    Arpeggiator ejchArp;
    std::array<Arpeggiator, kNumZedModules> zedArp;
    std::vector<MidiEvent> routed;
    MatrixLooper looper;
    int tapOffset = 0;
public:
    const MatrixLooper& getLooper() const { return looper; }
    const ZedEngine& getZed() const { return zed; }
private:
    std::vector<float> scratchL, scratchR, engL, engR, zedL, zedR;
    std::vector<MidiEvent> chunkEv;
    FxRack fx;
    int capacity = 512;
    float bend = 0.0f, modWheel = 0.0f;
    float limEnv = 0.0f, limRelease = 0.999f;
    DcBlock outDcL, outDcR;
    Smoother volSm;
    int lastOutNote = -1;
};
} // namespace bby
