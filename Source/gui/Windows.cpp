// BABYAGA — Windows.cpp
#include "Windows.h"

namespace bby::ui
{
namespace
{
constexpr float kSide = 22.0f, kHpW = (1100.0f - 2.0f * kSide) / 84.0f;
constexpr int kRackY = 214, kRackH = 360;

juce::ToggleButton* capToggle (juce::Component& parent, juce::OwnedArray<juce::ToggleButton>& owner, const juce::String& text)
{
    auto* b = owner.add (new juce::ToggleButton (text));
    b->getProperties().set ("style", "cap");
    parent.addAndMakeVisible (b);
    return b;
}

juce::RangedAudioParameter* param (UiContext& c, const juce::String& id) { return c.apvts.getParameter (id); }
} // namespace

// ================================================================ OverlayWindow
OverlayWindow::OverlayWindow (const juce::String& t, const juce::String& s) : title (t), subtitle (s)
{
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void OverlayWindow::setModules (std::initializer_list<std::pair<Panel*, int>> m)
{
    modules.assign (m.begin(), m.end());
    for (auto& [p, w] : modules) addAndMakeVisible (p);
}

void OverlayWindow::resized()
{
    rackArea = { 0, kRackY - 40, 1100, kRackH + 56 };
    float x = kSide;
    for (auto& [m, w] : modules)
    {
        m->setBounds (juce::Rectangle<float> (x, (float) kRackY, kHpW * (float) w - 1.0f, (float) kRackH).toNearestInt());
        x += kHpW * (float) w;
    }
    close.setBounds (1100 - 22 - 96, kRackY - 32, 96, 24);
}

void OverlayWindow::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto r = rackArea.toFloat();
    juce::ColourGradient shell (Palette::graphite.brighter (0.15f), 0, r.getY(), Palette::bezel, 0, r.getBottom(), false);
    g.setGradientFill (shell); g.fillRect (r);
    Draw::rail (g, { 22, r.getY() + 30, 1056, 10 });
    Draw::rail (g, { 22, r.getBottom() - 16, 1056, 12 });
    for (auto sx : { 0.0f, 1078.0f }) Draw::wood (g, { sx, r.getY(), 22, r.getHeight() }, true);
    Draw::placard (g, { 26, r.getY() + 6, 260, 20 }, title, 12.5f);
    Draw::engraved (g, subtitle, { 296, r.getY() + 6, 600, 20 }, false, 7.6f, juce::Justification::centredLeft);
}

void OverlayWindow::mouseDown (const juce::MouseEvent& e)
{
    if (! rackArea.contains (e.getPosition()) && onClose) onClose();
}

// ===================================================================== PATCH
PatchGrid::PatchGrid (UiContext& c) : ctx (c)
{
    const char* src[] { "em1", "em2", "em3", "em4", "em5", "em6", "tex", "hyb", "dur", "lov", "pro", "loop" };
    const char* zd[] { "dur", "lov", "pro" };
    for (int r = 0; r < kRows; ++r)
        for (int col = 0; col < kCols; ++col)
        {
            auto& cell = cells[r][col];
            juce::String id; Kind k = Kind::Float;
            if (col < 5)
            {
                const int j = col + 1;
                if (r < 6 && r < j) id = "rm_" + juce::String (r + 1) + juce::String (j + 1); else k = Kind::Invalid;
            }
            else if (col < 8)
            {
                const int m = col - 5;
                if (r >= 8 && r <= 10) { if (r - 8 == m) k = Kind::Invalid; else id = "zr_" + juce::String (r - 7) + juce::String (m + 1); }
                else id = juce::String ("pm_") + src[r] + "_" + zd[m];
            }
            else if (col == 8) id = juce::String ("pm_") + src[r] + "_fld";
            else if (col == 9)
            {
                if (r < 8) { k = Kind::LoopSource; cell.loopChoice = r < 6 ? 4 + r : (r == 6 ? 2 : 3); id = "loop_src"; }
                else if (r < 11) id = juce::String ("pm_") + src[r] + "_lp";
                else k = Kind::Invalid;
            }
            else
            {
                if (r >= 8 && r <= 10) { k = Kind::Bool; id = "zr_out" + juce::String (r - 7); }
                else id = juce::String ("pm_") + src[r] + "_out";
            }
            cell.kind = k;
            cell.p = k == Kind::Invalid ? nullptr : param (ctx, id);
            if (cell.p == nullptr) cell.kind = Kind::Invalid;
        }
    startTimerHz (20);
}

juce::Rectangle<float> PatchGrid::cellRect (int r, int c) const
{
    const float cw = ((float) getWidth() - kLabelW) / (float) kCols, rh = ((float) getHeight() - kHeadH) / (float) kRows;
    return { kLabelW + cw * (float) c + 1.5f, kHeadH + rh * (float) r + 1.5f, cw - 3.0f, rh - 3.0f };
}

juce::Point<int> PatchGrid::cellAt (juce::Point<float> p) const
{
    const float cw = ((float) getWidth() - kLabelW) / (float) kCols, rh = ((float) getHeight() - kHeadH) / (float) kRows;
    if (p.x < kLabelW || p.y < kHeadH) return { -1, -1 };
    const int c = (int) ((p.x - kLabelW) / cw), r = (int) ((p.y - kHeadH) / rh);
    return r >= 0 && r < kRows && c >= 0 && c < kCols ? juce::Point<int> { c, r } : juce::Point<int> { -1, -1 };
}

float PatchGrid::valueOf (int r, int c) const
{
    const auto& cell = cells[r][c];
    switch (cell.kind)
    {
        case Kind::Invalid: return 0.0f;
        case Kind::LoopSource:
        {
            const int choice = (int) std::lround (ctx.apvts.getRawParameterValue ("loop_src")->load());
            const uint8_t mask = arpTargetMask (choice);
            return (mask & (1u << r)) ? 1.0f : 0.0f;
        }
        default: return cell.p->getValue();
    }
}

void PatchGrid::setValue (int r, int c, float v)
{
    auto& cell = cells[r][c];
    if (cell.kind == Kind::Invalid || cell.p == nullptr) return;
    if (cell.kind == Kind::LoopSource)
    {
        const int cur = (int) std::lround (ctx.apvts.getRawParameterValue ("loop_src")->load());
        const int choice = cur == cell.loopChoice ? 0 : cell.loopChoice;   // solo this source, again → ALL SOURCES
        cell.p->beginChangeGesture(); cell.p->setValueNotifyingHost (cell.p->convertTo0to1 ((float) choice)); cell.p->endChangeGesture();
        return;
    }
    cell.p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, v));
}

