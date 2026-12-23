// BABYAGA — Widgets.h
// Drawing primitives (brushed / relief metal, screws, placards, engraving,
// dot-matrix text) and the custom display widgets.
#pragma once
#include <JuceHeader.h>
#include "Palette.h"

namespace bby::ui
{
// ---------------------------------------------------------------- drawing --
namespace Draw
{
    /** Raised, screwed-on metal plate with brushed grain and bevelled relief. */
    void plate (juce::Graphics&, juce::Rectangle<float>, Material, bool screws = true, float corner = 3.0f);
    /** Eurorack faceplate: brushed panel, square edges, oval mounting slots with screws on the rails
        (two slots for narrow modules, four from 10 HP up), small maker mark at the bottom. */
    void faceplate (juce::Graphics&, juce::Rectangle<float>, Material, bool onLight, bool makerMark = true);
    /** Horizontal Eurorack rail (extruded aluminium with threaded-strip channel). */
    void rail (juce::Graphics&, juce::Rectangle<float>);
    /** Oiled walnut with lacquer sheen and rounded, light-catching edges (case frame). */
    void wood (juce::Graphics&, juce::Rectangle<float>, bool verticalGrain);
    /** Recessed well (for displays, ribbon, meters). */
    void well (juce::Graphics&, juce::Rectangle<float>, float corner = 3.0f);
    /** Raised diamond-tread relief pattern (subtle, for chassis bands). */
    void reliefTread (juce::Graphics&, juce::Rectangle<float>, float alpha = 0.10f);
    void screw (juce::Graphics&, juce::Point<float> centre, float radius);
    /** Black riveted name placard with cream engraved capitals (photo 1 "RADIATION"). */
    void placard (juce::Graphics&, juce::Rectangle<float>, const juce::String&, float textH = 11.0f);
    /** Engraved caption: cream on dark metal, dark-with-highlight on aluminium. */
    void engraved (juce::Graphics&, const juce::String&, juce::Rectangle<float>, bool onLight,
                   float height = 8.5f, juce::Justification j = juce::Justification::centred);
    /** Painted cockpit zone frame around a module (photo 2). */
    void zoneFrame (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    /** 5×7 dot-matrix text (vintage calculator / instrument display). */
    void matrixText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, float dotPitch,
                     juce::Justification j = juce::Justification::centredLeft, bool drawUnlitCells = true);
    float matrixTextWidth (const juce::String&, float dotPitch);
}

// ---------------------------------------------------------------- widgets --
/** Black glass multi-line dot-matrix display. */
class MatrixDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    void setLines (const juce::StringArray& l) { if (l != lines) { lines = l; repaint(); } }
    void setDotPitch (float p) { pitch = p; repaint(); }
    void paint (juce::Graphics&) override;
    /** Optional: makes the display a button (preset selectors). */
    std::function<void()> onClick;
    void mouseDown (const juce::MouseEvent& e) override { if (onClick && e.mods.isLeftButtonDown()) onClick(); }
private:
    juce::StringArray lines;
    float pitch = 2.0f;
};

/** 8 × 4 dot-matrix view of the looper: recorded cells glow with their level, the playhead
    cell is bright (amber while recording), status line underneath. Fed from atomics by a timer. */
class LoopMatrix : public juce::Component
{
public:
    void setState (const std::array<float, 32>& cells, float position, int state, const juce::String& lengthText);
    void paint (juce::Graphics&) override;
private:
    std::array<float, 32> level {};
    float pos = 0.0f; int st = 0; juce::String lenText;
};

/** ZED signal-routing diagram: three module nodes, link arrows (brightness = amount),
    links dropped to break a cycle drawn dashed red, output feeds into MIX. */
class RouteDiagram : public juce::Component
{
public:
    void setState (const float (&links)[3][3], int activeMask, int droppedMask, const bool (&outs)[3]);
    void paint (juce::Graphics&) override;
private:
    float amt[3][3] {};
    int active = 0, dropped = 0;
    bool out[3] { true, true, true };
};

/** Cream-faced moving-needle meter (photo 1 "CHAMBER CURRENT" style). */
class AnalogMeter : public juce::Component
{
public:
    explicit AnalogMeter (juce::String caption = "OUTPUT") : label (std::move (caption)) {}
    /** Linear peak 0..1+; ballistics are applied here. */
    void setLevel (float linear);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    float needle = 0.0f;   // 0..1 across the scale
};

/** Momentary RANDOM push cap (photo 2 air-brake buttons), red bezel ring. */
class CapButton : public juce::TextButton
{
public:
    CapButton (const juce::String& label, juce::Colour ring) : juce::TextButton (label) { ringColour = ring; }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::Colour ringColour;
};

/** Virtual ribbon controller — springs back to centre when RETURN is set. */
class RibbonSlider : public juce::Slider
{
public:
    explicit RibbonSlider (bool vertical = false);
    bool springBack = true;
    void mouseUp (const juce::MouseEvent&) override;
    void paint (juce::Graphics&) override;
};
} // namespace bby::ui
