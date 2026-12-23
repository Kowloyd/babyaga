// BABYAGA — PluginProcessor.cpp
#include "PluginProcessor.h"
#include "gui/PluginEditor.h"

BabyagaProcessor::BabyagaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BABYAGA", bby::params::createLayout())
{
    binder.attach (apvts);
    for (const auto& d : bby::params::definitions()) paramList.push_back (apvts.getParameter (d.id));
    for (auto& m : learnMap) m = 0;
    lastCc.fill (-1);
    events.reserve (1024);
    midiOut.reserve (1024);
}

bool BabyagaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BabyagaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.prepare (sampleRate, samplesPerBlock);
    binder.pull (snapshot);
    synth.setParams (snapshot);
}

void BabyagaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    // ---- looper MIDI control: CC80 REC · CC81 PLAY · CC82 STOP · CC83 CLEAR (value ≥ 64) ----
    if (clearPulse) { setParam ("loop_clear", false); clearPulse = false; }
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController() && ! ccReserved (m.getControllerNumber()))
            applyLearnedCc (m.getChannel(), m.getControllerNumber(), m.getControllerValue());
        if (m.isController() && m.getControllerValue() >= 64)
            switch (m.getControllerNumber())
            {
                case 80: looperCommand (LoopCmd::Rec); break;
                case 81: looperCommand (LoopCmd::Play); break;
                case 82: looperCommand (LoopCmd::Stop); break;
                case 83: looperCommand (LoopCmd::Clear); break;
                default: break;
            }
    }

    // ---- parameters (lock-free) --------------------------------------------
    binder.pull (snapshot);
    synth.setParams (snapshot);

    // ---- host transport ------------------------------------------------------
    bby::Transport t;
    t.sampleRate = getSampleRate();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            t.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) t.ppqAtStart = *ppq;
            else t.ppqAtStart = lastPpq;
        }
    lastPpq = t.ppqAtStart + t.ppqPerSample() * n;
    hostBpm = t.bpm; hostPlaying = t.playing;

    // ---- MIDI in → core events -----------------------------------------------
    events.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        bby::MidiEvent e; e.sampleOffset = meta.samplePosition; e.channel = m.getChannel();
        if (m.isNoteOn())             { e.type = bby::MidiEvent::NoteOn;  e.note = m.getNoteNumber(); e.value = m.getFloatVelocity(); }
        else if (m.isNoteOff())       { e.type = bby::MidiEvent::NoteOff; e.note = m.getNoteNumber(); }
        else if (m.isPitchWheel())    { e.type = bby::MidiEvent::PitchBend; e.value = (float) (m.getPitchWheelValue() - 8192) / 8192.0f; }
        else if (m.isController())    { e.type = bby::MidiEvent::Controller; e.note = m.getControllerNumber(); e.value = (float) m.getControllerValue() / 127.0f; }
        else if (m.isChannelPressure()) { e.type = bby::MidiEvent::ChannelPressure; e.value = (float) m.getChannelPressureValue() / 127.0f; }
        else if (m.isAftertouch())    { e.type = bby::MidiEvent::PolyPressure; e.note = m.getNoteNumber(); e.value = (float) m.getAfterTouchValue() / 127.0f; }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { e.type = bby::MidiEvent::AllNotesOff; }
        else continue;
        if (events.size() < events.capacity()) events.push_back (e);
    }

    // ---- render ----------------------------------------------------------------
    midiOut.clear();
    buffer.clear();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;
    synth.process (L, R, n, t, events.data(), (int) events.size(), &midiOut);

    // ---- MIDI out: ch1 self-oscillator · ch2 EJCH arp · ch3–5 ZED arps -------------
    // Incoming MIDI is passed through (thru) and generated notes are appended.
    // Note: Logic Pro does not route MIDI out of AU instruments — see docs/MIDI.md.
    for (const auto& o : midiOut)
        midi.addEvent (o.noteOn ? juce::MidiMessage::noteOn (o.channel, o.note, o.velocity)
                                : juce::MidiMessage::noteOff (o.channel, o.note), o.sampleOffset);

    // ---- meters for the GUI ----------------------------------------------------
    for (int i = 0; i < 3; ++i) zedLevel[i] = synth.zedModuleLevel (i);
    ejchLevel = buffer.getMagnitude (0, n);
    activeVoices = synth.activeVoices();
}