void PatchGrid::mouseDown (const juce::MouseEvent& e)
{
    pressed = cellAt (e.position);
    dragged = false;
    if (pressed.x < 0) return;
    dragStart = valueOf (pressed.y, pressed.x);
    if (auto* p = cells[pressed.y][pressed.x].p; p != nullptr && cells[pressed.y][pressed.x].kind == Kind::Float) p->beginChangeGesture();
}

void PatchGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed.x < 0 || cells[pressed.y][pressed.x].kind != Kind::Float) return;
    if (std::abs (e.getDistanceFromDragStartY()) > 2) dragged = true;
    if (dragged) setValue (pressed.y, pressed.x, dragStart - (float) e.getDistanceFromDragStartY() / 120.0f);
}

void PatchGrid::mouseUp (const juce::MouseEvent&)
{
    if (pressed.x < 0) return;
    auto& cell = cells[pressed.y][pressed.x];
    if (! dragged)
    {
        if (cell.kind == Kind::Float) setValue (pressed.y, pressed.x, valueOf (pressed.y, pressed.x) > 0.001f ? 0.0f : 1.0f);
        else if (cell.kind == Kind::Bool) { cell.p->beginChangeGesture(); cell.p->setValueNotifyingHost (valueOf (pressed.y, pressed.x) > 0.5f ? 0.0f : 1.0f); cell.p->endChangeGesture(); }
        else if (cell.kind == Kind::LoopSource) setValue (pressed.y, pressed.x, 1.0f);
    }
    if (cell.kind == Kind::Float && cell.p != nullptr) cell.p->endChangeGesture();
    pressed = { -1, -1 };
    repaint();
}

void PatchGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto c = cellAt (e.position);
    if (c.x >= 0 && cells[c.y][c.x].kind == Kind::Float)
    { auto* p = cells[c.y][c.x].p; p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
}

void PatchGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto c = cellAt (e.position);
    if (c.x < 0 || cells[c.y][c.x].kind != Kind::Float) return;
    auto* p = cells[c.y][c.x].p;
    p->beginChangeGesture(); p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + w.deltaY * 0.25f)); p->endChangeGesture();
}

void PatchGrid::mouseMove (const juce::MouseEvent& e) { hover = cellAt (e.position); repaint(); }

juce::String PatchGrid::hoverText() const
{
    static const char* rowN[] { "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6", "TEXTURE", "HYBRID", "DURMITOR", "LOVCEN", "PROKLETIJE", "LOOPER" };
    static const char* colN[] { "RING EM 2", "RING EM 3", "RING EM 4", "RING EM 5", "RING EM 6", "DURMITOR IN", "LOVCEN IN", "PROKLETIJE IN", "FIELD", "LOOPER IN", "OUTPUT" };
    if (hover.x < 0) return "DRAG: AMOUNT  CLICK: ON/OFF  DBL: DEFAULT";
    const auto& cell = cells[hover.y][hover.x];
    juce::String s = juce::String (rowN[hover.y]) + " > " + colN[hover.x];
    switch (cell.kind)
    {
        case Kind::Invalid:    return s + "  N/A";
        case Kind::Bool:       return s + (valueOf (hover.y, hover.x) > 0.5f ? "  ON" : "  OFF");
        case Kind::LoopSource: return s + (valueOf (hover.y, hover.x) > 0.5f ? "  REC" : "  --");
        default:               return s + "  " + juce::String ((int) std::lround (valueOf (hover.y, hover.x) * 100.0f)) + "%";
    }
}

