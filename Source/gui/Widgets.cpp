// BABYAGA — Widgets.cpp
#include "Widgets.h"
#include "BinaryData.h"
#include <map>

namespace bby::ui
{
// ================================================================ fonts ===
namespace
{
juce::Typeface::Ptr face (const void* data, size_t size)
{
    return juce::Typeface::createSystemTypefaceFor (data, size);
}
juce::Font makeFont (const juce::Typeface::Ptr& tf, float h) { return juce::Font (juce::FontOptions (tf).withHeight (h)); }
}

juce::Font Fonts::extraBold (float h) { static auto tf = face (BinaryData::MontserratExtraBold_ttf, BinaryData::MontserratExtraBold_ttfSize); return makeFont (tf, h); }
juce::Font Fonts::semiBold (float h)  { static auto tf = face (BinaryData::MontserratSemiBold_ttf,  BinaryData::MontserratSemiBold_ttfSize);  return makeFont (tf, h); }
juce::Font Fonts::medium (float h)    { static auto tf = face (BinaryData::MontserratMedium_ttf,    BinaryData::MontserratMedium_ttfSize);    return makeFont (tf, h); }
juce::Font Fonts::light (float h)     { static auto tf = face (BinaryData::MontserratLight_ttf,     BinaryData::MontserratLight_ttfSize);     return makeFont (tf, h); }
juce::Font Fonts::thin (float h)      { static auto tf = face (BinaryData::MontserratThin_ttf,      BinaryData::MontserratThin_ttfSize);      return makeFont (tf, h); }

// ======================================================= brushed metal ===
namespace
{
struct MaterialSpec { juce::Colour base, hi, lo; float grain; };

MaterialSpec spec (Material m)
{
    switch (m)
    {
        case Material::Aluminium:  return { Palette::aluMid, Palette::alu, Palette::aluShade, 0.10f };
        case Material::Anthracite: return { Palette::anthracite.brighter (0.15f), Palette::anthracite.brighter (0.6f), Palette::anthracite.darker (0.5f), 0.12f };
        case Material::Bronze:     return { Palette::bronzeDark.interpolatedWith (Palette::bronze, 0.45f), Palette::copper, Palette::bronzeDark.darker (0.4f), 0.11f };
        case Material::Graphite:   return { Palette::graphite.brighter (0.25f), Palette::aluDeep, Palette::graphite.darker (0.6f), 0.10f };
    }
    return { juce::Colours::grey, juce::Colours::white, juce::Colours::black, 0.1f };
}

/** Tileable 2× density brushed texture: long horizontal streaks + fine pixel grain. */
const juce::Image& brushedTile (Material m)
{
    static std::map<int, juce::Image> cache;
    auto& img = cache[(int) m];
    if (img.isValid()) return img;

    const int W = 1024, H = 256;
    const auto s = spec (m);
    img = juce::Image (juce::Image::RGB, W, H, true);
    juce::Random rnd (0xB4B7A6 + (int) m * 77);
    std::vector<float> lum ((size_t) (W * H), 0.0f);

    // streaks wrap horizontally so the tile is seamless
    for (int i = 0; i < 9000; ++i)
    {
        const int y = rnd.nextInt (H), x0 = rnd.nextInt (W), len = 40 + rnd.nextInt (520);
        const float v = (rnd.nextFloat() - 0.5f) * s.grain;
        for (int k = 0; k < len; ++k) lum[(size_t) (y * W + (x0 + k) % W)] += v;
    }
    // slow row-to-row variation (brush passes)
    float walk = 0.0f;
    for (int y = 0; y < H; ++y)
    {
        walk = walk * 0.9f + (rnd.nextFloat() - 0.5f) * 0.04f;
        for (int x = 0; x < W; ++x)
        {
            float v = lum[(size_t) (y * W + x)] + walk + (rnd.nextFloat() - 0.5f) * s.grain * 0.35f;
            const auto c = v >= 0 ? s.base.interpolatedWith (s.hi, juce::jlimit (0.0f, 1.0f, v * 2.2f))
                                  : s.base.interpolatedWith (s.lo, juce::jlimit (0.0f, 1.0f, -v * 2.2f));
            img.setPixelAt (x, y, c);
        }
    }
    return img;
}
} // namespace

/** Tileable walnut grain (vertical, 2× density): growth rings warped by low-frequency noise + pores. */
static const juce::Image& woodTile()
{
    static juce::Image img;
    if (img.isValid()) return img;
    const int W = 128, H = 1024;
    img = juce::Image (juce::Image::RGB, W, H, true);
    juce::Random rnd (0x57A1);
    float warp[64]; for (auto& w : warp) w = rnd.nextFloat();
    auto noise = [&] (float y) { const float p = y / (float) H * 8.0f; const int i = (int) p; const float f = p - (float) i;
                                 const float a = warp[i & 63], b = warp[(i + 1) & 63]; return a + (b - a) * (f * f * (3 - 2 * f)); };
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float yy = (float) y;
            const float bend = 18.0f * std::sin (yy * 0.0061f + 1.3f) + 9.0f * noise (yy) + 4.0f * std::sin (yy * 0.023f);
            float ring = std::sin (((float) x + bend) * 0.42f + 2.0f * std::sin (yy * 0.004f));
            ring = 0.5f + 0.5f * ring; ring = ring * ring * ring;
            const float pores = rnd.nextFloat() < 0.04f ? 0.35f : 0.0f;
            const float streak = 0.12f * std::sin ((float) x * 2.7f + yy * 0.002f);
            float v = juce::jlimit (0.0f, 1.0f, 0.55f - 0.45f * ring + streak - pores);
            const auto c = v < 0.5f ? Palette::woodDark.interpolatedWith (Palette::woodBase, v * 2.0f)
                                    : Palette::woodBase.interpolatedWith (Palette::woodLight, (v - 0.5f) * 2.0f);
            img.setPixelAt (x, y, c);
        }
    return img;
}

