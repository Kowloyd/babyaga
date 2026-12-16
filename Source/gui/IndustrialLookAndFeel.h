// BABYAGA — IndustrialLookAndFeel.h
// Knobs (chrome knurled "TRIP LEVEL" knob, black bakelite skirt knob),
// bat-lever toggles, amber jewel lamps, matrix-display combo boxes and an
// anthracite/phosphor popup menu.
//
// Per-component styling via properties:
//   Slider     "knob"  = "chrome" | "bakelite"     "onLight" = true/false
//   ToggleBtn  "style" = "lamp" | "bat" | "cap"
#pragma once
#include <JuceHeader.h>
#include "Palette.h"

namespace bby::ui
{
class IndustrialLookAndFeel : public juce::LookAndFeel_V4
{
public:
    IndustrialLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuSectionHeader (juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;

private:
    void drawChromeKnob (juce::Graphics&, juce::Rectangle<float>, float angle);
    void drawBakeliteKnob (juce::Graphics&, juce::Rectangle<float>, float angle);
    void drawLamp (juce::Graphics&, juce::Rectangle<float>, bool on);
    void drawBatToggle (juce::Graphics&, juce::Rectangle<float>, bool on);
    void drawCapToggle (juce::Graphics&, juce::Rectangle<float>, const juce::String&, bool on, bool down);
};
} // namespace bby::ui