void PatchGrid::paint (juce::Graphics& g)
{
    Draw::well (g, getLocalBounds().toFloat(), 3.0f);
    static const char* rowN[] { "EM 1", "EM 2", "EM 3", "EM 4", "EM 5", "EM 6", "TEX", "HYB", "DUR", "LOV", "PRO", "LOOP" };
    static const char* colN[] { "EM2", "EM3", "EM4", "EM5", "EM6", "DUR", "LOV", "PRO", "FIELD", "LOOP", "OUT" };
    const float cw = ((float) getWidth() - kLabelW) / (float) kCols;
    // column group headers
    struct Grp { int a, b; const char* t; juce::Colour c; };
    const Grp groups[] { { 0, 4, "RING MOD", Palette::copper }, { 5, 7, "ZED INPUT", Palette::zoneOlive },
                         { 8, 8, "FIELD", Palette::amber }, { 9, 9, "LOOPER", Palette::amber }, { 10, 10, "OUTPUT", Palette::phosphor } };
    for (const auto& gr : groups)
    {
        const auto r = juce::Rectangle<float> (kLabelW + cw * (float) gr.a + 2, 2, cw * (float) (gr.b - gr.a + 1) - 4, 11);
        g.setColour (gr.c.withAlpha (0.25f)); g.fillRect (r);
        Draw::matrixText (g, gr.t, r.reduced (2, 1), 1.0f, juce::Justification::centred, false);
    }
    for (int c = 0; c < kCols; ++c)
        Draw::matrixText (g, colN[c], { kLabelW + cw * (float) c, 15, cw, 12 }, 1.0f, juce::Justification::centred, false);
    const int dropped = ctx.proc.zed().droppedLinks.load();
    for (int r = 0; r < kRows; ++r)
    {
        const auto lr = cellRect (r, 0).withX (4).withWidth (kLabelW - 8);
        Draw::matrixText (g, rowN[r], lr, 1.0f, juce::Justification::centredLeft, false);
        if (r == 6 || r == 8 || r == 11)
        {
            g.setColour (Palette::phosphor.withAlpha (0.18f));
            g.drawHorizontalLine ((int) cellRect (r, 0).getY() - 2, 4.0f, (float) getWidth() - 4.0f);
        }
        for (int c = 0; c < kCols; ++c)
        {
            const auto rc = cellRect (r, c);
            const auto& cell = cells[r][c];
            if (cell.kind == Kind::Invalid)
            {
                g.setColour (juce::Colours::white.withAlpha (0.03f)); g.fillRect (rc);
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                for (float x = rc.getX() - rc.getHeight(); x < rc.getRight(); x += 5.0f)
                    g.drawLine (juce::jmax (rc.getX(), x), x < rc.getX() ? rc.getY() + (rc.getX() - x) : rc.getY(),
                                juce::jmin (rc.getRight(), x + rc.getHeight()), x + rc.getHeight() > rc.getRight() ? rc.getBottom() - (x + rc.getHeight() - rc.getRight()) : rc.getBottom(), 0.6f);
                continue;
            }
            const float v = valueOf (r, c);
            g.setColour (Palette::phosphorDim.withAlpha (0.55f)); g.fillRect (rc);
            if (cell.kind == Kind::Float)
            {
                if (v > 0.001f)
                {
                    g.setColour (Palette::amber.withAlpha (0.25f + 0.6f * v));
                    g.fillRect (rc.withWidth (juce::jmax (2.0f, rc.getWidth() * v)));
                    Draw::matrixText (g, juce::String ((int) std::lround (v * 100.0f)), rc.reduced (3, 2), 1.0f, juce::Justification::centredRight, false);
                }
            }
            else
            {
                const auto lamp = juce::Rectangle<float> (7, 7).withCentre (rc.getCentre());
                g.setColour (v > 0.5f ? Palette::amberGlow : Palette::amberDim);
                g.fillEllipse (lamp);
                if (v > 0.5f) { g.setColour (Palette::amber.withAlpha (0.3f)); g.fillEllipse (lamp.expanded (3)); }
            }
            // ZED links dropped by the cycle breaker
            if (r >= 8 && r <= 10 && c >= 5 && c <= 7 && (dropped & (1 << ((r - 8) * 3 + (c - 5)))))
            { g.setColour (juce::Colours::red.withAlpha (0.8f)); g.drawRect (rc, 1.2f); }
            if (hover == juce::Point<int> { c, r }) { g.setColour (Palette::phosphor.withAlpha (0.6f)); g.drawRect (rc, 1.0f); }
        }
    }
}

PatchMatrixModule::PatchMatrixModule (UiContext& c) : Panel (c, Material::Aluminium, true, 60), grid (c)
{
    addAndMakeVisible (grid);
    addAndMakeVisible (status);
    status.setDotPitch (1.0f);
    startTimerHz (15);
}

void PatchMatrixModule::resized()
{
    grid.setBounds (12, 38, getWidth() - 24, 286);
    status.setBounds (12, 328, getWidth() - 24, 14);
}

void PatchMatrixModule::timerCallback() { status.setLines ({ grid.hoverText() }); }

void PatchMatrixModule::paintDecor (juce::Graphics& g)
{
    title (g, "PATCH MATRIX");
    Draw::engraved (g, "SOURCES (ROWS) > DESTINATIONS (COLUMNS)  ·  RED FRAME = LINK DROPPED TO BREAK A FEEDBACK LOOP",
                    { 12, 28, (float) getWidth() - 24, 9 }, true, 6.8f);
}

FieldModule::FieldModule (UiContext& c) : Panel (c, Material::Aluminium, true, 24)
{
    type = &combo ("fld_type");
    freq = &knob ("fld_freq", "FREQUENCY");
    res  = &knob ("fld_res", "RESONANCE");
    lvl  = &knob ("fld_lvl", "LEVEL");
}

void FieldModule::resized()
{
    type->setBounds (16, 46, getWidth() - 32, 20);
    place (*freq, col (0, 2), 112, 50); place (*res, col (1, 2), 112, 50);
    place (*lvl, cx(), 182, 46);
}

void FieldModule::paintDecor (juce::Graphics& g)
{
    title (g, "FIELD");
    Draw::engraved (g, "ELECTROMAGNETIC FIELD RESONATOR", { 8, 30, (float) getWidth() - 16, 10 }, true, 7.0f);
    divider (g, 222, "SIGNAL FLOW");
    const char* lines[] { "EM 1-6 · TEXTURE · HYBRID · ZED · LOOPER", "> ZED FILTER INPUTS", "> FIELD RESONATOR (TO EJCH BUS)", "> LOOPER INPUT · OUTPUT",
                          "ROUTED INPUTS NEVER RE-ENTER THE", "MATRIX: NO AUDIO FEEDBACK LOOPS.", "INPUTS ARE SOFT-LIMITED." };
    float y = 238;
    for (auto* l : lines) { Draw::engraved (g, l, { 8, y, (float) getWidth() - 16, 10 }, true, 6.8f); y += 12; }
}

PatchWindow::PatchWindow (UiContext& c)
    : OverlayWindow ("GLOBAL PATCH MATRIX", "ROUTE ANY SOURCE TO ANY COMPATIBLE DESTINATION  ·  SERIAL + PARALLEL  ·  CYCLE-SAFE"),
      matrix (c), field (c)
{
    setModules ({ { &matrix, 60 }, { &field, 24 } });
}

// ======================================================================= MPE
MpeZoneModule::MpeZoneModule (UiContext& c) : Panel (c, Material::Aluminium, true, 24)
{
    on      = &toggle ("mpe_on", "MPE", "bat");
    zone    = &combo ("mpe_zone");
    members = &combo ("mpe_members");
    pbr     = &knob ("mpe_pbr", "NOTE BEND");
    smooth  = &knob ("mpe_smooth", "SMOOTHING");
    zone->onChange = [this] { repaint(); };
    members->onChange = [this] { repaint(); };
    on->onStateChange = [this] { repaint(); };
}

void MpeZoneModule::resized()
{
    place (*on, 40, 70, 30);
    zone->setBounds (86, 52, getWidth() - 100, 18);
    members->setBounds (86, 88, getWidth() - 100, 18);
    place (*pbr, col (0, 2), 160, 46); place (*smooth, col (1, 2), 160, 46);
}