// ============================================================ drawing ===
namespace Draw
{
void plate (juce::Graphics& g, juce::Rectangle<float> r, Material m, bool screws, float corner)
{
    // drop shadow (plate sits proud of the chassis)
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.5f).expanded (0.5f), corner + 0.5f);

    juce::Path p; p.addRoundedRectangle (r, corner);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (p);
        g.setFillType (juce::FillType (brushedTile (m), juce::AffineTransform::scale (0.5f).translated (r.getX(), r.getY())));
        g.fillRect (r);
        // directional light: a soft sheen falling from the upper left
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (m == Material::Aluminium ? 0.18f : 0.08f), r.getX(), r.getY(),
                                    juce::Colours::black.withAlpha (0.16f), r.getRight(), r.getBottom(), false);
        sheen.addColour (0.45, juce::Colours::transparentWhite);
        g.setGradientFill (sheen);
        g.fillRect (r);
    }
    // bevel: lit top/left edge, shaded bottom/right edge
    g.setColour (juce::Colours::white.withAlpha (m == Material::Aluminium ? 0.55f : 0.22f));
    g.drawLine (r.getX() + corner, r.getY() + 0.75f, r.getRight() - corner, r.getY() + 0.75f, 1.0f);
    g.drawLine (r.getX() + 0.75f, r.getY() + corner, r.getX() + 0.75f, r.getBottom() - corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (r.getX() + corner, r.getBottom() - 0.75f, r.getRight() - corner, r.getBottom() - 0.75f, 1.0f);
    g.drawLine (r.getRight() - 0.75f, r.getY() + corner, r.getRight() - 0.75f, r.getBottom() - corner, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, corner, 0.6f);

    if (screws)
    {
        const float s = 3.4f, in = 7.0f;
        screw (g, { r.getX() + in, r.getY() + in }, s);
        screw (g, { r.getRight() - in, r.getY() + in }, s);
        screw (g, { r.getX() + in, r.getBottom() - in }, s);
        screw (g, { r.getRight() - in, r.getBottom() - in }, s);
    }
}

void faceplate (juce::Graphics& g, juce::Rectangle<float> r, Material m, bool onLight, bool makerMark)
{
    // panel edge shadow onto the neighbouring module / rail
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (r.translated (1.0f, 1.0f));
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setFillType (juce::FillType (brushedTile (m), juce::AffineTransform::scale (0.5f).translated (r.getX(), r.getY())));
        g.fillRect (r);
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (m == Material::Aluminium ? 0.16f : 0.07f), r.getX(), r.getY(),
                                    juce::Colours::black.withAlpha (0.14f), r.getRight(), r.getBottom(), false);
        sheen.addColour (0.45, juce::Colours::transparentWhite);
        g.setGradientFill (sheen); g.fillRect (r);
    }
    // milled edges
    g.setColour (juce::Colours::white.withAlpha (m == Material::Aluminium ? 0.5f : 0.2f));
    g.drawLine (r.getX() + 0.5f, r.getY(), r.getX() + 0.5f, r.getBottom(), 1.0f);
    g.drawLine (r.getX(), r.getY() + 0.5f, r.getRight(), r.getY() + 0.5f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawLine (r.getRight() - 0.5f, r.getY(), r.getRight() - 0.5f, r.getBottom(), 1.0f);
    g.drawLine (r.getX(), r.getBottom() - 0.5f, r.getRight(), r.getBottom() - 0.5f, 1.0f);

    // oval mounting slots: 7.5 px from top/bottom, one HP in from the left (and right on wide panels)
    auto slot = [&] (float cx, float cy)
    {
        auto s = juce::Rectangle<float> (cx - 5.0f, cy - 3.2f, 10.0f, 6.4f);
        g.setColour (juce::Colour (0xff0B0B0B)); g.fillRoundedRectangle (s, 3.2f);
        g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (s.translated (0, 0.6f), 3.2f, 0.6f);
        screw (g, { cx - 1.0f, cy }, 3.0f);
    };
    const float y0 = r.getY() + 7.5f, y1 = r.getBottom() - 7.5f;
    slot (r.getX() + 11.0f, y0); slot (r.getX() + 11.0f, y1);
    if (r.getWidth() >= 120.0f) { slot (r.getRight() - 11.0f, y0); slot (r.getRight() - 11.0f, y1); }

    if (! makerMark) return;
    // maker mark
    g.setFont (Fonts::semiBold (7.0f).withExtraKerningFactor (0.2f));
    g.setColour ((onLight ? Palette::engraveDark : Palette::engraveLight).withAlpha (0.55f));
    g.drawText (juce::String::fromUTF8 ("fiftyONE\xc2\xb3"), juce::Rectangle<float> (r.getX(), r.getBottom() - 26.0f, r.getWidth(), 9.0f),
                juce::Justification::centred, false);
}