void BabyagaProcessor::randomize (bby::params::Section s)
{
    using S = bby::params::Section;
    bby::SynthParams p; binder.pull (p);
    auto locked = [&p] (int i) { return p.locks[(size_t) i]; };
    switch (s)
    {
        case S::Em1: case S::Em2: case S::Em3: case S::Em4: case S::Em5: case S::Em6:
        {
            const int k = (int) s - (int) S::Em1;
            if (! locked (bby::LkEm1 + k)) randomizer.emModule (p.em[(size_t) k]);
            break;
        }
        case S::Texture: if (! locked (bby::LkTex)) randomizer.texture (p.texture); break;
        case S::Hybrid:  if (! locked (bby::LkHyb)) randomizer.hybrid (p.hybrid); break;
        case S::Peak: case S::Prophet: case S::Juno:
        {
            const int k = (int) s - (int) S::Peak;
            if (! locked (bby::LkZed1 + k)) randomizer.zedModule (p.zed[(size_t) k]);
            break;
        }
        case S::EjchAll:
            for (int k = 0; k < bby::kNumEmModules; ++k) if (! locked (bby::LkEm1 + k)) randomizer.emModule (p.em[(size_t) k]);
            if (! locked (bby::LkTex)) randomizer.texture (p.texture);
            if (! locked (bby::LkHyb)) randomizer.hybrid (p.hybrid);
            if (! locked (bby::LkEjch)) randomizer.ejchMaster (p.ejch);
            break;
        case S::ZedAll:
            for (int k = 0; k < bby::kNumZedModules; ++k) if (! locked (bby::LkZed1 + k)) randomizer.zedModule (p.zed[(size_t) k]);
            if (! locked (bby::LkZedMaster)) randomizer.zedMaster (p.zedMaster, p.zedRouting);
            break;
        case S::Global: randomizer.all (p); break;
    }
    binder.push (apvts, p);
}

// ------------------------------------------------------------------ presets
void BabyagaProcessor::applyPresetScope (int bank, const bby::SynthParams& src)
{
    bby::SynthParams p; binder.pull (p);
    bby::presets::applyScope (bank, src, p);
    binder.push (apvts, p);
}

bby::SynthParams BabyagaProcessor::currentParams() const { bby::SynthParams p; binder.pull (p); return p; }

void BabyagaProcessor::setCurrentProgram (int i)
{
    const auto list = presets.list (bby::presets::Global, PresetManager::Source::Factory);
    for (const auto& e : list) if (e.factoryIndex == i) { presets.load (bby::presets::Global, e); return; }
}

const juce::String BabyagaProcessor::getProgramName (int i)
{
    const auto& f = bby::presets::factory (bby::presets::Global);
    return i >= 0 && i < (int) f.size() ? juce::String (f[(size_t) i].name) : juce::String ("INIT");
}

// ------------------------------------------------------------------ MIDI learn
int BabyagaProcessor::indexOf (const juce::String& id) const
{
    const auto& defs = bby::params::definitions();
    for (size_t i = 0; i < defs.size(); ++i) if (defs[i].id == id) return (int) i;
    return -1;
}

void BabyagaProcessor::beginLearn (const juce::String& id) { learnPending = indexOf (id); }

bool BabyagaProcessor::isLearning (const juce::String& id) const { const int i = learnPending.load(); return i >= 0 && i == indexOf (id); }

