// BABYAGA — Parameters.h
// Single source of truth for every host-automatable parameter.
// One declaration table drives both:
//   · the APVTS layout (IDs, ranges, defaults, display text)
//   · the Binder that copies APVTS → bby::SynthParams each block (audio thread)
//     and SynthParams → APVTS for the Random system (message thread).
#pragma once
#include <JuceHeader.h>
#include "dsp/SynthParams.h"
#include <functional>

namespace bby::params
{
enum class Kind { Float, Bool, Choice };

struct Def
{
    juce::String id, name;
    Kind kind = Kind::Float;
    juce::NormalisableRange<float> range { 0.0f, 1.0f };
    float def = 0.0f;
    juce::StringArray choices;
    juce::String unit;
    std::function<void (SynthParams&, float)> set;
    std::function<float (const SynthParams&)> get;
};

/** Every parameter definition, in a stable order. */
const std::vector<Def>& definitions();

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

class Binder
{
public:
    void attach (juce::AudioProcessorValueTreeState& apvts);
    /** Audio thread: lock-free read of all raw values into `p`. */
    void pull (SynthParams& p) const noexcept;
    /** Message thread: write changed values back to the host-visible parameters. */
    void push (juce::AudioProcessorValueTreeState& apvts, const SynthParams& p) const;
private:
    struct Entry { const Def* def; std::atomic<float>* raw; };
    std::vector<Entry> entries;
};

// Section IDs used by the per-module RANDOM buttons
enum class Section { Em1, Em2, Em3, Em4, Em5, Em6, Texture, Hybrid, Peak, Prophet, Juno, EjchAll, ZedAll, Global };
} // namespace bby::params