void MpeZoneModule::paintDecor (juce::Graphics& g)
{
    title (g, "MPE ZONE");
    Draw::engraved (g, "ZONE", { 86, 42, 80, 9 }, true, 7.0f, juce::Justification::centredLeft);
    Draw::engraved (g, "MEMBER CHANNELS", { 86, 78, 120, 9 }, true, 7.0f, juce::Justification::centredLeft);
    // channel map: master (M) and member channels of the configured zone
    const bool upper = ctx.apvts.getRawParameterValue ("mpe_zone")->load() > 0.5f;
    const int members = (int) std::lround (ctx.apvts.getRawParameterValue ("mpe_members")->load()) + 1;
    const bool on = ctx.apvts.getRawParameterValue ("mpe_on")->load() > 0.5f;
    divider (g, 206, "MIDI CHANNELS");
    const float x0 = 12, w = ((float) getWidth() - 24) / 16.0f;
    for (int ch = 1; ch <= 16; ++ch)
    {
        const bool master = upper ? ch == 16 : ch == 1;
        const bool member = upper ? (ch <= 15 && ch >= 16 - members) : (ch >= 2 && ch <= 1 + members);
        auto r = juce::Rectangle<float> (x0 + w * (float) (ch - 1) + 1, 222, w - 2, 16);
        Draw::well (g, r, 1.5f);
        g.setColour (! on ? Palette::phosphorDim : master ? Palette::amber : member ? Palette::phosphor.withAlpha (0.7f) : Palette::phosphorDim);
        g.fillRect (r.reduced (2.5f));
        Draw::engraved (g, juce::String (ch), r.translated (0, 17).withHeight (9), true, 6.4f);
    }
    Draw::engraved (g, "AMBER = MASTER (GLOBAL BEND)  ·  GREEN = MEMBER (PER-NOTE)", { 8, 252, (float) getWidth() - 16, 10 }, true, 6.6f);
    Draw::engraved (g, "PER-NOTE PITCH · PRESSURE · SLIDE (CC74)", { 8, 270, (float) getWidth() - 16, 10 }, true, 6.8f);
    Draw::engraved (g, "POLY AFTERTOUCH WORKS IN EVERY MODE", { 8, 282, (float) getWidth() - 16, 10 }, true, 6.8f);
}

CurveView::CurveView (UiContext& c, const juce::String& prefix) : ctx (c), pre (prefix) { startTimerHz (12); }

void CurveView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    Draw::well (g, b, 3.0f);
    b = b.reduced (8);
    g.setColour (Palette::phosphorDim);
    for (int i = 1; i < 4; ++i) { g.drawHorizontalLine ((int) (b.getY() + b.getHeight() * (float) i / 4.0f), b.getX(), b.getRight());
                                  g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 4.0f), b.getY(), b.getBottom()); }
    const float amt = ctx.apvts.getRawParameterValue (pre + "_amt")->load();
    const float curve = ctx.apvts.getRawParameterValue (pre + "_curve")->load();
    const bool off = ctx.apvts.getRawParameterValue (pre + "_dest")->load() < 0.5f;
    juce::Path p;
    for (int i = 0; i <= 64; ++i)
    {
        const float x = (float) i / 64.0f;
        const float y = 0.5f + 0.5f * amt * mpeCurve (x, curve);
        const auto pt = juce::Point<float> (b.getX() + x * b.getWidth(), b.getBottom() - y * b.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour ((off ? Palette::phosphorDim.brighter (0.6f) : Palette::phosphor).withAlpha (0.25f));
    g.strokePath (p, juce::PathStrokeType (4.0f));
    g.setColour (off ? Palette::phosphorDim.brighter (0.6f) : Palette::phosphor);
    g.strokePath (p, juce::PathStrokeType (1.4f));
    Draw::matrixText (g, off ? "OFF" : "IN > OUT", b.removeFromTop (9), 1.0f, juce::Justification::centredLeft, false);
}

MpeDimModule::MpeDimModule (UiContext& c, const juce::String& prefix, const juce::String& t, const juce::String& source)
    : Panel (c, Material::Aluminium, true, 20), name (t), src (source), view (c, prefix)
{
    dest  = &combo (prefix + "_dest");
    amt   = &knob (prefix + "_amt", "AMOUNT");
    curve = &knob (prefix + "_curve", "CURVE");
    addAndMakeVisible (view);
}

void MpeDimModule::resized()
{
    dest->setBounds (14, 50, getWidth() - 28, 20);
    place (*amt, col (0, 2), 112, 50); place (*curve, col (1, 2), 112, 50);
    view.setBounds (14, 168, getWidth() - 28, 150);
}

void MpeDimModule::paintDecor (juce::Graphics& g)
{
    title (g, name);
    Draw::engraved (g, src, { 8, 30, (float) getWidth() - 16, 10 }, true, 7.0f);
    Draw::engraved (g, "DESTINATION (BOTH ENGINES, PER VOICE)", { 8, 72, (float) getWidth() - 16, 9 }, true, 6.4f);
    Draw::engraved (g, "RESPONSE CURVE", { 8, 156, (float) getWidth() - 16, 9 }, true, 7.0f);
}

MpeWindow::MpeWindow (UiContext& c)
    : OverlayWindow ("MPE EDITOR", "PER-VOICE EXPRESSION  ·  LOWER / UPPER ZONE  ·  ASSIGNABLE DIMENSIONS WITH CURVES"),
      zone (c), press (c, "mpe_p", "PRESSURE", "Z · CHANNEL / POLY AFTERTOUCH"),
      slide (c, "mpe_s", "SLIDE", "Y · CC 74 TIMBRE"), strike (c, "mpe_v", "STRIKE", "NOTE-ON VELOCITY")
{
    setModules ({ { &zone, 24 }, { &press, 20 }, { &slide, 20 }, { &strike, 20 } });
}

// ===================================================================== SPLIT
void KeyMap::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    Draw::well (g, b, 3.0f);
    b = b.reduced (6);
    const auto keys = b.removeFromBottom (34);
    const float kw = keys.getWidth() / 75.0f;   // 75 white keys over 128 notes
    auto whiteIndex = [] (int n) { static const int w[] { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }; return (n / 12) * 7 + w[n % 12]; };
    auto isBlack = [] (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; };
    for (int n = 0; n < 128; ++n)
        if (! isBlack (n))
        {
            const auto r = juce::Rectangle<float> (keys.getX() + kw * (float) whiteIndex (n), keys.getY(), kw - 0.5f, keys.getHeight());
            g.setColour (Palette::gaugeFace); g.fillRect (r);
        }
    for (int n = 0; n < 128; ++n)
        if (isBlack (n))
        {
            const auto r = juce::Rectangle<float> (keys.getX() + kw * (float) whiteIndex (n) + kw * 0.62f, keys.getY(), kw * 0.7f, keys.getHeight() * 0.6f);
            g.setColour (Palette::bezel); g.fillRect (r);
        }
    for (int o = 0; o <= 10; ++o)
        Draw::matrixText (g, "C" + juce::String (o - 1), { keys.getX() + kw * (float) (o * 7), keys.getBottom() - 8, kw * 3, 8 }, 0.8f, juce::Justification::centredLeft, false);
    // zone bars
    const juce::Colour zc[] { Palette::copper, Palette::zoneOlive, Palette::zoneRed, Palette::zoneCream };
    const char* zn[] { "EJCH", "DUR", "LOV", "PRO" };
    const bool on = ctx.apvts.getRawParameterValue ("split_on")->load() > 0.5f;
    const float barH = (b.getHeight() - 6) / 4.0f;
    for (int z = 0; z < 4; ++z)
    {
        const auto pre = "sp" + juce::String (z + 1);
        const bool zon = ctx.apvts.getRawParameterValue (pre + "_on")->load() > 0.5f;
        int lo = (int) std::lround (ctx.apvts.getRawParameterValue (pre + "_lo")->load());
        int hi = (int) std::lround (ctx.apvts.getRawParameterValue (pre + "_hi")->load());
        if (! on) { lo = 0; hi = 127; }
        if (lo > hi) std::swap (lo, hi);
        const float x0 = keys.getX() + keys.getWidth() * (float) lo / 128.0f, x1 = keys.getX() + keys.getWidth() * (float) (hi + 1) / 128.0f;
        const auto r = juce::Rectangle<float> (x0, b.getY() + barH * (float) z + 1, x1 - x0, barH - 3);
        g.setColour (zc[z].withAlpha (zon || ! on ? 0.85f : 0.15f)); g.fillRect (r);
        Draw::matrixText (g, zn[z], r.reduced (3, 2), 1.0f, juce::Justification::centredLeft, false);
    }
}

