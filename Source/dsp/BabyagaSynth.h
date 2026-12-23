// BABYAGA — BabyagaSynth.h
// Top level of the platform-independent core: owns both engines, dispatches
// MIDI sample-accurately, applies global controls (bend, ribbon, mod wheel),
// master volume and the zero-latency output safety stage.
#pragma once
#include "SynthParams.h"
#include "ejch/EjchEngine.h"
#include "zed/ZedEngine.h"
#include "fx/FxRack.h"
#include "PatchMatrix.h"
#include "core/Mpe.h"
#include <vector>

namespace bby
{
struct MidiEvent
{
    enum Type : uint8_t { NoteOn, NoteOff, PitchBend, Controller, AllNotesOff, ChannelPressure, PolyPressure };
    int     sampleOffset = 0;
    Type    type = NoteOn;
    int     note = 0;      // or CC number
    float   value = 0.0f;  // velocity 0..1, bend −1..+1, CC 0..1
    int     channel = 1;
    // internal routing (filled by the arpeggiator stage)
    uint8_t dest = 0x0F;   // bit 0 EJCH · bit 1 DURMITOR · bit 2 LOVĆEN · bit 3 PROKLETIJE
    int     tag = 0;       // 0 direct, 1 arpeggiated
    uint8_t mask = 0xFF;   // EJCH source mask
    int     expr = 0;      // MPE expression slot
    int     srcNote = -1;  // key before split transposition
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
        for (auto* v : { &scratchL, &scratchR, &engL, &engR, &zedL, &zedR, &loopL, &loopR, &tmpL, &tmpR }) v->assign ((size_t) capacity, 0.0f);
        for (int k = 0; k < 8; ++k) { busL[k].assign ((size_t) capacity, 0.0f); busR[k].assign ((size_t) capacity, 0.0f); }
        for (int k = 0; k < 3; ++k) { zmodL[k].assign ((size_t) capacity, 0.0f); zmodR[k].assign ((size_t) capacity, 0.0f); }
        field.prepare (sampleRate);
        mpeState.reset(); mpeState.prm = &params.mpe;
        ejch.setMpe (&mpeState); zed.setMpe (&mpeState);
        for (auto& z : noteMap) for (auto& c : z) c.fill (-1);
        fx.prepare (sampleRate, capacity);
        chunkEv.reserve (1024);
        limEnv = 0.0f;
        limRelease = std::exp (-1.0f / (0.12f * (float) sampleRate));
        outDcL.prepare (sampleRate); outDcR.prepare (sampleRate);
        volSm.prepare (sampleRate, 20.0f); volPrimed = false;
        ejchArp.prepare (sampleRate);
        looper.prepare (sampleRate);
        for (auto& a : zedArp) a.prepare (sampleRate);
        routed.reserve ((size_t) std::max (4096, maxBlock * 4));
    }

