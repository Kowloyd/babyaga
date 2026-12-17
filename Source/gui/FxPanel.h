// BABYAGA — FxPanel.h
// MASTER EFFECTS overlay (opened with the FX cap on SYSTEM): one 84 HP row of Eurorack modules —
// FX SENDS · DELAY · REVERB · DISTORTION · SATURATION — over the dimmed instrument.
#pragma once
#include "Panels.h"

namespace bby::ui
{
/** Base for an effect module: ON lamp + factory PRESET selector in the header. */
class FxModule : public Panel
{
public:
    FxModule (UiContext& c, Material m, int hp, const juce::String& title, const juce::String& onId, int effectIndex);
protected:
    void layoutHeader();
    void paintDecor (juce::Graphics&) override;
    virtual void paintBody (juce::Graphics&) {}
    juce::String name;
    juce::ToggleButton* on {};
    juce::ComboBox preset;
    int fx = 0;
};

class FxSendsModule : public Panel
{
public:
    explicit FxSendsModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ComboBox* mode {};
    std::array<juce::Slider*, 4> e {}, z {};
};

class DelayModule : public FxModule
{
public:
    explicit DelayModule (UiContext&);
    void resized() override;
private:
    void paintBody (juce::Graphics&) override;
    juce::ComboBox *mode {}, *div {};
    juce::ToggleButton* sync {};
    std::array<juce::Slider*, 8> k {};
};

class ReverbModule : public FxModule
{
public:
    explicit ReverbModule (UiContext&);
    void resized() override;
private:
    std::array<juce::Slider*, 10> k {};
};

class DistortionModule : public FxModule
{
public:
    explicit DistortionModule (UiContext&);
    void resized() override;
private:
    juce::ComboBox* mode {};
    std::array<juce::Slider*, 6> k {};
};

class SaturationModule : public FxModule
{
public:
    explicit SaturationModule (UiContext&);
    void resized() override;
private:
    std::array<juce::Slider*, 7> k {};
};

class FxPanel : public juce::Component
{
public:
    explicit FxPanel (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;   // click outside the rack closes it
    std::function<void()> onClose;
private:
    FxSendsModule sends;
    DelayModule delay;
    ReverbModule reverb;
    DistortionModule dist;
    SaturationModule sat;
    CapButton close { "CLOSE", Palette::aluShade };
    juce::Rectangle<int> rackArea;
};
} // namespace bby::ui
