// BABYAGA — PluginEditor.cpp
#include "PluginEditor.h"

using namespace bby::ui;

// ================================================================ Content
BabyagaContent::BabyagaContent (UiContext& c)
    : header (c), footer (c), texture (c), hybrid (c), ejchMaster (c), zedMaster (c)
{
    addAndMakeVisible (header); addAndMakeVisible (footer);
    for (int i = 0; i < 6; ++i) { em[(size_t) i] = std::make_unique<EmModuleTile> (c, i); addAndMakeVisible (*em[(size_t) i]); }
    addAndMakeVisible (texture); addAndMakeVisible (hybrid); addAndMakeVisible (ejchMaster);
    for (int i = 0; i < 3; ++i) { zed[(size_t) i] = std::make_unique<ZedModulePanel> (c, i); addAndMakeVisible (*zed[(size_t) i]); }
    addAndMakeVisible (zedMaster);
    setSize (BabyagaEditor::kW, BabyagaEditor::kH);
}

void BabyagaContent::resized()
{
    header.setBounds (0, 0, 1100, 58);
    // ---- ENGINE ONE · EJCH (upper) ----
    for (int i = 0; i < 6; ++i) em[(size_t) i]->setBounds (16 + (i % 3) * 178, 88 + (i / 3) * 163, 172, 157);
    texture.setBounds (552, 88, 178, 320);
    hybrid.setBounds (736, 88, 178, 320);
    ejchMaster.setBounds (920, 88, 164, 320);
    // ---- ENGINE TWO · ZED (lower) ----
    for (int i = 0; i < 3; ++i) zed[(size_t) i]->setBounds (16 + i * 286, 450, 280, 254);
    zedMaster.setBounds (876, 450, 208, 254);
    footer.setBounds (0, 714, 1100, 46);
}

void BabyagaContent::paint (juce::Graphics& g)
{
    // chassis: brushed aluminium with relief
    Draw::plate (g, getLocalBounds().toFloat(), Material::Aluminium, false, 0.0f);
    // section bays: recessed anthracite trays that the plates are screwed into
    for (auto r : { juce::Rectangle<float> (8, 62, 1084, 352), juce::Rectangle<float> (8, 420, 1084, 290) })
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (1.0f), 5.0f);
        juce::ColourGradient tray (Palette::anthraciteWarm.darker (0.3f), r.getX(), r.getY(), Palette::graphite.darker (0.5f), r.getX(), r.getBottom(), false);
        g.setGradientFill (tray); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine (r.getX() + 4, r.getBottom() + 0.5f, r.getRight() - 4, r.getBottom() + 0.5f, 1.0f);   // lit lower lip
        juce::ColourGradient inner (juce::Colours::black.withAlpha (0.6f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getY() + 10.0f, false);
        g.setGradientFill (inner); g.fillRoundedRectangle (r, 4.0f);
    }
    // engine placards (photo 1 "RADIATION")
    Draw::placard (g, { 16, 66, 250, 18 }, "ENGINE ONE  ·  EJCH", 12.5f);
    Draw::engraved (g, "ELECTROMAGNETIC SOURCES  ·  TEXTURE  ·  HYBRID PHYSICAL MODEL", { 276, 66, 600, 18 }, false, 8.6f, juce::Justification::centredLeft);
    Draw::placard (g, { 16, 426, 250, 18 }, "ENGINE TWO  ·  ZED", 12.5f);
    Draw::engraved (g, "SIX OSCILLATORS  ·  THREE MODULES", { 276, 426, 600, 18 }, false, 8.6f, juce::Justification::centredLeft);
    // rack serial plates (detail from photo 1: "CD118-56421")
    g.setFont (Fonts::medium (6.5f).withExtraKerningFactor (0.12f));
    g.setColour (Palette::engraveLight.withAlpha (0.45f));
    g.drawText ("BBY-EJ-5106", juce::Rectangle<float> (980, 68, 100, 14), juce::Justification::centredRight, false);
    g.drawText ("BBY-ZD-5107", juce::Rectangle<float> (980, 428, 100, 14), juce::Justification::centredRight, false);
}

// ================================================================= Editor
BabyagaEditor::BabyagaEditor (BabyagaProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p),
      ctx { p, p.apvts, nullptr },
      content (ctx)
{
    ctx.onTouch = [this] (const juce::String& n, const juce::String& v) { content.header.showParameter (n, v); };
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    const float saved = (float) proc.apvts.state.getProperty ("uiScale", 1.0);
    content.header.onScale = [this] (float s) { applyScale (s); };
    content.header.scale.setSelectedId (juce::jlimit (1, 5, (int) std::lround ((saved - 0.25f) / 0.25f)), juce::dontSendNotification);

    setResizable (true, true);
    setResizeLimits (kW / 2, kH / 2, kW * 3 / 2, kH * 3 / 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / kH);
    setSize ((int) (kW * saved), (int) (kH * saved));
}

BabyagaEditor::~BabyagaEditor() { setLookAndFeel (nullptr); }

void BabyagaEditor::applyScale (float s)
{
    s = juce::jlimit (0.5f, 1.5f, s);
    proc.apvts.state.setProperty ("uiScale", s, nullptr);
    setSize ((int) std::lround (kW * s), (int) std::lround (kH * s));
}

void BabyagaEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, kW, kH);
}
