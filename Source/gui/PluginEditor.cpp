// BABYAGA — PluginEditor.cpp
#include "PluginEditor.h"

using namespace bby::ui;

// ================================================================ Content
namespace
{
constexpr float kCaseSide = 14.0f, kHp = (1100.0f - 2.0f * kCaseSide) / 84.0f;   // 84 HP per row
constexpr int kRowH = 360, kRow1Y = 8, kRow2Y = 392;
}

BabyagaContent::BabyagaContent (UiContext& c)
    : system (c), texture (c), hybrid (c), ejchMaster (c), zedMaster (c), perform (c), fxPanel (c)
{
    addAndMakeVisible (system);
    for (int i = 0; i < 6; ++i) { em[(size_t) i] = std::make_unique<EmModuleTile> (c, i); addAndMakeVisible (*em[(size_t) i]); }
    addAndMakeVisible (texture); addAndMakeVisible (hybrid); addAndMakeVisible (ejchMaster);
    for (int i = 0; i < 3; ++i) { zed[(size_t) i] = std::make_unique<ZedModulePanel> (c, i); addAndMakeVisible (*zed[(size_t) i]); }
    addAndMakeVisible (zedMaster); addAndMakeVisible (perform);
    addChildComponent (fxPanel);                                   // hidden until FX is pressed
    system.onFx = [this] { fxPanel.setVisible (true); fxPanel.toFront (true); };
    fxPanel.onClose = [this] { fxPanel.setVisible (false); };
    setSize (BabyagaEditor::kW, BabyagaEditor::kH);
}

void BabyagaContent::rack (std::initializer_list<Panel*> modules, int y)
{
    float x = kCaseSide;
    for (auto* m : modules)
    {
        const float w = kHp * (float) m->widthHp();
        m->setBounds (juce::Rectangle<float> (x, (float) y, w - 1.0f, (float) kRowH).toNearestInt());   // 1 px seam between panels
        x += w;
    }
}

void BabyagaContent::resized()
{
    // Row 1 · ENGINE ONE · EJCH            12 + 6×7 + 10 + 10 + 10 = 84 HP
    rack ({ &system, em[0].get(), em[1].get(), em[2].get(), em[3].get(), em[4].get(), em[5].get(), &texture, &hybrid, &ejchMaster }, kRow1Y);
    // Row 2 · ENGINE TWO · ZED + perform   20 + 20 + 20 + 12 + 12 = 84 HP
    rack ({ zed[0].get(), zed[1].get(), zed[2].get(), &zedMaster, &perform }, kRow2Y);
    fxPanel.setBounds (getLocalBounds());
}

void BabyagaContent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // powder-coated case shell
    juce::ColourGradient shell (Palette::graphite.brighter (0.15f), 0, 0, Palette::bezel, 0, b.getBottom(), false);
    g.setGradientFill (shell); g.fillRect (b);
    // brushed side cheeks with tread relief and corner screws
    for (auto side : { juce::Rectangle<float> (0, 0, kCaseSide, b.getHeight()), juce::Rectangle<float> (b.getRight() - kCaseSide, 0, kCaseSide, b.getHeight()) })
    {
        Draw::plate (g, side, Material::Aluminium, false, 0.0f);
        Draw::reliefTread (g, side, 0.09f);
        Draw::screw (g, { side.getCentreX(), 20 }, 3.4f);
        Draw::screw (g, { side.getCentreX(), b.getBottom() - 20 }, 3.4f);
        Draw::screw (g, { side.getCentreX(), (float) kRow2Y - 12 }, 3.4f);
    }
    // rails: the panels cover them; the pair between the rows stays visible
    const float x0 = kCaseSide, x1 = b.getRight() - kCaseSide;
    Draw::rail (g, { x0, (float) kRow1Y + kRowH, x1 - x0, 12.0f });
    Draw::rail (g, { x0, (float) kRow2Y - 12, x1 - x0, 12.0f });
    Draw::rail (g, { x0, 0, x1 - x0, (float) kRow1Y });
    Draw::rail (g, { x0, (float) kRow2Y + kRowH, x1 - x0, b.getBottom() - (float) (kRow2Y + kRowH) });
}

// ================================================================= Editor
BabyagaEditor::BabyagaEditor (BabyagaProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p),
      ctx { p, p.apvts, nullptr },
      content (ctx)
{
    ctx.onTouch = [this] (const juce::String& n, const juce::String& v) { content.system.showParameter (n, v); };
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    const float saved = (float) proc.apvts.state.getProperty ("uiScale", 1.0);
    content.system.onScale = [this] (float s) { applyScale (s); };
    content.system.scale.setSelectedId (juce::jlimit (1, 5, (int) std::lround ((saved - 0.25f) / 0.25f)), juce::dontSendNotification);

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
