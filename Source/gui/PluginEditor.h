// BABYAGA — PluginEditor.h
#pragma once
#include <JuceHeader.h>
#include "IndustrialLookAndFeel.h"
#include "Panels.h"

/** Fixed 1100×760 design surface, scaled as a whole (50 %–150 %) so layout,
    logo and typography never distort. */
class BabyagaContent : public juce::Component
{
public:
    explicit BabyagaContent (bby::ui::UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;

    bby::ui::HeaderBar header;
    bby::ui::FooterBar footer;
private:
    std::array<std::unique_ptr<bby::ui::EmModuleTile>, 6> em;
    bby::ui::TexturePanel texture;
    bby::ui::HybridPanel hybrid;
    bby::ui::EjchMasterPanel ejchMaster;
    std::array<std::unique_ptr<bby::ui::ZedModulePanel>, 3> zed;
    bby::ui::ZedMasterPanel zedMaster;
};

class BabyagaEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int kW = 1100, kH = 760;
    explicit BabyagaEditor (BabyagaProcessor&);
    ~BabyagaEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }

private:
    void applyScale (float s);
    BabyagaProcessor& proc;
    bby::ui::IndustrialLookAndFeel lnf;
    bby::ui::UiContext ctx;
    BabyagaContent content;
    juce::TooltipWindow tooltips { this, 600 };
};
