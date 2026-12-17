// BABYAGA — PluginProcessor.h
// Thin JUCE wrapper around the platform-independent core (bby::BabyagaSynth).
#pragma once
#include <JuceHeader.h>
#include "Parameters.h"
#include "dsp/BabyagaSynth.h"
#include "dsp/Randomizer.h"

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

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Init"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) ----
    void randomize (bby::params::Section s);
    juce::AudioProcessorValueTreeState apvts;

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

private:
    bby::params::Binder binder;
    bby::BabyagaSynth synth;
    bby::SynthParams snapshot;
    std::vector<bby::MidiEvent> events;
    std::vector<bby::OutMidiEvent> midiOut;
    bby::Randomizer randomizer;
    double lastPpq = 0.0;
    std::atomic<bool> clearPulse { false };
    void setParam (const char* id, bool on);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BabyagaProcessor)
};