SplitMapModule::SplitMapModule (UiContext& c) : Panel (c, Material::Aluminium, true, 24), map (c)
{
    on = &toggle ("split_on", "SPLIT", "bat");
    addAndMakeVisible (map);
}

void SplitMapModule::resized()
{
    place (*on, cx(), 70, 30);
    map.setBounds (12, 116, getWidth() - 24, 150);
}

void SplitMapModule::paintDecor (juce::Graphics& g)
{
    title (g, "KEYBOARD SPLIT");
    Draw::engraved (g, "OFF = ALL ENGINES LAYERED OVER THE WHOLE KEYBOARD", { 8, 96, (float) getWidth() - 16, 10 }, true, 6.6f);
    Draw::engraved (g, "OVERLAPPING RANGES LAYER  ·  ZONES SAVE WITH GLOBAL PRESETS", { 8, 276, (float) getWidth() - 16, 10 }, true, 6.6f);
    Draw::engraved (g, "NOTE-OFFS FOLLOW THE NOTE EACH ZONE STARTED", { 8, 290, (float) getWidth() - 16, 10 }, true, 6.6f);
}

SplitZoneModule::SplitZoneModule (UiContext& c, int zone) : Panel (c, Material::Aluminium, true, 15), z (zone)
{
    const auto pre = "sp" + juce::String (z + 1);
    on  = &toggle (pre + "_on", "", "lamp");
    lo  = &combo (pre + "_lo");
    hi  = &combo (pre + "_hi");
    ch  = &combo (pre + "_ch");
    oct = &combo (pre + "_oct");
    tr  = &knob (pre + "_tr", "TRANSPOSE");
    vlo = &knob (pre + "_vlo", "VEL LOW");
    vhi = &knob (pre + "_vhi", "VEL HIGH");
    vol = &knob (pre + "_vol", "VOLUME");
}

void SplitZoneModule::resized()
{
    const int w = getWidth();
    place (*on, 18, 18, 12);
    lo->setBounds (10, 52, w / 2 - 13, 18); hi->setBounds (w / 2 + 3, 52, w / 2 - 13, 18);
    ch->setBounds (10, 90, w / 2 - 13, 18); oct->setBounds (w / 2 + 3, 90, w / 2 - 13, 18);
    place (*tr, col (0, 2), 152, 42); place (*vol, col (1, 2), 152, 42);
    place (*vlo, col (0, 2), 224, 42); place (*vhi, col (1, 2), 224, 42);
}

void SplitZoneModule::paintDecor (juce::Graphics& g)
{
    const juce::String names[] { "EJCH", zedDisplayName (0), zedDisplayName (1), zedDisplayName (2) };
    title (g, names[z], 12.0f, 11.0f);
    const int w = getWidth();
    Draw::engraved (g, "LOW KEY", { 10, 42, (float) w / 2 - 13, 9 }, true, 6.8f);
    Draw::engraved (g, "HIGH KEY", { (float) w / 2 + 3, 42, (float) w / 2 - 13, 9 }, true, 6.8f);
    Draw::engraved (g, "MIDI CH", { 10, 80, (float) w / 2 - 13, 9 }, true, 6.8f);
    Draw::engraved (g, "OCTAVE", { (float) w / 2 + 3, 80, (float) w / 2 - 13, 9 }, true, 6.8f);
}

