// BABYAGA — PluginProcessor.cpp
#include "PluginProcessor.h"
#include "gui/PluginEditor.h"

BabyagaProcessor::BabyagaProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BABYAGA", bby::params::createLayout())
{
    binder.attach (apvts);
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
    switch (s)
    {
        case S::Em1: case S::Em2: case S::Em3: case S::Em4: case S::Em5: case S::Em6:
            randomizer.emModule (p.em[(size_t) ((int) s - (int) S::Em1)]); break;
        case S::Texture: randomizer.texture (p.texture); break;
        case S::Hybrid:  randomizer.hybrid (p.hybrid); break;
        case S::Peak: case S::Prophet: case S::Juno:
            randomizer.zedModule (p.zed[(size_t) ((int) s - (int) S::Peak)]); break;
        case S::EjchAll:
            for (auto& m : p.em) randomizer.emModule (m);
            randomizer.texture (p.texture);
            randomizer.hybrid (p.hybrid);
            break;
        case S::ZedAll:
            for (auto& z : p.zed) randomizer.zedModule (z);
            break;
        case S::Global: randomizer.all (p); break;
    }
    binder.push (apvts, p);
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
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BabyagaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BabyagaProcessor(); }

juce::AudioProcessorEditor* BabyagaProcessor::createEditor() { return new BabyagaEditor (*this); }
