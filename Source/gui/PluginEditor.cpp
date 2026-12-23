// BABYAGA — PluginEditor.cpp
#include "PluginEditor.h"

using namespace bby::ui;

// ================================================================ Content
namespace
{
constexpr float kCaseSide = 22.0f, kHp = (1100.0f - 2.0f * kCaseSide) / 84.0f;   // 84 HP per row
constexpr int kRowH = 360, kRow1Y = 8, kRow2Y = 392;
}

BabyagaContent::BabyagaContent (UiContext& c)
    : system (c), texture (c), hybrid (c), ejchMaster (c), zedMaster (c), perform (c), fxPanel (c),
      presetWindow (c), patchWindow (c), mpeWindow (c), splitWindow (c), lockWindow (c), ctx (c)
{
    addAndMakeVisible (system);
    for (int i = 0; i < 6; ++i) { em[(size_t) i] = std::make_unique<EmModuleTile> (c, i); addAndMakeVisible (*em[(size_t) i]); }
    addAndMakeVisible (texture); addAndMakeVisible (hybrid); addAndMakeVisible (ejchMaster);
    for (int i = 0; i < 3; ++i) { zed[(size_t) i] = std::make_unique<ZedModulePanel> (c, i); addAndMakeVisible (*zed[(size_t) i]); }
    addAndMakeVisible (zedMaster); addAndMakeVisible (perform);
    for (auto* o : overlays()) addChildComponent (o);              // hidden until opened from SYSTEM
    system.onFx = [this] { showOverlay (fxPanel); };
    fxPanel.onClose = [this] { fxPanel.setVisible (false); };
    for (auto* w : std::initializer_list<OverlayWindow*> { &presetWindow, &patchWindow, &mpeWindow, &splitWindow, &lockWindow })
        w->onClose = [w] { w->setVisible (false); };
    system.onWindow = [this] (int i)
    {
        juce::Component* w[] { &presetWindow, &patchWindow, &mpeWindow, &splitWindow, &lockWindow };
        if (i == 0) presetWindow.showBank (bby::presets::Global);
        showOverlay (*w[juce::jlimit (0, 4, i)]);
    };
    for (auto& z : zed) z->onBrowse = [this] (int bank) { presetWindow.showBank (bank); showOverlay (presetWindow); };
    addMouseListener (this, true);                                 // MIDI learn on right-click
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
    for (auto* o : overlays()) o->setBounds (getLocalBounds());
}

void BabyagaContent::showOverlay (juce::Component& w)
{
    for (auto* o : overlays()) if (o != &w) o->setVisible (false);
    w.setVisible (true); w.toFront (true);
}

void BabyagaContent::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    auto* c = e.eventComponent;
    while (c != nullptr && c != this && ! c->getProperties().contains ("paramId")) c = c->getParentComponent();
    if (c == nullptr || c == this) return;
    const juce::String id = c->getProperties()["paramId"].toString();
    auto* p = ctx.apvts.getParameter (id);
    if (p == nullptr) return;
    auto& proc = ctx.proc;
    juce::PopupMenu m;
    m.addSectionHeader (p->getName (40).toUpperCase());
    const auto learned = proc.learnedText (id);
    if (proc.isLearning (id)) m.addItem (2, "CANCEL MIDI LEARN");
    else m.addItem (1, "MIDI LEARN  (MOVE A CONTROLLER KNOB / SLIDER)");
    if (learned.isNotEmpty()) m.addItem (3, "FORGET " + learned);
    m.addItem (4, "RESET TO DEFAULT");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (c), [this, id, p, &proc] (int r)
    {
        if (r == 1) { proc.beginLearn (id); if (ctx.onTouch) ctx.onTouch ("MIDI LEARN", "MOVE A CC NOW"); }
        else if (r == 2) proc.cancelLearn();
        else if (r == 3) proc.forgetLearn (id);
        else if (r == 4) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    });
}

void BabyagaContent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    // powder-coated case shell
    juce::ColourGradient shell (Palette::graphite.brighter (0.15f), 0, 0, Palette::bezel, 0, b.getBottom(), false);
    g.setGradientFill (shell); g.fillRect (b);
    // rails between the rows (the panels cover the others)
    const float x0 = kCaseSide, x1 = b.getRight() - kCaseSide;
    Draw::rail (g, { x0, (float) kRow1Y + kRowH, x1 - x0, 12.0f });
    Draw::rail (g, { x0, (float) kRow2Y - 12, x1 - x0, 12.0f });
    // walnut case frame: top and bottom edges, then the side cheeks over them (mitred look)
    Draw::wood (g, { 0, 0, b.getWidth(), (float) kRow1Y }, false);
    Draw::wood (g, { 0, (float) (kRow2Y + kRowH), b.getWidth(), b.getBottom() - (float) (kRow2Y + kRowH) }, false);
    for (auto side : { juce::Rectangle<float> (0, 0, kCaseSide, b.getHeight()), juce::Rectangle<float> (b.getRight() - kCaseSide, 0, kCaseSide, b.getHeight()) })
        Draw::wood (g, side, true);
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