void wood (juce::Graphics& g, juce::Rectangle<float> r, bool vertical)
{
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        const auto& tile = woodTile();
        // tile is drawn at 2× density; rotate for horizontal grain
        auto t = vertical ? juce::AffineTransform::scale (0.5f).translated (r.getX(), r.getY())
                          : juce::AffineTransform::scale (0.5f).rotated (-juce::MathConstants<float>::halfPi).translated (r.getX(), r.getBottom());
        g.setFillType (juce::FillType (tile, t));
        g.fillRect (r);
        // lacquer: soft highlight band along the rounded edge
        juce::ColourGradient sheen = vertical
            ? juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(), juce::Colours::black.withAlpha (0.45f), r.getRight(), r.getY(), false)
            : juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(), juce::Colours::black.withAlpha (0.45f), r.getX(), r.getBottom(), false);
        sheen.addColour (0.3, juce::Colours::white.withAlpha (0.12f));
        sheen.addColour (0.55, juce::Colours::transparentWhite);
        g.setGradientFill (sheen); g.fillRect (r);
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRect (r, 0.8f);
}

void rail (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::ColourGradient body (Palette::alu, r.getX(), r.getY(), Palette::aluDeep, r.getX(), r.getBottom(), false);
    body.addColour (0.35, Palette::aluMid);
    body.addColour (0.5, Palette::aluShade.darker (0.3f));   // threaded-strip channel
    body.addColour (0.65, Palette::aluMid);
    g.setGradientFill (body); g.fillRect (r);
    auto ch = r.withSizeKeepingCentre (r.getWidth(), r.getHeight() * 0.22f);
    g.setColour (juce::Colour (0xff1A1A19)); g.fillRect (ch);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    for (float x = r.getX(); x < r.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, ch.getY(), ch.getBottom());
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawHorizontalLine ((int) r.getBottom() - 1, r.getX(), r.getRight());
}

void well (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (Palette::bezel);
    g.fillRoundedRectangle (r, corner);
    // inner shadow at top, lit lip at bottom
    juce::ColourGradient in (juce::Colours::black.withAlpha (0.8f), r.getX(), r.getY(), juce::Colours::transparentBlack, r.getX(), r.getY() + 6.0f, false);
    g.setGradientFill (in); g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawLine (r.getX() + corner, r.getBottom() + 0.5f, r.getRight() - corner, r.getBottom() + 0.5f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawRoundedRectangle (r.expanded (0.5f), corner, 1.0f);
}

void reliefTread (juce::Graphics& g, juce::Rectangle<float> r, float alpha)
{
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.toNearestInt());
    const float sx = 14.0f, sy = 9.0f;
    int row = 0;
    for (float y = r.getY() - sy; y < r.getBottom() + sy; y += sy, ++row)
        for (float x = r.getX() - sx + (row % 2 ? sx * 0.5f : 0.0f); x < r.getRight() + sx; x += sx)
        {
            const bool tilt = (row % 2) != 0;
            juce::Path lozenge;
            lozenge.addRoundedRectangle (-4.5f, -1.2f, 9.0f, 2.4f, 1.2f);
            const auto t = juce::AffineTransform::rotation (tilt ? -0.6f : 0.6f).translated (x, y);
            juce::Path hi (lozenge), lo (lozenge);
            g.setColour (juce::Colours::black.withAlpha (alpha * 1.4f));
            g.fillPath (lo, t.translated (0.6f, 0.8f));
            g.setColour (juce::Colours::white.withAlpha (alpha * 2.2f));
            g.fillPath (hi, t);
        }
}

void screw (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (c.x - r, c.y - r + 0.7f, r * 2, r * 2);
    juce::ColourGradient head (juce::Colour (0xffE8E8E4), c.x - r * 0.6f, c.y - r * 0.6f, juce::Colour (0xff6A6A66), c.x + r, c.y + r, true);
    g.setGradientFill (head);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    // slot at a per-screw pseudo-random angle (real panels are never aligned)
    const float a = std::fmod (c.x * 12.9898f + c.y * 78.233f, juce::MathConstants<float>::pi);
    const float dx = std::cos (a) * r * 0.8f, dy = std::sin (a) * r * 0.8f;
    g.setColour (juce::Colour (0xff2A2A28));
    g.drawLine (c.x - dx, c.y - dy, c.x + dx, c.y + dy, 0.9f);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (c.x - dx + 0.4f, c.y - dy + 0.6f, c.x + dx + 0.4f, c.y + dy + 0.6f, 0.4f);
}

