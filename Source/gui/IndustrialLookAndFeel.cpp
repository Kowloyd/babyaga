// BABYAGA — IndustrialLookAndFeel.cpp
#include "IndustrialLookAndFeel.h"
#include "Widgets.h"

namespace bby::ui
{
IndustrialLookAndFeel::IndustrialLookAndFeel()
{
    setColour (juce::ComboBox::textColourId, juce::Colours::transparentBlack);   // text is drawn as dot matrix
    setColour (juce::PopupMenu::backgroundColourId, Palette::anthracite);
    setColour (juce::PopupMenu::textColourId, Palette::phosphor);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::phosphorDim.brighter (0.4f));
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::phosphor.brighter (0.3f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::TooltipWindow::backgroundColourId, Palette::glass);
    setColour (juce::TooltipWindow::textColourId, Palette::phosphor);
}

// ------------------------------------------------------------------ knobs --
void IndustrialLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    auto r = area.withSizeKeepingCentre (d, d);
    const bool onLight = (bool) s.getProperties().getWithDefault ("onLight", false);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float angle = a0 + pos * (a1 - a0);
    const auto c = r.getCentre();
    const float rad = d * 0.5f;

    // engraved scale ticks
    const auto tickCol = onLight ? Palette::engraveDark.withAlpha (0.75f) : Palette::engraveLight.withAlpha (0.55f);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const bool major = i == 0 || i == 5 || i == 10;
        const auto p1 = c.getPointOnCircumference (rad * 0.86f, a), p2 = c.getPointOnCircumference (rad * (major ? 1.0f : 0.95f), a);
        g.setColour (tickCol); g.drawLine ({ p1, p2 }, major ? 1.0f : 0.6f);
    }
    // value arc (amber, subtle) — from centre for bipolar parameters
    {
        const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength (0.0) : a0;
        juce::Path arc; arc.addCentredArc (c.x, c.y, rad * 0.79f, rad * 0.79f, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (Palette::amber.withAlpha (0.85f));
        g.strokePath (arc, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    auto knob = r.reduced (d * 0.25f);
    const auto style = s.getProperties().getWithDefault ("knob", "chrome").toString();
    if (style == "bakelite") drawBakeliteKnob (g, knob, angle);
    else                     drawChromeKnob (g, knob, angle);
}

void IndustrialLookAndFeel::drawChromeKnob (juce::Graphics& g, juce::Rectangle<float> r, float angle)
{
    // Photo 1 "ZERO / TRIP LEVEL": polished knurled chrome skirt, black centre cap, white index
    const auto c = r.getCentre(); const float rad = r.getWidth() * 0.5f;
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (r.translated (0.8f, 2.0f).expanded (0.8f));

    juce::ColourGradient chrome (juce::Colour (0xffF4F4F0), c.x - rad * 0.7f, c.y - rad * 0.8f, juce::Colour (0xff4A4A47), c.x + rad * 0.6f, c.y + rad, true);
    chrome.addColour (0.45, juce::Colour (0xffB9B8B2));
    chrome.addColour (0.7, juce::Colour (0xff7C7B76));
    g.setGradientFill (chrome); g.fillEllipse (r);
    // knurling: fine radial grooves around the skirt
    g.setColour (juce::Colours::black.withAlpha (0.22f));
    for (int i = 0; i < 48; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 48.0f;
        g.drawLine ({ c.getPointOnCircumference (rad * 0.80f, a), c.getPointOnCircumference (rad * 0.98f, a) }, 0.55f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawEllipse (r, 0.8f);
    // black cap with satin highlight
    auto cap = r.reduced (rad * 0.24f);
    juce::ColourGradient cg (juce::Colour (0xff3C3C3C), cap.getX(), cap.getY(), juce::Colour (0xff060606), cap.getRight(), cap.getBottom(), false);
    g.setGradientFill (cg); g.fillEllipse (cap);
    g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawEllipse (cap.reduced (0.6f), 0.6f);
    // index line
    g.setColour (juce::Colour (0xffF5F1E8));
    g.drawLine ({ c.getPointOnCircumference (rad * 0.18f, angle), c.getPointOnCircumference (rad * 0.72f, angle) }, juce::jmax (1.2f, rad * 0.09f));
}

void IndustrialLookAndFeel::drawBakeliteKnob (juce::Graphics& g, juce::Rectangle<float> r, float angle)
{
    // Photo 2 small instrument knob: black bakelite with flared skirt and cream pointer
    const auto c = r.getCentre(); const float rad = r.getWidth() * 0.5f;
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillEllipse (r.translated (0.6f, 1.6f).expanded (0.6f));
    juce::ColourGradient skirt (juce::Colour (0xff3A3936), c.x - rad, c.y - rad, juce::Colour (0xff0A0A0A), c.x + rad, c.y + rad, false);
    g.setGradientFill (skirt); g.fillEllipse (r);
    auto top = r.reduced (rad * 0.2f);
    juce::ColourGradient tg (juce::Colour (0xff4A4946), top.getX(), top.getY(), juce::Colour (0xff121212), top.getX(), top.getBottom(), false);
    g.setGradientFill (tg); g.fillEllipse (top);
    // fluting
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    for (int i = 0; i < 12; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 12.0f + angle;
        g.drawLine ({ c.getPointOnCircumference (rad * 0.62f, a), c.getPointOnCircumference (rad * 0.8f, a) }, 0.7f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawEllipse (top, 0.6f);
    g.setColour (Palette::gaugeFace);
    g.drawLine ({ c.getPointOnCircumference (rad * 0.1f, angle), c.getPointOnCircumference (rad * 0.92f, angle) }, juce::jmax (1.1f, rad * 0.1f));
}

// ---------------------------------------------------------------- toggles --
void IndustrialLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    const auto style = b.getProperties().getWithDefault ("style", "lamp").toString();
    const bool on = b.getToggleState();
    if (style == "bat")      drawBatToggle (g, r, on);
    else if (style == "cap") drawCapToggle (g, r, b.getButtonText(), on, down);
    else                     drawLamp (g, r, on);
}

void IndustrialLookAndFeel::drawLamp (juce::Graphics& g, juce::Rectangle<float> r, bool on)
{
    // amber jewel indicator in a chrome bezel (photo 1 "NEG TRIP / RESET")
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    auto b = r.withSizeKeepingCentre (d, d).reduced (1.0f);
    const auto c = b.getCentre();
    if (on)
    {
        juce::ColourGradient glow (Palette::amberGlow.withAlpha (0.45f), c.x, c.y, juce::Colours::transparentBlack, c.x + d * 0.9f, c.y, true);
        g.setGradientFill (glow); g.fillEllipse (b.expanded (d * 0.45f));
    }
    juce::ColourGradient bez (juce::Colour (0xffE5E4DF), b.getX(), b.getY(), juce::Colour (0xff55544F), b.getRight(), b.getBottom(), false);
    g.setGradientFill (bez); g.fillEllipse (b);
    auto jewel = b.reduced (d * 0.17f);
    juce::ColourGradient jg (on ? Palette::amberGlow : Palette::amberDim.brighter (0.25f), jewel.getX() + jewel.getWidth() * 0.35f, jewel.getY() + jewel.getHeight() * 0.3f,
                             on ? Palette::amber.darker (0.3f) : Palette::amberDim.darker (0.5f), jewel.getRight(), jewel.getBottom(), true);
    g.setGradientFill (jg); g.fillEllipse (jewel);
    // faceted highlight
    g.setColour (juce::Colours::white.withAlpha (on ? 0.65f : 0.3f));
    g.fillEllipse (jewel.getX() + jewel.getWidth() * 0.22f, jewel.getY() + jewel.getHeight() * 0.18f, jewel.getWidth() * 0.28f, jewel.getHeight() * 0.22f);
}

void IndustrialLookAndFeel::drawBatToggle (juce::Graphics& g, juce::Rectangle<float> r, bool on)
{
    // chrome bat-lever toggle on a hex nut (photos 1 + 2)
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    auto b = r.withSizeKeepingCentre (d * 0.62f, d * 0.62f);
    const auto c = b.getCentre();
    juce::Path hex; hex.addPolygon (c, 6, b.getWidth() * 0.5f, 0.3f);
    juce::ColourGradient ng (juce::Colour (0xffD6D5CF), b.getX(), b.getY(), juce::Colour (0xff5B5A55), b.getRight(), b.getBottom(), false);
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillPath (hex, juce::AffineTransform::translation (0.6f, 1.4f));
    g.setGradientFill (ng); g.fillPath (hex);
    g.setColour (juce::Colour (0xff2A2A28)); g.fillEllipse (b.reduced (b.getWidth() * 0.28f));
    // lever
    const float len = d * 0.46f, dir = on ? -1.0f : 1.0f;
    const juce::Point<float> tip { c.x, c.y + dir * len };
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawLine ({ c.translated (1.2f, 1.6f), tip.translated (1.2f, 1.6f) }, d * 0.13f);
    juce::ColourGradient lg (juce::Colour (0xffF8F8F4), c.x - 2.0f, c.y, juce::Colour (0xff6E6D68), c.x + 2.5f, c.y, false);
    g.setGradientFill (lg); g.drawLine ({ c, tip }, d * 0.12f);
    g.fillEllipse (tip.x - d * 0.1f, tip.y - d * 0.1f, d * 0.2f, d * 0.2f);
}

void IndustrialLookAndFeel::drawCapToggle (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, bool on, bool down)
{
    auto c = r.reduced (1.0f);
    const float rad = c.getHeight() * 0.32f;
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (c.translated (0, 1.0f), rad);
    juce::ColourGradient bez (juce::Colour (0xff8F8E89), c.getX(), c.getY(), juce::Colour (0xff3A3936), c.getX(), c.getBottom(), false);
    g.setGradientFill (bez); g.fillRoundedRectangle (c, rad);
    auto cap = c.reduced (1.6f).translated (0, down ? 0.6f : 0.0f);
    juce::ColourGradient cg (juce::Colour (0xff2D2D2D), cap.getX(), cap.getY(), juce::Colour (0xff070707), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (cg); g.fillRoundedRectangle (cap, rad * 0.8f);
    if (on)
    {
        g.setColour (Palette::amber.withAlpha (0.18f)); g.fillRoundedRectangle (cap, rad * 0.8f);
        g.setColour (Palette::amber.withAlpha (0.8f)); g.fillRect (cap.getX() + 3.0f, cap.getBottom() - 2.2f, cap.getWidth() - 6.0f, 1.2f);
    }
    g.setFont (Fonts::extraBold (juce::jmin (10.0f, cap.getHeight() * 0.78f)).withExtraKerningFactor (0.04f));
    g.setColour (on ? Palette::amberGlow : juce::Colour (0xffD8D5CC));
    g.drawText (text, cap.withTrimmedBottom (1.0f), juce::Justification::centred, false);
}

// ------------------------------------------------------------ combo boxes --
void IndustrialLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    Draw::well (g, r, 2.5f);
    auto glass = r.reduced (2.0f);
    g.setColour (Palette::glass); g.fillRoundedRectangle (glass, 1.5f);
    auto textArea = glass.reduced (4.0f, 0.0f).withTrimmedRight (8.0f);
    auto text = box.getText().toUpperCase();
    // dot pitch from the box height, shrunk (down to 0.8) so short values fit narrow boxes
    float pitch = juce::jlimit (0.9f, 1.6f, (glass.getHeight() - 4.0f) / 8.0f);
    if (text.isNotEmpty()) pitch = juce::jmax (0.8f, juce::jmin (pitch, textArea.getWidth() / ((float) text.length() * 6.0f - 1.0f)));
    // trim to fit
    while (text.isNotEmpty() && Draw::matrixTextWidth (text, pitch) > textArea.getWidth()) text = text.dropLastCharacters (1);
    Draw::matrixText (g, text, textArea, pitch, juce::Justification::centredLeft, false);
    // drop arrow
    juce::Path tri; const float ax = glass.getRight() - 7.0f, ay = glass.getCentreY();
    tri.addTriangle (ax - 3.0f, ay - 1.5f, ax + 3.0f, ay - 1.5f, ax, ay + 2.0f);
    g.setColour (Palette::phosphor.withAlpha (0.7f)); g.fillPath (tri);
}

void IndustrialLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (box.getLocalBounds());
    label.setColour (juce::Label::textColourId, juce::Colours::transparentBlack);
}

juce::Font IndustrialLookAndFeel::getComboBoxFont (juce::ComboBox&) { return Fonts::medium (10.0f); }

// -------------------------------------------------------------- popup menu --
void IndustrialLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (Palette::anthracite.darker (0.3f));
    g.setColour (Palette::phosphor.withAlpha (0.25f));
    g.drawRect (0, 0, w, h, 1);
}

void IndustrialLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                                               bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String&,
                                               const juce::Drawable*, const juce::Colour*)
{
    auto r = area.toFloat();
    if (isSeparator) { g.setColour (Palette::phosphor.withAlpha (0.15f)); g.fillRect (r.reduced (6.0f, r.getHeight() * 0.5f - 0.5f)); return; }
    if (isHighlighted && isActive) { g.setColour (Palette::phosphorDim.brighter (0.5f)); g.fillRect (r); }
    g.setFont (getPopupMenuFont());
    g.setColour (Palette::phosphor.withAlpha (isActive ? (isHighlighted ? 1.0f : 0.85f) : 0.35f));
    g.drawText (text, r.withTrimmedLeft (18.0f), juce::Justification::centredLeft, true);
    if (isTicked) { g.setColour (Palette::amber); g.fillEllipse (r.getX() + 7.0f, r.getCentreY() - 2.5f, 5.0f, 5.0f); }
    if (hasSubMenu) { juce::Path t; t.addTriangle (r.getRight() - 10, r.getCentreY() - 3, r.getRight() - 10, r.getCentreY() + 3, r.getRight() - 6, r.getCentreY()); g.fillPath (t); }
}

juce::Font IndustrialLookAndFeel::getPopupMenuFont() { return Fonts::medium (12.0f); }

void IndustrialLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setFont (Fonts::semiBold (9.5f).withExtraKerningFactor (0.15f));
    g.setColour (Palette::amber.withAlpha (0.85f));
    g.drawText (name, area.toFloat().withTrimmedLeft (8.0f), juce::Justification::bottomLeft, false);
}
} // namespace bby::ui