SplitWindow::SplitWindow (UiContext& c)
    : OverlayWindow ("MIDI SPLIT", "UP TO FOUR INDEPENDENT ZONES  ·  RANGES · CHANNELS · TRANSPOSITION · VELOCITY · VOLUME"),
      map (c)
{
    for (int i = 0; i < 4; ++i) zones[(size_t) i] = std::make_unique<SplitZoneModule> (c, i);
    setModules ({ { &map, 24 }, { zones[0].get(), 15 }, { zones[1].get(), 15 }, { zones[2].get(), 15 }, { zones[3].get(), 15 } });
}

// ====================================================================== LOCK
LockModule::LockModule (UiContext& c) : Panel (c, Material::Aluminium, true, 84)
{
    for (int k = 0; k < kNumLockSections; ++k)
        locks.push_back (&toggle ("lock_" + juce::String (k), juce::String::fromUTF8 (lockSectionName (k)), "lamp"));
    auto setAll = [this] (bool v)
    {
        for (int k = 0; k < kNumLockSections; ++k)
            if (auto* p = ctx.apvts.getParameter ("lock_" + juce::String (k)))
            { p->beginChangeGesture(); p->setValueNotifyingHost (v ? 1.0f : 0.0f); p->endChangeGesture(); }
    };
    all.onClick = [setAll] { setAll (true); };
    none.onClick = [setAll] { setAll (false); };
    addAndMakeVisible (all); addAndMakeVisible (none);
}

void LockModule::resized()
{
    const int perRow = 7;
    const float cw = ((float) getWidth() - 40.0f) / (float) perRow;
    for (size_t k = 0; k < locks.size(); ++k)
    {
        const int r = (int) k / perRow, c = (int) k % perRow;
        place (*locks[k], 20.0f + cw * ((float) c + 0.5f), 86.0f + 74.0f * (float) r, 22.0f);
    }
    all.setBounds (getWidth() / 2 - 150, 306, 140, 24);
    none.setBounds (getWidth() / 2 + 10, 306, 140, 24);
}

void LockModule::paintDecor (juce::Graphics& g)
{
    title (g, "LOCK  ·  PROTECT FROM RANDOM");
    Draw::engraved (g, "A LIT LAMP KEEPS THAT SECTION UNCHANGED BY ITS OWN RND BUTTON AND BY GLOBAL RANDOM", { 8, 34, (float) getWidth() - 16, 10 }, true, 7.2f);
    Draw::engraved (g, "LOOPER: ONLY ITS SETTINGS ARE EVER RANDOMISED  ·  MPE + SPLIT: ONLY THE EXPRESSION ASSIGNMENTS", { 8, 286, (float) getWidth() - 16, 10 }, true, 7.0f);
}

LockWindow::LockWindow (UiContext& c)
    : OverlayWindow ("LOCK", "INTELLIGENT RANDOM  ·  MUSICAL RANGES  ·  LEVEL-SAFE"), lock (c)
{
    setModules ({ { &lock, 84 } });
}

// =================================================================== PRESETS
PresetBankModule::PresetBankModule (UiContext& c, PresetBrowserState& s) : Panel (c, Material::Aluminium, true, 16), st (s)
{
    for (int b = 0; b < bby::presets::BankCount; ++b)
    {
        auto* t = capToggle (*this, banks, juce::String::fromUTF8 (bby::presets::bankInfo (b).name));
        t->setRadioGroupId (101);
        t->onClick = [this, b] { st.bank = b; st.category = -1; st.selected = -1; if (st.changed) st.changed(); };
    }
    const char* src[] { "ALL", "FACTORY", "USER", "FAVOURITES" };
    const PresetManager::Source sv[] { PresetManager::Source::All, PresetManager::Source::Factory, PresetManager::Source::User, PresetManager::Source::Favourites };
    for (int i = 0; i < 4; ++i)
    {
        auto* t = capToggle (*this, sources, src[i]);
        t->setRadioGroupId (102);
        const auto v = sv[i];
        t->onClick = [this, v] { st.source = v; st.selected = -1; if (st.changed) st.changed(); };
    }
    refresh();
}

void PresetBankModule::refresh()
{
    for (int b = 0; b < banks.size(); ++b) banks[b]->setToggleState (b == st.bank, juce::dontSendNotification);
    const PresetManager::Source sv[] { PresetManager::Source::All, PresetManager::Source::Factory, PresetManager::Source::User, PresetManager::Source::Favourites };
    for (int i = 0; i < sources.size(); ++i) sources[i]->setToggleState (sv[i] == st.source, juce::dontSendNotification);
    repaint();
}

void PresetBankModule::resized()
{
    for (int b = 0; b < banks.size(); ++b) banks[b]->setBounds (12, 42 + b * 24, getWidth() - 24, 20);
    for (int i = 0; i < sources.size(); ++i) sources[i]->setBounds (12, 212 + i * 24, getWidth() - 24, 20);
}

void PresetBankModule::paintDecor (juce::Graphics& g)
{
    title (g, "BANK");
    divider (g, 194, "SOURCE");
    const int b = st.bank;
    const auto txt = "USER " + juce::String (ctx.proc.presets.userCount (b)) + " / " + juce::String (PresetManager::userCapacity (b));
    Draw::engraved (g, "FACTORY " + juce::String (bby::presets::bankInfo (b).factory), { 8, 312, (float) getWidth() - 16, 10 }, true, 7.2f);
    Draw::engraved (g, txt, { 8, 324, (float) getWidth() - 16, 10 }, true, 7.2f);
}

PresetLibraryModule::PresetLibraryModule (UiContext& c, PresetBrowserState& s) : Panel (c, Material::Aluminium, true, 46), st (s)
{
    search.setTextToShowWhenEmpty ("SEARCH", Palette::phosphor.withAlpha (0.35f));
    search.setColour (juce::TextEditor::backgroundColourId, Palette::glass);
    search.setColour (juce::TextEditor::textColourId, Palette::phosphor);
    search.setColour (juce::TextEditor::outlineColourId, Palette::bezel);
    search.setColour (juce::TextEditor::focusedOutlineColourId, Palette::phosphor.withAlpha (0.5f));
    search.setColour (juce::CaretComponent::caretColourId, Palette::phosphor);
    search.setFont (Fonts::semiBold (12.0f));
    search.onTextChange = [this] { st.search = search.getText(); st.selected = -1; if (st.changed) st.changed(); };
    addAndMakeVisible (search);
    listBox.setRowHeight (17);
    listBox.setColour (juce::ListBox::backgroundColourId, Palette::glass);
    listBox.setColour (juce::ListBox::outlineColourId, Palette::bezel);
    addAndMakeVisible (listBox);
    startTimerHz (8);
    refresh();
}