void placard (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, float textH)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.translated (0, 1.0f), 1.5f);
    juce::ColourGradient bg (juce::Colour (0xff1D2E31), r.getX(), r.getY(), juce::Colour (0xff0E1719), r.getX(), r.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (r, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), 1.5f, 0.7f);
    // rivets
    for (float x : { r.getX() + 5.0f, r.getRight() - 5.0f })
    {
        juce::ColourGradient rv (juce::Colour (0xffD8D6CF), x - 1.0f, r.getCentreY() - 1.0f, juce::Colour (0xff5A5853), x + 1.6f, r.getCentreY() + 1.6f, true);
        g.setGradientFill (rv);
        g.fillEllipse (x - 1.8f, r.getCentreY() - 1.8f, 3.6f, 3.6f);
    }
    g.setFont (Fonts::semiBold (textH).withExtraKerningFactor (0.18f));
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText (text, r.translated (0, -0.6f), juce::Justification::centred, false);
    g.setColour (Palette::engraveLight);
    g.drawText (text, r, juce::Justification::centred, false);
}

void engraved (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, bool onLight, float h, juce::Justification j)
{
    g.setFont (Fonts::semiBold (h).withExtraKerningFactor (0.12f));
    if (onLight)
    {
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawText (text, r.translated (0, 0.7f), j, false);
        g.setColour (Palette::engraveDark);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.drawText (text, r.translated (0, -0.6f), j, false);
        g.setColour (Palette::engraveLight);
    }
    g.drawText (text, r, j, false);
}

void zoneFrame (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    // worn painted frame: solid paint, darker rim, a little wear (alpha variation)
    juce::Path frame; frame.addRoundedRectangle (r, 4.0f);
    juce::Path inner; inner.addRoundedRectangle (r.reduced (4.0f), 2.5f);
    frame.setUsingNonZeroWinding (false); frame.addPath (inner);
    g.setColour (c.withAlpha (0.92f)); g.fillPath (frame);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (inner, juce::PathStrokeType (0.8f));
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 0.6f);
}