    void setParams (const SynthParams& p)
    {
        params = p;
        applyRibbonToParams (params);
        if (params.split.on)
        {   // per-zone volume
            params.ejch.volume *= clampf (params.split.zone[0].volume, 0.0f, 1.0f);
            for (int k = 0; k < kNumZedModules; ++k) params.zed[(size_t) k].volume *= clampf (params.split.zone[(size_t) k + 1].volume, 0.0f, 1.0f);
        }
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
        for (auto* v : { &engL, &engR, &zedL, &zedR, &scratchL, &scratchR, &loopL, &loopR }) std::fill (v->begin(), v->begin() + n, 0.0f);
        for (int k = 0; k < 8; ++k) { std::fill_n (busL[k].begin(), n, 0.0f); std::fill_n (busR[k].begin(), n, 0.0f); }
        for (int k = 0; k < 3; ++k) { std::fill_n (zmodL[k].begin(), n, 0.0f); std::fill_n (zmodR[k].begin(), n, 0.0f); }
        applyGlobalControls();
        routeBlock (n, t, ev, numEv, midiOut);
        const int numR = (int) routed.size();
        int pos = 0, e = 0;
        while (pos < n)
        {
            while (e < numR && routed[(size_t) e].sampleOffset <= pos) handle (routed[(size_t) e++]);
            const int next = e < numR ? std::min (n, std::max (pos + 1, routed[(size_t) e].sampleOffset)) : n;
            renderSegment (pos, next - pos, t, t.ppqAtStart + t.ppqPerSample() * pos);
            pos = next;
        }
        while (e < numR) handle (routed[(size_t) e++]);

        mixPatch (n, t);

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
        if (! volPrimed) { volSm.snap (params.global.masterVolume); volPrimed = true; }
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

    /** Keyboard split: does zone `k` accept this note-on, and which note does it play? */
    bool splitAccept (int k, const MidiEvent& m, int& note) const
    {
        note = m.note;
        if (! params.split.on) return true;
        const auto& z = params.split.zone[(size_t) k];
        if (! z.on) return false;
        if (z.channel > 0 && z.channel != m.channel) return false;
        if (m.note < z.lo || m.note > z.hi) return false;
        const int v = (int) std::lround (clampf (m.value, 0.0f, 1.0f) * 127.0f);
        if (v < std::min (z.velLo, z.velHi) || v > std::max (z.velLo, z.velHi)) return false;
        note = std::clamp (m.note + z.transpose + z.octave * 12, 0, 127);
        return true;
    }

    void dispatch (const MidiEvent& m, int offset)
    {
        MidiEvent r = m; r.sampleOffset = offset;
        const bool isOn = m.type == MidiEvent::NoteOn && m.value > 0.0f;
        const bool isOff = m.type == MidiEvent::NoteOff || (m.type == MidiEvent::NoteOn && m.value <= 0.0f);
        if (isOn || isOff)
        {
            const int ch = std::clamp (m.channel, 1, 16);
            r.expr = mpeState.slotFor (ch); r.srcNote = m.note;
            for (int k = 0; k < 4; ++k)
            {
                auto& slot = noteMap[(size_t) k][(size_t) (ch - 1)][(size_t) std::clamp (m.note, 0, 127)];
                int note = m.note;
                if (isOn)
                {
                    const bool engineOn = k == 0 ? params.global.ejchOn : params.global.zedOn;
                    if (! engineOn || ! splitAccept (k, m, note)) continue;
                    if (slot >= 0 && slot != note) releaseZone (k, r, slot);   // same key re-struck after a transpose change
                    slot = note;
                }
                else
                {
                    if (slot < 0) continue;      // this zone never started the note
                    note = slot; slot = -1;
                }
                MidiEvent d = r; d.note = note;
                if (isOn) startZone (k, d); else releaseZone (k, d, note);
            }
            return;
        }
        if (m.type == MidiEvent::AllNotesOff || (m.type == MidiEvent::Controller && (m.note == 120 || m.note == 123)))
        {
            ejchArp.allNotesOff(); for (auto& a : zedArp) a.allNotesOff();
            for (auto& z : noteMap) for (auto& c : z) c.fill (-1);
        }
        if (routed.size() < routed.capacity()) routed.push_back (r);
    }

    void startZone (int k, MidiEvent d)
    {
        if (k == 0)
        {
            if (ejchArp.params().on)
            {
                ejchArp.noteOn (d.note, d.value);
                const uint8_t rest = (uint8_t) ~arpTargetMask (params.ejchArpTarget);
                if (rest != 0) { d.dest = 0x01; d.mask = rest; push (d, true); }
            }
            else { d.dest = 0x01; push (d, true); }
            return;
        }
        auto& a = zedArp[(size_t) (k - 1)];
        if (a.params().on) a.noteOn (d.note, d.value);
        else { d.dest = (uint8_t) (1u << k); push (d, true); }
    }
    /** Note-offs reach both the arpeggiator and the zone's voice pool (arp may have been toggled meanwhile). */
    void releaseZone (int k, MidiEvent d, int note)
    {
        d.note = note;
        if (k == 0) ejchArp.noteOff (note); else zedArp[(size_t) (k - 1)].noteOff (note);
        d.dest = (uint8_t) (1u << k);
        push (d, false);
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
                NoteInfo ni; ni.note = m.note; ni.velocity = m.value; ni.channel = m.channel; ni.tag = m.tag; ni.mask = m.mask;
                ni.expr = m.expr; ni.srcNote = m.srcNote;
                if (m.dest & 0x01) ejch.noteOn (ni);
                for (int k = 0; k < kNumZedModules; ++k) if (m.dest & (2u << k)) zed.noteOn (k, ni);
                break;
            }
            case MidiEvent::NoteOff:
                if (m.dest & 0x01) ejch.noteOff (m.note, m.tag, m.expr);
                for (int k = 0; k < kNumZedModules; ++k) if (m.dest & (2u << k)) zed.noteOff (k, m.note, m.tag, m.expr);
                break;
            case MidiEvent::PitchBend:
            {
                const int slot = mpeState.slotFor (m.channel);
                if (slot > 0) mpeState.bend[(size_t) slot] = clampf (m.value, -1.0f, 1.0f);   // per-note pitch (MPE member)
                else { bend = clampf (m.value, -1.0f, 1.0f); applyGlobalControls(); }
                break;
            }
            case MidiEvent::ChannelPressure: mpeState.pressure[(size_t) mpeState.slotFor (m.channel)] = clampf (m.value, 0.0f, 1.0f); break;
            case MidiEvent::PolyPressure:    mpeState.polyAt[(size_t) std::clamp (m.note, 0, 127)] = clampf (m.value, 0.0f, 1.0f); break;
            case MidiEvent::Controller:
                if (m.note == 64) { const bool on = m.value >= 0.5f; ejch.sustain (on); zed.sustain (on); }
                else if (m.note == 1) { modWheel = m.value; applyGlobalControls(); }
                else if (m.note == 74) mpeState.slide[(size_t) mpeState.slotFor (m.channel)] = clampf (m.value, 0.0f, 1.0f);   // MPE slide (timbre)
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
        // Glide / Modulation / Morph act on the parameter snapshot (applyRibbonToParams)
        if (g.ribbonTarget == (int) RibbonTarget::Pitch)  ribPitch = rib * 12.0f;
        if (g.ribbonTarget == (int) RibbonTarget::Filter) ribCut = rib * 4.0f;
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
        switch (p.global.ribbonTarget)
        {
            case (int) RibbonTarget::Glide:
            {
                const float k = std::exp2 (rib * 3.0f);
                p.ejch.glideTime *= k;
                for (auto& z : p.zed) z.glideTime *= k;
                break;
            }
            case (int) RibbonTarget::Modulation:
                p.texture.modulation = clampf (p.texture.modulation + rib * 0.5f, 0.0f, 1.0f);
                p.hybrid.modulation  = clampf (p.hybrid.modulation + rib * 0.5f, 0.0f, 1.0f);
                break;
            case (int) RibbonTarget::Morph:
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
            float* bl[8]; float* br[8];
            for (int k = 0; k < 8; ++k) { bl[k] = busL[k].data() + pos; br[k] = busR[k].data() + pos; }
            ejch.render (bl, br, n, t, ppq);
        }
        if (params.global.zedOn)
        {
            float* ml[3]; float* mr[3];
            for (int k = 0; k < 3; ++k) { ml[k] = zmodL[k].data() + pos; mr[k] = zmodR[k].data() + pos; }
            zed.render (zedL.data() + pos, zedR.data() + pos, n, t, ppq, ml, mr);
        }
    }

