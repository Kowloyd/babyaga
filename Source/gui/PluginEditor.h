// BABYAGA — PluginEditor.h
#pragma once
#include <JuceHeader.h>
#include "IndustrialLookAndFeel.h"
#include "Panels.h"
#include "FxPanel.h"
#include "Windows.h"

/** Fixed 1100×760 design surface: a two-row, 84 HP Eurorack case. Scaled as a
    whole (50 %–150 %) so layout, logo and typography never distort. */
class BabyagaContent : public juce::Component
{
public:
    explicit BabyagaContent (bby::ui::UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    /** Right-click on any knob / slider / the ribbon: MIDI LEARN menu. */
    void mouseDown (const juce::MouseEvent&) override;

    bby::ui::SystemModule system;
private:
    std::array<std::unique_ptr<bby::ui::EmModuleTile>, 6> em;
    bby::ui::TexturePanel texture;
    bby::ui::HybridPanel hybrid;
    bby::ui::EjchMasterPanel ejchMaster;
    std::array<std::unique_ptr<bby::ui::ZedModulePanel>, 3> zed;
    bby::ui::ZedMasterPanel zedMaster;
    bby::ui::PerformModule perform;
    bby::ui::FxPanel fxPanel;
    bby::ui::PresetWindow presetWindow;
    bby::ui::PatchWindow patchWindow;
    bby::ui::MpeWindow mpeWindow;
    bby::ui::SplitWindow splitWindow;
    bby::ui::LockWindow lockWindow;
    bby::ui::UiContext& ctx;
    void showOverlay (juce::Component&);
    std::vector<juce::Component*> overlays() { return { &fxPanel, &presetWindow, &patchWindow, &mpeWindow, &splitWindow, &lockWindow }; }
    /** Lays modules side by side from their HP widths. */
    static void rack (std::initializer_list<bby::ui::Panel*>, int y);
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