// --------------------------------------------------------- dot matrix ---
namespace
{
const uint8_t* glyph (juce::juce_wchar ch)
{
    static const uint8_t blank[7] {};
    struct G { char c; uint8_t r[7]; };
    static const G table[] = {
        { '0', { 0x0E,0x11,0x13,0x15,0x19,0x11,0x0E } }, { '1', { 0x04,0x0C,0x04,0x04,0x04,0x04,0x0E } },
        { '2', { 0x0E,0x11,0x01,0x02,0x04,0x08,0x1F } }, { '3', { 0x1F,0x02,0x04,0x02,0x01,0x11,0x0E } },
        { '4', { 0x02,0x06,0x0A,0x12,0x1F,0x02,0x02 } }, { '5', { 0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E } },
        { '6', { 0x06,0x08,0x10,0x1E,0x11,0x11,0x0E } }, { '7', { 0x1F,0x01,0x02,0x04,0x08,0x08,0x08 } },
        { '8', { 0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E } }, { '9', { 0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C } },
        { 'A', { 0x0E,0x11,0x11,0x11,0x1F,0x11,0x11 } }, { 'B', { 0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E } },
        { 'C', { 0x0E,0x11,0x10,0x10,0x10,0x11,0x0E } }, { 'D', { 0x1C,0x12,0x11,0x11,0x11,0x12,0x1C } },
        { 'E', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F } }, { 'F', { 0x1F,0x10,0x10,0x1E,0x10,0x10,0x10 } },
        { 'G', { 0x0E,0x11,0x10,0x17,0x11,0x11,0x0F } }, { 'H', { 0x11,0x11,0x11,0x1F,0x11,0x11,0x11 } },
        { 'I', { 0x0E,0x04,0x04,0x04,0x04,0x04,0x0E } }, { 'J', { 0x07,0x02,0x02,0x02,0x02,0x12,0x0C } },
        { 'K', { 0x11,0x12,0x14,0x18,0x14,0x12,0x11 } }, { 'L', { 0x10,0x10,0x10,0x10,0x10,0x10,0x1F } },
        { 'M', { 0x11,0x1B,0x15,0x15,0x11,0x11,0x11 } }, { 'N', { 0x11,0x11,0x19,0x15,0x13,0x11,0x11 } },
        { 'O', { 0x0E,0x11,0x11,0x11,0x11,0x11,0x0E } }, { 'P', { 0x1E,0x11,0x11,0x1E,0x10,0x10,0x10 } },
        { 'Q', { 0x0E,0x11,0x11,0x11,0x15,0x12,0x0D } }, { 'R', { 0x1E,0x11,0x11,0x1E,0x14,0x12,0x11 } },
        { 'S', { 0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E } }, { 'T', { 0x1F,0x04,0x04,0x04,0x04,0x04,0x04 } },
        { 'U', { 0x11,0x11,0x11,0x11,0x11,0x11,0x0E } }, { 'V', { 0x11,0x11,0x11,0x11,0x11,0x0A,0x04 } },
        { 'W', { 0x11,0x11,0x11,0x15,0x15,0x15,0x0A } }, { 'X', { 0x11,0x11,0x0A,0x04,0x0A,0x11,0x11 } },
        { 'Y', { 0x11,0x11,0x11,0x0A,0x04,0x04,0x04 } }, { 'Z', { 0x1F,0x01,0x02,0x04,0x08,0x10,0x1F } },
        { '.', { 0x00,0x00,0x00,0x00,0x00,0x0C,0x0C } }, { '-', { 0x00,0x00,0x00,0x1F,0x00,0x00,0x00 } },
        { '+', { 0x00,0x04,0x04,0x1F,0x04,0x04,0x00 } }, { '/', { 0x00,0x01,0x02,0x04,0x08,0x10,0x00 } },
        { ':', { 0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00 } }, { '%', { 0x18,0x19,0x02,0x04,0x08,0x13,0x03 } },
        { '#', { 0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A } }, { '(', { 0x02,0x04,0x08,0x08,0x08,0x04,0x02 } },
        { ')', { 0x08,0x04,0x02,0x02,0x02,0x04,0x08 } }, { '=', { 0x00,0x00,0x1F,0x00,0x1F,0x00,0x00 } },
        { '>', { 0x08,0x04,0x02,0x01,0x02,0x04,0x08 } }, { '<', { 0x02,0x04,0x08,0x10,0x08,0x04,0x02 } },
        { '*', { 0x00,0x04,0x15,0x0E,0x15,0x04,0x00 } }, { '\'',{ 0x0C,0x04,0x08,0x00,0x00,0x00,0x00 } },
        { '|', { 0x04,0x04,0x04,0x04,0x04,0x04,0x04 } }, { '&', { 0x0C,0x12,0x14,0x08,0x15,0x12,0x0D } }, { '_', { 0x00,0x00,0x00,0x00,0x00,0x00,0x1F } },
    };
    if (ch == 0x00B7) ch = '.';                       // middle dot
    switch (ch) { case 0x0106: case 0x0107: case 0x010C: case 0x010D: ch = 'C'; break;   // Ć ć Č č
                  case 0x0160: case 0x0161: ch = 'S'; break;                              // Š š
                  case 0x017D: case 0x017E: ch = 'Z'; break;                              // Ž ž
                  case 0x0110: case 0x0111: ch = 'D'; break;                              // Đ đ
                  default: break; }
    if (ch == 0x00B3) ch = '3';                       // superscript three
    if (ch >= 'a' && ch <= 'z') ch = ch - 'a' + 'A';
    for (const auto& gl : table) if ((juce::juce_wchar) gl.c == ch) return gl.r;
    return blank;
}
} // namespace

float matrixTextWidth (const juce::String& t, float pitch) { return (float) t.length() * 6.0f * pitch - pitch; }

void matrixText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float pitch,
                 juce::Justification j, bool unlit)
{
    const float w = matrixTextWidth (text, pitch), h = 7.0f * pitch;
    float x = r.getX();
    if (j.testFlags (juce::Justification::horizontallyCentred)) x = r.getCentreX() - w * 0.5f;
    else if (j.testFlags (juce::Justification::right)) x = r.getRight() - w;
    const float y = r.getCentreY() - h * 0.5f;
    const float d = pitch * 0.78f;

    for (int i = 0; i < text.length(); ++i)
    {
        const auto* rows = glyph (text[i]);
        const float cx = x + (float) i * 6.0f * pitch;
        for (int ry = 0; ry < 7; ++ry)
            for (int rx = 0; rx < 5; ++rx)
            {
                const bool on = (rows[ry] >> (4 - rx)) & 1;
                if (! on && ! unlit) continue;
                const float px = cx + (float) rx * pitch, py = y + (float) ry * pitch;
                if (on)
                {
                    g.setColour (Palette::phosphor.withAlpha (0.22f));
                    g.fillRect (px - d * 0.35f, py - d * 0.35f, d * 1.7f, d * 1.7f);   // phosphor bloom
                    g.setColour (Palette::phosphor);
                }
                else g.setColour (Palette::phosphorDim);
                g.fillRect (px, py, d, d);
            }
    }
}
} // namespace Draw

// ====================================================== MatrixDisplay ===
void MatrixDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::well (g, r, 3.0f);
    auto glass = r.reduced (3.0f);
    g.setColour (Palette::glass); g.fillRoundedRectangle (glass, 2.0f);
    const float lineH = 7.0f * pitch + 3.0f * pitch;
    const float total = lineH * (float) lines.size() - 3.0f * pitch;
    float y = glass.getCentreY() - total * 0.5f;
    for (auto& l : lines)
    {
        Draw::matrixText (g, l, { glass.getX() + 6.0f, y, glass.getWidth() - 12.0f, 7.0f * pitch }, pitch);
        y += lineH;
    }
    // glass reflection
    juce::ColourGradient refl (juce::Colours::white.withAlpha (0.07f), glass.getX(), glass.getY(),
                               juce::Colours::transparentWhite, glass.getX(), glass.getCentreY(), false);
    g.setGradientFill (refl); g.fillRoundedRectangle (glass, 2.0f);
}

