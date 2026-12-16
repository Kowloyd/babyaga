// BABYAGA — Panels.h
// Every panel of the main window. Each visible control is attached to a
// host-automatable parameter (APVTS attachment) or triggers a real action
// (RANDOM). Layout is in unscaled 1100×760 "design pixels"; the editor
// scales the whole content with an AffineTransform (50 %–150 %).
#pragma once
#include <JuceHeader.h>
#include "Widgets.h"
#include "plugin/PluginProcessor.h"

namespace bby::ui
{
struct UiContext
{
    BabyagaProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<void (const juce::String& name, const juce::String& value)> onTouch;
};

/** Base: owns controls + attachments, draws its plate and engraved captions. */
class Panel : public juce::Component
{
public:
    Panel (UiContext& c, Material m, bool onLight) : ctx (c), material (m), light (onLight) {}
    void paint (juce::Graphics&) override;

protected:
    juce::Slider& knob (const juce::String& paramId, const juce::String& caption, bool bakelite = false);
    juce::ToggleButton& toggle (const juce::String& paramId, const juce::String& text, const juce::String& style);
    juce::ComboBox& combo (const juce::String& paramId);
    CapButton& randomButton (params::Section s, juce::Colour ring = Palette::zoneRed);

    /** Place a knob centred at (cx, cy) with diameter d; caption is drawn underneath. */
    static void place (juce::Component& c, float cx, float cy, float d);
    virtual void paintPlate (juce::Graphics&);
    virtual void paintDecor (juce::Graphics&) {}
    void title (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float h = 10.5f);

    UiContext& ctx;
    Material material;
    bool light;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<CapButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    std::map<juce::Component*, juce::String> captions;
};

class EmModuleTile : public Panel, private juce::Timer
{
public:
    EmModuleTile (UiContext&, int index);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    int idx;
    juce::String pre;
    juce::ToggleButton *on {}, *sync {};
    juce::ComboBox* model {};
    juce::Slider *level {}, *tune {}, *pan {}, *rate {};
    CapButton* rnd {};
    MatrixDisplay info;
};

class TexturePanel : public Panel
{
public:
    explicit TexturePanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton *on {}, *sync {};
    std::array<juce::Slider*, 6> gen {};
    std::array<juce::Slider*, 9> macro {};
    CapButton* rnd {};
};

class HybridPanel : public Panel
{
public:
    explicit HybridPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton* on {};
    juce::ComboBox* body {};
    std::array<juce::Slider*, 9> k {};
    std::array<juce::Slider*, 4> env {};
    CapButton* rnd {};
};

class EjchMasterPanel : public Panel
{
public:
    explicit EjchMasterPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::Slider *morph {}, *spread {}, *vol {}, *gtime {}, *gpitch {}, *freq {}, *rate {};
    std::array<juce::Slider*, 4> env {};
    juce::ToggleButton *glide {}, *sOn {}, *sSync {}, *sQnt {}, *sMidi {};
    CapButton* rnd {};
};

class ZedModulePanel : public Panel, private juce::Timer
{
public:
    ZedModulePanel (UiContext&, int index);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    int idx;
    juce::Colour zone;
    juce::ToggleButton *on {}, *osc1 {}, *osc2 {}, *lpf24 {};
    juce::Slider *vol {}, *tune {}, *glide {}, *gtime {}, *cut {}, *res {}, *hpf {}, *envAmt {}, *wave {}, *color {}, *detune {};
    std::array<juce::Slider*, 4> env {};
    juce::ComboBox* chorus {};
    CapButton* rnd {};
    AnalogMeter meter;
    MatrixDisplay info;
};

class ZedMasterPanel : public Panel
{
public:
    explicit ZedMasterPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::Slider *morph {}, *spread {}, *vol {}, *glide {};
    std::array<juce::Slider*, 4> env {};
    CapButton* rnd {};
};

class HeaderBar : public Panel, private juce::Timer
{
public:
    explicit HeaderBar (UiContext&);
    void resized() override;
    void showParameter (const juce::String& name, const juce::String& value);
    juce::ComboBox scale;
    std::function<void (float)> onScale;
private:
    void paintPlate (juce::Graphics&) override;
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    MatrixDisplay display;
    AnalogMeter outMeter { "OUTPUT" };
    juce::ToggleButton *ejchOn {}, *zedOn {};
    juce::Slider* master {};
    juce::String lastName = "BABYAGA", lastValue = "READY";
    int touchHold = 0;
};

class FooterBar : public Panel
{
public:
    explicit FooterBar (UiContext&);
    void resized() override;
private:
    void paintPlate (juce::Graphics&) override;
    void paintDecor (juce::Graphics&) override;
    RibbonSlider ribbon;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ribbonAtt;
    juce::ComboBox* target {};
    juce::Slider* bend {};
    CapButton* globalRnd {};
};
} // namespace bby::ui