void PresetLibraryModule::refresh()
{
    cats.clear();
    const auto& info = bby::presets::bankInfo (st.bank);
    auto* a = capToggle (*this, cats, "ALL");
    a->setRadioGroupId (103); a->setToggleState (st.category < 0, juce::dontSendNotification);
    a->onClick = [this] { st.category = -1; st.selected = -1; if (st.changed) st.changed(); };
    for (int k = 0; k < (int) info.categories.size(); ++k)
    {
        auto* t = capToggle (*this, cats, info.categories[(size_t) k]);
        t->setRadioGroupId (103); t->setToggleState (st.category == k, juce::dontSendNotification);
        t->onClick = [this, k] { st.category = k; st.selected = -1; if (st.changed) st.changed(); };
    }
    st.entries = ctx.proc.presets.list (st.bank, st.source, st.category, st.search);
    // keep the loaded preset highlighted
    const auto& cur = ctx.proc.presets.currentEntry (st.bank);
    st.selected = -1;
    for (size_t i = 0; i < st.entries.size(); ++i)
        if (st.entries[i].user == cur.user && (cur.user ? st.entries[i].file == cur.file : st.entries[i].factoryIndex == cur.factoryIndex)) st.selected = (int) i;
    listBox.updateContent();
    if (st.selected >= 0) listBox.selectRow (st.selected, false, true);
    else listBox.deselectAllRows();
    seenVersion = ctx.proc.presets.version.load();
    resized();
    repaint();
}

void PresetLibraryModule::timerCallback()
{
    if (ctx.proc.presets.version.load() != seenVersion) refresh();
}

void PresetLibraryModule::resized()
{
    search.setBounds (12, 40, getWidth() - 24, 20);
    const int n = cats.size();
    if (n > 0)
    {
        const float w = ((float) getWidth() - 24.0f) / (float) n;
        for (int i = 0; i < n; ++i) cats[i]->setBounds (juce::Rectangle<float> (12.0f + w * (float) i + 1, 66, w - 2, 18).toNearestInt());
    }
    listBox.setBounds (12, 90, getWidth() - 24, 252);
}

int PresetLibraryModule::getNumRows() { return (int) st.entries.size(); }

void PresetLibraryModule::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) st.entries.size()) return;
    const auto& e = st.entries[(size_t) row];
    if (selected) { g.setColour (Palette::phosphor.withAlpha (0.16f)); g.fillRect (0, 0, w, h); }
    const auto& info = bby::presets::bankInfo (st.bank);
    const auto r = juce::Rectangle<float> (6, 2, (float) w - 12, (float) h - 4);
    Draw::matrixText (g, (e.favourite ? "* " : "  ") + e.name.toUpperCase(), r, 1.0f, juce::Justification::centredLeft, false);
    Draw::matrixText (g, juce::String (info.categories[(size_t) e.category]) + (e.user ? "  USER" : "  FACT"), r, 1.0f, juce::Justification::centredRight, false);
}

void PresetLibraryModule::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= (int) st.entries.size()) return;
    st.selected = row;
    ctx.proc.presets.load (st.bank, st.entries[(size_t) row]);   // click auditions immediately
    if (ctx.onTouch) ctx.onTouch (juce::String::fromUTF8 (bby::presets::bankInfo (st.bank).name), st.entries[(size_t) row].name);
}

void PresetLibraryModule::paintDecor (juce::Graphics& g)
{
    title (g, juce::String ("LIBRARY  ·  ") + juce::String::fromUTF8 (bby::presets::bankInfo (st.bank).name));
}

PresetActionModule::PresetActionModule (UiContext& c, PresetBrowserState& s) : Panel (c, Material::Aluminium, true, 22), st (s)
{
    for (auto* d : { &current, &status }) { addAndMakeVisible (d); d->setDotPitch (1.0f); }
    for (auto* b : { &prev, &next, &save, &saveAs, &rename, &del, &fav }) addAndMakeVisible (b);
    prev.onClick = [this] { ctx.proc.presets.step (st.bank, -1); };
    next.onClick = [this] { ctx.proc.presets.step (st.bank, 1); };
    save.onClick = [this]
    {
        if (! ctx.proc.presets.currentIsUser (st.bank)) { saveAs.triggerClick(); return; }
        const auto r = ctx.proc.presets.save (st.bank);
        message (r.isEmpty() ? "SAVED" : r);
    };
    saveAs.onClick = [this]
    {
        askName ("SAVE AS", ctx.proc.presets.currentName (st.bank), [this] (const juce::String& n, int cat)
        {
            const auto r = ctx.proc.presets.saveAs (st.bank, n, cat);
            message (r.isEmpty() ? "SAVED TO USER BANK" : r);
        }, true);
    };
    rename.onClick = [this]
    {
        const auto e = ctx.proc.presets.currentEntry (st.bank);
        if (! e.user) { message ("FACTORY IS READ-ONLY"); return; }
        askName ("RENAME", e.name, [this, e] (const juce::String& n, int)
        {
            const auto r = ctx.proc.presets.rename (st.bank, e, n);
            message (r.isEmpty() ? "RENAMED" : r);
        }, false);
    };
    del.onClick = [this]
    {
        const auto e = ctx.proc.presets.currentEntry (st.bank);
        if (! e.user) { message ("FACTORY IS READ-ONLY"); return; }
        auto* w = new juce::AlertWindow ("DELETE PRESET", "Move \"" + e.name + "\" to the trash?", juce::MessageBoxIconType::WarningIcon);
        w->addButton ("DELETE", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<PresetActionModule> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, e] (int r)
        {
            if (r != 1 || safe == nullptr) return;
            const auto res = safe->ctx.proc.presets.remove (safe->st.bank, e);
            safe->message (res.isEmpty() ? "DELETED" : res);
        }), true);
    };
    fav.onClick = [this]
    {
        ctx.proc.presets.toggleFavourite (st.bank, ctx.proc.presets.currentEntry (st.bank));
        message ("FAVOURITES UPDATED");
    };
    startTimerHz (10);
}