// ========================================================= LoopMatrix ===
void LoopMatrix::setState (const std::array<float, 32>& cells, float position, int state, const juce::String& lengthText)
{
    if (cells == level && std::abs (position - pos) < 1.0e-4f && state == st && lengthText == lenText) return;
    level = cells; pos = position; st = state; lenText = lengthText;
    repaint();
}

void LoopMatrix::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::well (g, r, 3.0f);
    auto glass = r.reduced (3.0f);
    g.setColour (Palette::glass); g.fillRoundedRectangle (glass, 2.0f);
    auto grid = glass.reduced (4.0f).withTrimmedBottom (12.0f);
    const float cw = grid.getWidth() / 8.0f, ch = grid.getHeight() / 4.0f;
    const int head = juce::jlimit (0, 31, (int) (pos * 32.0f));
    const bool recording = st == 3 || st == 4;
    for (int i = 0; i < 32; ++i)
    {
        auto c = juce::Rectangle<float> (grid.getX() + cw * (float) (i % 8), grid.getY() + ch * (float) (i / 8), cw, ch).reduced (1.4f);
        const float lv = std::sqrt (juce::jlimit (0.0f, 1.0f, level[(size_t) i]));
        juce::Colour col = Palette::phosphorDim;
        if (lv > 0.01f) col = Palette::phosphorDim.interpolatedWith (Palette::phosphor, 0.35f + 0.55f * lv);
        if (st >= 2 && st <= 4 && i == head)
        {
            col = recording ? Palette::amberGlow : Palette::phosphor.brighter (0.4f);
            g.setColour (col.withAlpha (0.25f)); g.fillRoundedRectangle (c.expanded (1.6f), 2.0f);   // bloom
        }
        g.setColour (col); g.fillRoundedRectangle (c, 1.2f);
    }
    static const char* names[] { "EMPTY", "STOPPED", "PLAY", "REC", "OVERDUB", "CLEAR" };
    auto status = glass.reduced (5.0f, 2.0f).removeFromBottom (9.0f);
    Draw::matrixText (g, names[juce::jlimit (0, 5, st)], status, 0.95f, juce::Justification::centredLeft, false);
    Draw::matrixText (g, lenText, status, 0.95f, juce::Justification::right, false);
}

// ======================================================= RouteDiagram ===
void RouteDiagram::setState (const float (&links)[3][3], int activeMask, int droppedMask, const bool (&outs)[3])
{
    bool changed = activeMask != active || droppedMask != dropped;
    for (int a = 0; a < 3; ++a) { changed |= outs[a] != out[a]; for (int b = 0; b < 3; ++b) changed |= std::abs (links[a][b] - amt[a][b]) > 0.004f; }
    if (! changed) return;
    for (int a = 0; a < 3; ++a) { out[a] = outs[a]; for (int b = 0; b < 3; ++b) amt[a][b] = links[a][b]; }
    active = activeMask; dropped = droppedMask;
    repaint();
}