void BabyagaProcessor::forgetLearn (const juce::String& id)
{
    const int idx = indexOf (id);
    for (auto& m : learnMap) if (m.load() == idx + 1) m = 0;
    ++learnVersion;
}

juce::String BabyagaProcessor::learnedText (const juce::String& id) const
{
    const int idx = indexOf (id);
    for (int k = 0; k < 16 * 128; ++k)
        if (learnMap[(size_t) k].load() == idx + 1)
            return "CC " + juce::String (k % 128) + " / CH " + juce::String (k / 128 + 1);
    return {};
}

void BabyagaProcessor::applyLearnedCc (int channel, int cc, int value)
{
    const int key = (std::clamp (channel, 1, 16) - 1) * 128 + std::clamp (cc, 0, 127);
    const int pend = learnPending.load();
    if (pend >= 0)
    {   // one CC per parameter, one parameter per CC
        for (auto& m : learnMap) if (m.load() == pend + 1) m = 0;
        learnMap[(size_t) key] = pend + 1;
        learnPending = -1;
        ++learnVersion;
    }
    const int idx = learnMap[(size_t) key].load() - 1;
    if (idx < 0 || idx >= (int) paramList.size() || paramList[(size_t) idx] == nullptr) return;
    if (lastCc[(size_t) key] == value) return;
    lastCc[(size_t) key] = value;
    paramList[(size_t) idx]->setValueNotifyingHost ((float) value / 127.0f);
}

void BabyagaProcessor::setParam (const char* id, bool on)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (on ? 1.0f : 0.0f);
}

void BabyagaProcessor::looperCommand (LoopCmd c)
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load() > 0.5f; };
    switch (c)
    {
        case LoopCmd::Rec:
        {
            const bool rec = ! get ("loop_rec");
            setParam ("loop_rec", rec);
            if (rec) { setParam ("loop_on", true); setParam ("loop_play", true); }   // recording implies playback afterwards
            break;
        }
        case LoopCmd::Play:  setParam ("loop_play", ! get ("loop_play")); break;
        case LoopCmd::Stop:  setParam ("loop_rec", false); setParam ("loop_play", false); break;
        case LoopCmd::Clear: setParam ("loop_clear", true); clearPulse = true; break;   // released on the next block
    }
}

void BabyagaProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    juce::ValueTree learn ("MIDILEARN");
    const auto& defs = bby::params::definitions();
    for (int k = 0; k < 16 * 128; ++k)
        if (const int v = learnMap[(size_t) k].load(); v > 0 && v <= (int) defs.size())
        {
            juce::ValueTree e ("CC");
            e.setProperty ("ch", k / 128 + 1, nullptr); e.setProperty ("cc", k % 128, nullptr);
            e.setProperty ("param", defs[(size_t) v - 1].id, nullptr);
            learn.appendChild (e, nullptr);
        }
    state.appendChild (learn, nullptr);
    state.appendChild (presets.toTree(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BabyagaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            for (auto& m : learnMap) m = 0;
            if (auto learn = tree.getChildWithName ("MIDILEARN"); learn.isValid())
            {
                for (const auto& e : learn)
                {
                    const int idx = indexOf (e.getProperty ("param").toString());
                    const int ch = e.getProperty ("ch"), cc = e.getProperty ("cc");
                    if (idx >= 0 && ch >= 1 && ch <= 16 && cc >= 0 && cc < 128) learnMap[(size_t) ((ch - 1) * 128 + cc)] = idx + 1;
                }
                tree.removeChild (learn, nullptr);
            }
            if (auto pr = tree.getChildWithName ("PRESETS"); pr.isValid()) { presets.fromTree (pr); tree.removeChild (pr, nullptr); }
            ++learnVersion;
            apvts.replaceState (tree);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BabyagaProcessor(); }

juce::AudioProcessorEditor* BabyagaProcessor::createEditor() { return new BabyagaEditor (*this); }