void PresetActionModule::askName (const juce::String& t, const juce::String& initial, std::function<void (const juce::String&, int)> done, bool withCategory)
{
    auto* w = new juce::AlertWindow (t, "Preset name (max. 32 characters):", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", initial);
    if (withCategory)
    {
        juce::StringArray cats;
        for (auto* c : bby::presets::bankInfo (st.bank).categories) cats.add (c);
        w->addComboBox ("cat", cats, "Category");
        if (auto* cb = w->getComboBoxComponent ("cat")) cb->setSelectedItemIndex (juce::jmax (0, ctx.proc.presets.currentEntry (st.bank).category));
    }
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done, withCategory] (int r)
    {
        if (r != 1) return;
        const int cat = withCategory && w->getComboBoxComponent ("cat") != nullptr ? w->getComboBoxComponent ("cat")->getSelectedItemIndex() : 0;
        done (w->getTextEditorContents ("name"), cat);
    }), true);
}

void PresetActionModule::message (const juce::String& m) { msg = m; msgHold = 30; }

void PresetActionModule::timerCallback()
{
    const auto& info = bby::presets::bankInfo (st.bank);
    const auto& e = ctx.proc.presets.currentEntry (st.bank);
    current.setLines ({ juce::String::fromUTF8 (info.name) + (e.user ? "  USER" : "  FACTORY"),
                        e.name.toUpperCase().substring (0, 24),
                        juce::String (info.categories[(size_t) juce::jlimit (0, (int) info.categories.size() - 1, e.category)]) + (e.favourite ? "  *FAV" : "") });
    if (msgHold > 0) { --msgHold; status.setLines ({ msg.toUpperCase() }); }
    else status.setLines ({ "USER " + juce::String (ctx.proc.presets.userCount (st.bank)) + "/" + juce::String (PresetManager::userCapacity (st.bank)) });
    const bool user = e.user;
    rename.setEnabled (user); del.setEnabled (user);
}

void PresetActionModule::resized()
{
    const int w = getWidth();
    current.setBounds (12, 40, w - 24, 48);
    prev.setBounds (12, 98, w / 2 - 16, 22); next.setBounds (w / 2 + 4, 98, w / 2 - 16, 22);
    save.setBounds (12, 140, w - 24, 22);
    saveAs.setBounds (12, 168, w - 24, 22);
    rename.setBounds (12, 196, w - 24, 22);
    del.setBounds (12, 224, w - 24, 22);
    fav.setBounds (12, 262, w - 24, 22);
    status.setBounds (12, 322, w - 24, 16);
}

void PresetActionModule::paintDecor (juce::Graphics& g)
{
    title (g, "PRESET");
    divider (g, 130, "STORE");
    divider (g, 252, "MARK");
    divider (g, 306, "STATUS");
}

PresetWindow::PresetWindow (UiContext& c)
    : OverlayWindow ("PRESET BROWSER", "1200 FACTORY SOUNDS  ·  USER BANKS  ·  SEARCH · CATEGORIES · FAVOURITES"),
      bank (c, state), library (c, state), actions (c, state)
{
    // deferred: a category cap that triggered the change may be rebuilt by the refresh
    state.changed = [this]
    {
        juce::Component::SafePointer<PresetWindow> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->bank.refresh(); safe->library.refresh(); } });
    };
    setModules ({ { &bank, 16 }, { &library, 46 }, { &actions, 22 } });
}

void PresetWindow::showBank (int b)
{
    state.bank = juce::jlimit (0, (int) bby::presets::BankCount - 1, b);
    state.category = -1; state.search.clear();
    bank.refresh(); library.refresh();
}

// ======================================================== module preset menu
void showPresetMenu (UiContext& ctx, int bank, juce::Component& target, std::function<void()> openBrowser)
{
    auto& pm = ctx.proc.presets;
    const auto& info = bby::presets::bankInfo (bank);
    juce::PopupMenu m;
    m.addSectionHeader (juce::String::fromUTF8 (info.name) + " PRESETS");
    auto entries = std::make_shared<std::vector<PresetManager::Entry>> (pm.list (bank, PresetManager::Source::All));
    std::vector<juce::PopupMenu> cats (info.categories.size());
    juce::PopupMenu user, favs;
    for (size_t i = 0; i < entries->size(); ++i)
    {
        const auto& e = (*entries)[i];
        const int id = 1000 + (int) i;
        const bool isCur = e.user == pm.currentEntry (bank).user && (e.user ? e.file == pm.currentEntry (bank).file : e.factoryIndex == pm.currentEntry (bank).factoryIndex);
        if (e.user) user.addItem (id, e.name, true, isCur);
        else cats[(size_t) e.category].addItem (id, e.name, true, isCur);
        if (e.favourite) favs.addItem (id, e.name, true, isCur);
    }
    for (size_t c = 0; c < cats.size(); ++c) m.addSubMenu (info.categories[c], cats[c]);
    m.addSeparator();
    m.addSubMenu ("USER", user, user.getNumItems() > 0);
    m.addSubMenu ("FAVOURITES", favs, favs.getNumItems() > 0);
    m.addSeparator();
    m.addItem (1, "< PREVIOUS");
    m.addItem (2, "NEXT >");
    m.addItem (3, "OPEN PRESET BROWSER...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target),
                     [&pm, bank, entries, openBrowser] (int r)
                     {
                         if (r == 1) pm.step (bank, -1);
                         else if (r == 2) pm.step (bank, 1);
                         else if (r == 3) { if (openBrowser) openBrowser(); }
                         else if (r >= 1000 && r - 1000 < (int) entries->size()) pm.load (bank, (*entries)[(size_t) (r - 1000)]);
                     });
}
} // namespace bby::ui