void RouteDiagram::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::well (g, r, 3.0f);
    auto glass = r.reduced (3.0f);
    g.setColour (Palette::glass); g.fillRoundedRectangle (glass, 2.0f);
    const juce::Colour zone[3] { Palette::zoneOlive, Palette::zoneRed, Palette::zoneCream };
    const char* tag[3] { "D", "L", "P" };
    const juce::Point<float> node[3] { { glass.getX() + glass.getWidth() * 0.2f, glass.getY() + 20.0f },
                                       { glass.getRight() - glass.getWidth() * 0.2f, glass.getY() + 20.0f },
                                       { glass.getCentreX(), glass.getY() + glass.getHeight() * 0.52f } };
    const juce::Point<float> mix { glass.getCentreX(), glass.getBottom() - 11.0f };
    const float nr = 10.0f;

    auto arrow = [&] (juce::Point<float> a, juce::Point<float> b, juce::Colour c, float thick, bool dashed, float bend)
    {
        const auto dir = (b - a) / a.getDistanceFrom (b);
        a += dir * nr; b -= dir * (nr + 2.0f);
        const juce::Point<float> normal { -dir.y, dir.x };
        const auto ctrl = (a + b) * 0.5f + normal * bend;
        juce::Path p; p.startNewSubPath (a); p.quadraticTo (ctrl, b);
        g.setColour (c);
        if (dashed) { const float d[] { 3.0f, 3.0f }; juce::Path dp; juce::PathStrokeType (thick).createDashedStroke (dp, p, d, 2); g.fillPath (dp); }
        else g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto tip = b, back = (ctrl - b) / ctrl.getDistanceFrom (b);
        juce::Path head; head.addTriangle (tip, tip + back * 6.0f + juce::Point<float> (-back.y, back.x) * 3.2f, tip + back * 6.0f - juce::Point<float> (-back.y, back.x) * 3.2f);
        g.fillPath (head);
    };

    // module → module links (curved so opposite directions stay apart)
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b)
        {
            if (a == b) continue;
            const int bit = 1 << (a * 3 + b);
            if (dropped & bit) arrow (node[a], node[b], Palette::zoneRed.brighter (0.2f), 1.2f, true, 9.0f);
            else if (active & bit)
                arrow (node[a], node[b], Palette::phosphor.withAlpha (0.35f + 0.65f * amt[a][b]), 1.0f + 2.0f * amt[a][b], false, 9.0f);
        }
    // outputs to MIX
    for (int m = 0; m < 3; ++m)
        if (out[m]) arrow (node[m], mix, Palette::amber.withAlpha (0.8f), 1.2f, false, m == 2 ? 0.0f : (m == 0 ? -6.0f : 6.0f));
    g.setColour (Palette::amber.withAlpha (0.9f));
    g.fillRoundedRectangle (juce::Rectangle<float> (26.0f, 11.0f).withCentre (mix), 3.0f);
    Draw::matrixText (g, "MIX", juce::Rectangle<float> (26.0f, 11.0f).withCentre (mix).reduced (3.0f, 0.0f), 0.9f, juce::Justification::centred, false);

    for (int m = 0; m < 3; ++m)
    {
        g.setColour (zone[m]); g.fillEllipse (juce::Rectangle<float> (nr * 2, nr * 2).withCentre (node[m]));
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (juce::Rectangle<float> (nr * 2, nr * 2).withCentre (node[m]), 1.0f);
        g.setFont (Fonts::extraBold (12.0f)); g.setColour (Palette::gaugeInk);
        g.drawText (tag[m], juce::Rectangle<float> (nr * 2, nr * 2).withCentre (node[m]), juce::Justification::centred, false);
    }
}

// ======================================================== AnalogMeter ===
void AnalogMeter::setLevel (float lin)
{
    const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
    const float target = juce::jlimit (0.0f, 1.0f, (db + 40.0f) / 43.0f);   // −40 … +3 dB
    needle += (target - needle) * (target > needle ? 0.45f : 0.12f);         // VU-like ballistics
    repaint();
}

void AnalogMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // black bezel with moulded lip
    g.setColour (Palette::bezel); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 0.8f);
    auto face = r.reduced (5.0f, 4.0f).withTrimmedBottom (r.getHeight() * 0.18f);
    juce::ColourGradient fg (Palette::gaugeFace.brighter (0.05f), face.getX(), face.getY(), Palette::gaugeFace.darker (0.12f), face.getX(), face.getBottom(), false);
    g.setGradientFill (fg); g.fillRoundedRectangle (face, 2.5f);

    const juce::Point<float> pivot { face.getCentreX(), face.getBottom() + face.getHeight() * 0.55f };
    const float radius = face.getHeight() * 1.18f;
    const float a0 = -0.78f, a1 = 0.78f;
    // scale arc + red zone
    juce::Path arc; arc.addCentredArc (pivot.x, pivot.y, radius * 0.86f, radius * 0.86f, 0, a0, a1, true);
    g.setColour (Palette::gaugeInk); g.strokePath (arc, juce::PathStrokeType (1.1f));
    juce::Path red; red.addCentredArc (pivot.x, pivot.y, radius * 0.83f, radius * 0.83f, 0, a0 + (a1 - a0) * 0.86f, a1, true);
    g.setColour (Palette::zoneRed); g.strokePath (red, juce::PathStrokeType (2.6f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const float l = i % 5 == 0 ? 0.13f : 0.07f;
        const auto p1 = pivot.getPointOnCircumference (radius * 0.86f, a), p2 = pivot.getPointOnCircumference (radius * (0.86f + l), a);
        g.setColour (Palette::gaugeInk); g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.1f : 0.7f);
    }
    g.setColour (Palette::gaugeInk.withAlpha (0.8f));
    g.setFont (Fonts::medium (6.0f).withExtraKerningFactor (0.1f));
    g.drawText (label, face.withTrimmedTop (face.getHeight() * 0.52f), juce::Justification::centredTop, false);

    // needle with shadow
    const float a = a0 + (a1 - a0) * needle;
    const auto tip = pivot.getPointOnCircumference (radius * 0.97f, a);
    const auto base = pivot.getPointOnCircumference (radius * 0.38f, a);
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (face.toNearestInt());
        g.setColour (juce::Colours::black.withAlpha (0.2f)); g.drawLine ({ base.translated (1.2f, 1.5f), tip.translated (1.2f, 1.5f) }, 1.2f);
        g.setColour (Palette::gaugeInk); g.drawLine ({ base, tip }, 1.1f);
    }
    // pivot cover (black moulding, photo 1)
    auto cover = juce::Rectangle<float> (face.getCentreX() - 9.0f, face.getBottom() - 1.0f, 18.0f, r.getBottom() - face.getBottom() - 3.0f);
    g.setColour (juce::Colour (0xff111111)); g.fillRoundedRectangle (cover, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (cover, 2.0f, 0.6f);
    // glass glare
    juce::ColourGradient gl (juce::Colours::white.withAlpha (0.16f), face.getX(), face.getY(), juce::Colours::transparentWhite, face.getX() + face.getWidth() * 0.4f, face.getBottom(), false);
    g.setGradientFill (gl); g.fillRoundedRectangle (face, 2.5f);
}

