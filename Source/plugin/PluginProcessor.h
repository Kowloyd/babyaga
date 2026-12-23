// BABYAGA — PluginProcessor.h
// Thin JUCE wrapper around the platform-independent core (bby::BabyagaSynth).
#pragma once
#include <JuceHeader.h>
#include "Parameters.h"
#include "dsp/BabyagaSynth.h"
#include "dsp/Randomizer.h"
#include "PresetManager.h"

class BabyagaProcessor : public juce::AudioProcessor
{
public:
    BabyagaProcessor();
    ~BabyagaProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BABYAGA fiftyONE3"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // host programs = the 100 GLOBAL factory presets
    int getNumPrograms() override { return (int) bby::presets::factory (bby::presets::Global).size(); }
    int getCurrentProgram() override { return juce::jmax (0, presets.currentEntry (bby::presets::Global).factoryIndex); }
    void setCurrentProgram (int i) override;
    const juce::String getProgramName (int i) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) ----
    void randomize (bby::params::Section s);
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { *this };
    /** Apply the bank's scope of `src` to the current parameters (message thread). */
    void applyPresetScope (int bank, const bby::SynthParams& src);
    bby::SynthParams currentParams() const;

    std::atomic<float> zedLevel[3] {};
    std::atomic<float> ejchLevel { 0.0f };
    std::atomic<int>   activeVoices { 0 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool>  hostPlaying { false };
    const bby::MatrixLooper& looper() const { return synth.getLooper(); }
    const bby::ZedEngine& zed() const { return synth.getZed(); }
    /** Looper transport commands (GUI buttons and MIDI CC 80–83). */
    enum class LoopCmd { Rec, Play, Stop, Clear };
    void looperCommand (LoopCmd);

    // ---- MIDI LEARN (message thread API; the audio thread applies learned CCs) ----
    void beginLearn (const juce::String& paramId);
    void cancelLearn() { learnPending = -1; }
    void forgetLearn (const juce::String& paramId);
    bool isLearning (const juce::String& paramId) const;
    /** "CC 21 · CH 1" for a learned parameter, empty if none. */
    juce::String learnedText (const juce::String& paramId) const;
    std::atomic<int> learnVersion { 0 };   // bumps whenever the map changes (GUI refresh)
    /** CC numbers that keep their fixed meaning and can never be learned. */
    static bool ccReserved (int cc) { return cc == 64 || (cc >= 80 && cc <= 83) || cc >= 120; }

private:
    bby::params::Binder binder;
    bby::BabyagaSynth synth;
    bby::SynthParams snapshot;
    std::vector<bby::MidiEvent> events;
    std::vector<bby::OutMidiEvent> midiOut;
    bby::Randomizer randomizer;
    std::vector<juce::RangedAudioParameter*> paramList;        // same order as params::definitions()
    std::array<std::atomic<int>, 16 * 128> learnMap {};        // (ch-1)*128+cc → param index + 1
    std::atomic<int> learnPending { -1 };
    std::array<int, 16 * 128> lastCc {};
    int indexOf (const juce::String& paramId) const;
    void applyLearnedCc (int channel, int cc, int value);
    double lastPpq = 0.0;
    std::atomic<bool> clearPulse { false };
    void setParam (const char* id, bool on);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BabyagaProcessor)
};