    /** Global patch matrix (block level): EJCH buses → OUT · looper · ZED inputs · FIELD. */
    void mixPatch (int n, const Transport& t)
    {
        gains.update (params);
        const float ejchVol = params.ejch.volume;
        const bool ejchOn = params.global.ejchOn, zedOn = params.global.zedOn;
        auto srcL = [this] (int s) -> const float* { return s < 8 ? busL[s].data() : s < 11 ? zmodL[s - 8].data() : loopL.data(); };
        auto srcR = [this] (int s) -> const float* { return s < 8 ? busR[s].data() : s < 11 ? zmodR[s - 8].data() : loopR.data(); };
        auto clearTmp = [this, n] { std::fill_n (tmpL.begin(), n, 0.0f); std::fill_n (tmpR.begin(), n, 0.0f); };

        // EJCH sources → output (pre-FX EJCH bus)
        if (ejchOn)
            for (int s = 0; s < 8; ++s) gains.mixInto (s, PdOut, busL[s].data(), busR[s].data(), engL.data(), engR.data(), n, ejchVol);

        // Matrix Looper: EJCH sources chosen by the looper source selector + ZED modules routed to LOOP
        if (ejchOn)
        {
            const uint8_t mask = arpTargetMask (params.looper.source);
            if (params.looper.on)
            {
                for (int s = 0; s < 8; ++s)
                    if (mask & (1u << s))
                        for (int i = 0; i < n; ++i) { scratchL[(size_t) i] += busL[s][(size_t) i]; scratchR[(size_t) i] += busR[s][(size_t) i]; }
                if (zedOn) for (int k = 0; k < 3; ++k) gains.mixInto (PsZed1 + k, PdLoop, zmodL[k].data(), zmodR[k].data(), scratchL.data(), scratchR.data(), n);
            }
            looper.process (scratchL.data(), scratchR.data(), loopL.data(), loopR.data(), n, t);
            gains.mixInto (PsLoop, PdOut, loopL.data(), loopR.data(), engL.data(), engR.data(), n);
        }

        // ZED module inputs (their filter section) — result goes to the ZED output
        if (zedOn)
            for (int m = 0; m < 3; ++m)
            {
                bool any = false;
                for (int s = 0; s < kPatchSources && ! any; ++s) any = gains.active (s, m);
                if (! any) continue;
                clearTmp();
                for (int s = 0; s < kPatchSources; ++s) gains.mixInto (s, m, srcL (s), srcR (s), tmpL.data(), tmpR.data(), n);
                limitInput (tmpL.data(), tmpR.data(), n);
                zed.processExternal (m, tmpL.data(), tmpR.data(), zedL.data(), zedR.data(), n);
            }

        // FIELD resonator — result joins the EJCH bus (EJCH FX sends apply)
        {
            bool any = false;
            for (int s = 0; s < kPatchSources && ! any; ++s) any = gains.active (s, PdField);
            if (any)
            {
                clearTmp();
                for (int s = 0; s < kPatchSources; ++s) gains.mixInto (s, PdField, srcL (s), srcR (s), tmpL.data(), tmpR.data(), n);
                limitInput (tmpL.data(), tmpR.data(), n);
                field.process (tmpL.data(), tmpR.data(), engL.data(), engR.data(), n, params.patch);
            }
        }
    }

    double sr = 48000.0;
    SynthParams params;
    EjchEngine ejch;
    ZedEngine zed;
    Arpeggiator ejchArp;
    std::array<Arpeggiator, kNumZedModules> zedArp;
    std::vector<MidiEvent> routed;
    MatrixLooper looper;
public:
    const MatrixLooper& getLooper() const { return looper; }
    const ZedEngine& getZed() const { return zed; }
private:
    std::vector<float> scratchL, scratchR, engL, engR, zedL, zedR, loopL, loopR, tmpL, tmpR;
    std::array<std::vector<float>, 8> busL, busR;
    std::array<std::vector<float>, 3> zmodL, zmodR;
    PatchGains gains;
    FieldResonator field;
    MpeState mpeState;
    std::array<std::array<std::array<int, 128>, 16>, 4> noteMap {};   // [zone][channel][key] → sounding note
    std::vector<MidiEvent> chunkEv;
    FxRack fx;
    int capacity = 512;
    float bend = 0.0f, modWheel = 0.0f;
    float limEnv = 0.0f, limRelease = 0.999f;
    DcBlock outDcL, outDcR;
    Smoother volSm; bool volPrimed = false;
    int lastOutNote = -1;
};
} // namespace bby