// ========================================================== CapButton ===
void CapButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float d = juce::jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (r.getWidth(), d);
    // coloured bezel ring (cockpit buttons)
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (c.translated (0, 1.0f), d * 0.5f);
    juce::ColourGradient ring (ringColour.brighter (0.25f), c.getX(), c.getY(), ringColour.darker (0.6f), c.getX(), c.getBottom(), false);
    g.setGradientFill (ring); g.fillRoundedRectangle (c, d * 0.5f);
    // black rubber cap
    auto cap = c.reduced (2.2f).translated (0, down ? 0.8f : 0.0f);
    juce::ColourGradient cg (juce::Colour (over ? 0xff3A3A3A : 0xff2C2C2C), cap.getX(), cap.getY(), juce::Colour (0xff050505), cap.getX(), cap.getBottom(), false);
    g.setGradientFill (cg); g.fillRoundedRectangle (cap, cap.getHeight() * 0.5f);
    g.setColour (juce::Colours::white.withAlpha (0.15f)); g.drawRoundedRectangle (cap.reduced (0.5f), cap.getHeight() * 0.5f, 0.6f);
    g.setFont (Fonts::extraBold (juce::jmin (11.0f, cap.getHeight() * 0.72f)).withExtraKerningFactor (0.06f));
    g.setColour (juce::Colour (0xffF2F0EA).withAlpha (down ? 0.6f : 0.95f));
    g.drawText (getButtonText(), cap, juce::Justification::centred, false);
}

// ======================================================== RibbonSlider ===
RibbonSlider::RibbonSlider (bool vertical) : juce::Slider (vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal, juce::Slider::NoTextBox)
{
    setSliderSnapsToMousePosition (true);
    setVelocityBasedMode (false);
}

void RibbonSlider::mouseUp (const juce::MouseEvent& e)
{
    juce::Slider::mouseUp (e);
    if (springBack) setValue (getDoubleClickReturnValue(), juce::sendNotificationSync);
}

void RibbonSlider::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const bool vert = isVertical();
    Draw::well (g, r, 3.0f);
    auto strip = vert ? r.reduced (6.0f, 5.0f) : r.reduced (5.0f, 6.0f);
    // conductive ribbon: dark ribbed rubber
    g.setColour (juce::Colour (0xff141414)); g.fillRoundedRectangle (strip, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    if (vert) for (float y = strip.getY() + 3.0f; y < strip.getBottom(); y += 4.0f) g.drawHorizontalLine ((int) y, strip.getX() + 1, strip.getRight() - 1);
    else      for (float x = strip.getX() + 3.0f; x < strip.getRight(); x += 4.0f) g.drawVerticalLine ((int) x, strip.getY() + 1, strip.getBottom() - 1);

    const float len = vert ? strip.getHeight() : strip.getWidth();
    auto along = [&] (float t) { return vert ? strip.getBottom() - len * t : strip.getX() + len * t; };
    // scale ticks with centre detent
    for (int i = 0; i <= 24; ++i)
    {
        const float p = along ((float) i / 24.0f), l = i % 6 == 0 ? 4.0f : 2.5f;
        g.setColour (Palette::engraveLight.withAlpha (i == 12 ? 0.7f : (i % 6 == 0 ? 0.4f : 0.18f)));
        if (vert) g.drawLine (strip.getRight() + 1.0f, p, strip.getRight() + l, p, 0.6f);
        else      g.drawLine (p, strip.getBottom() + 1.0f, p, strip.getBottom() + l, 0.6f);
    }
    // finger position: amber glow
    const float pos = along ((float) valueToProportionOfLength (getValue())), mid = along (0.5f);
    const float a = juce::jmin (pos, mid), b = juce::jmax (pos, mid);
    g.setColour (Palette::amber.withAlpha (0.10f));
    if (vert) g.fillRect (strip.getX() + 2, a, strip.getWidth() - 4, b - a); else g.fillRect (a, strip.getY() + 2, b - a, strip.getHeight() - 4);
    g.setColour (Palette::amberGlow.withAlpha (0.25f));
    if (vert) g.fillRect (strip.getX(), pos - 3.5f, strip.getWidth(), 7.0f); else g.fillRect (pos - 3.5f, strip.getY(), 7.0f, strip.getHeight());
    g.setColour (Palette::amberGlow);
    if (vert) g.fillRect (strip.getX(), pos - 1.0f, strip.getWidth(), 2.0f); else g.fillRect (pos - 1.0f, strip.getY(), 2.0f, strip.getHeight());
}
} // namespace bby::ui
