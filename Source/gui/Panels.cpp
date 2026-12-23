// BABYAGA — Panels.cpp  (Eurorack layout)
#include "Panels.h"
#include "Windows.h"
#include "dsp/ejch/EmSources.h"
#include "dsp/core/DspCommon.h"

namespace bby::ui
{
using Section = params::Section;

// ====================================================================== Panel
juce::Slider& Panel::knob (const juce::String& id, const juce::String& caption, bool bakelite)
{
    auto* s = sliders.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox));
    s->getProperties().set ("knob", bakelite ? "bakelite" : "chrome");
    s->getProperties().set ("onLight", light);
    s->getProperties().set ("paramId", id);   // right-click → MIDI LEARN
    s->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s->setMouseDragSensitivity (220);
    s->setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (s); assign (s);
    sAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (ctx.apvts, id, *s));
    if (auto* p = ctx.apvts.getParameter (id))
    {
        s->setTooltip (p->getName (64));
        s->onValueChange = [this, p] { if (ctx.onTouch) ctx.onTouch (p->getName (32), p->getCurrentValueAsText()); };
        s->setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
    captions[s] = caption;
    return *s;
}

juce::ToggleButton& Panel::toggle (const juce::String& id, const juce::String& text, const juce::String& style)
{
    auto* b = toggles.add (new juce::ToggleButton (text));
    b->getProperties().set ("style", style);
    addAndMakeVisible (b); assign (b);
    bAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (ctx.apvts, id, *b));
    if (auto* p = ctx.apvts.getParameter (id))
    {
        b->setTooltip (p->getName (64));
        b->onClick = [this, p] { if (ctx.onTouch) ctx.onTouch (p->getName (32), p->getCurrentValueAsText()); };
    }
    if (style != "cap") captions[b] = text;
    return *b;
}

juce::ComboBox& Panel::combo (const juce::String& id)
{
    auto* c = combos.add (new juce::ComboBox());
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (ctx.apvts.getParameter (id)))
    {
        c->addItemList (p->choices, 1);
        c->setTooltip (p->getName (64));
    }
    addAndMakeVisible (c); assign (c);
    cAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (ctx.apvts, id, *c));
    return *c;
}

CapButton& Panel::randomButton (Section s, juce::Colour ring)
{
    auto* b = buttons.add (new CapButton ("RND", ring));
    b->setTooltip ("Randomise (musical ranges)");
    b->onClick = [this, s] { ctx.proc.randomize (s); if (ctx.onTouch) ctx.onTouch ("RANDOM", "NEW SETTINGS"); };
    addAndMakeVisible (b); assign (b);
    return *b;
}

void Panel::place (juce::Component& c, float x, float y, float d)
{
    c.setBounds (juce::Rectangle<float> (x - d * 0.5f, y - d * 0.5f, d, d).toNearestInt());
}

void Panel::paintPlate (juce::Graphics& g) { Draw::faceplate (g, getLocalBounds().toFloat(), material, light, makerMark); }

void Panel::title (juce::Graphics& g, const juce::String& t, float y, float h)
{
    const auto r = juce::Rectangle<float> (4.0f, y, (float) getWidth() - 8.0f, h * 1.25f);
    g.setFont (Fonts::extraBold (h * 1.2f).withExtraKerningFactor (0.08f));
    g.setColour (light ? juce::Colours::white.withAlpha (0.7f) : juce::Colours::black.withAlpha (0.7f));
    g.drawText (t, r.translated (0, light ? 0.7f : -0.7f), juce::Justification::centred, false);
    g.setColour (light ? Palette::engraveDark : Palette::engraveLight);
    g.drawText (t, r, juce::Justification::centred, false);
}

void Panel::divider (juce::Graphics& g, float y, const juce::String& text)
{
    g.setColour ((light ? Palette::engraveDark : Palette::engraveLight).withAlpha (0.3f));
    g.drawHorizontalLine ((int) y, 8.0f, (float) getWidth() - 8.0f);
    Draw::engraved (g, text, { 8.0f, y + 1.0f, (float) getWidth() - 16.0f, 10.0f }, light, 7.4f);
}

// ---------------------------------------------------------------- ARP page
void Panel::buildArpPage (const juce::String& pre, bool withTarget, bool withLink)
{
    hasArpPage = true;
    buildPage = 1;
    arp.on    = &toggle (pre + "_on", "", "lamp");
    arp.midi  = &toggle (pre + "_midi", "MIDI", "cap");
    arp.mode  = &combo (pre + "_mode");
    arp.oct   = &combo (pre + "_oct");
    arp.div   = &combo (pre + "_div");
    arp.gate  = &knob (pre + "_gate", "GATE");
    arp.swing = &knob (pre + "_swing", "SWING");
    arp.rate  = &knob (pre + "_rate", "RATE", true);
    arp.sync  = &toggle (pre + "_sync", "SYNC", "cap");
    arp.hold  = &toggle (pre + "_hold", "HOLD", "cap");
    arp.latch = &toggle (pre + "_latch", "LATCH", "cap");
    if (withTarget) arp.target = &combo ("earp_target");
    if (withLink)   arp.link = &toggle ("zarp_link", "LINK ALL", "cap");
    buildPage = 0;

    arpButton.getProperties().set ("style", "cap");
    arpButton.setClickingTogglesState (true);
    arpButton.setTooltip ("Flip the panel to its arpeggiator");
    arpButton.onClick = [this] { setPage (arpButton.getToggleState() ? 1 : 0); };
    addAndMakeVisible (arpButton);
    setPage (0);
}

void Panel::setPage (int p)
{
    page = p;
    for (auto& [c, pg] : pageOf) c->setVisible (pg == p);
    arpButton.setToggleState (p == 1, juce::dontSendNotification);
    loopButton.setToggleState (p == 2, juce::dontSendNotification);
    editButton.setToggleState (p == 3, juce::dontSendNotification);
    routeButton.setToggleState (p == 4, juce::dontSendNotification);
    repaint();
}

void Panel::addFlipButton (juce::ToggleButton& b, int pageIndex, const juce::String& tip)
{
    b.getProperties().set ("style", "cap");
    b.setClickingTogglesState (true);
    b.setTooltip (tip);
    b.onClick = [this, &b, pageIndex] { setPage (b.getToggleState() ? pageIndex : 0); };
    addAndMakeVisible (b);
}

// --------------------------------------------------------------- LOOP page
void Panel::buildLoopPage()
{
    hasLoopPage = true;
    buildPage = 2;
    loop.on   = &toggle ("loop_on", "", "lamp");
    loop.sync = &toggle ("loop_sync", "SYNC", "cap");
    loop.rec  = &toggle ("loop_rec", "REC", "cap");
    loop.play = &toggle ("loop_play", "PLAY", "cap");
    loop.stop = buttons.add (new CapButton ("STOP", Palette::aluShade));
    loop.clr  = buttons.add (new CapButton ("CLR", Palette::zoneRed));
    for (auto* b : { loop.stop, loop.clr }) { addAndMakeVisible (b); assign (b); }
    loop.len  = &combo ("loop_len");
    loop.res  = &combo ("loop_res");
    loop.fb   = &knob ("loop_fb", "FEEDBACK");
    loop.vol  = &knob ("loop_vol", "VOL");
    loop.src  = &combo ("loop_src");
    addAndMakeVisible (loopMatrix); assign (&loopMatrix);
    buildPage = 0;

    // REC / PLAY / STOP / CLEAR go through the processor so GUI and MIDI CC 80–83 behave identically
    loop.rec->setClickingTogglesState (false);
    loop.play->setClickingTogglesState (false);
    loop.rec->onClick  = [this] { ctx.proc.looperCommand (BabyagaProcessor::LoopCmd::Rec);  if (ctx.onTouch) ctx.onTouch ("LOOPER", "REC"); };
    loop.play->onClick = [this] { ctx.proc.looperCommand (BabyagaProcessor::LoopCmd::Play); if (ctx.onTouch) ctx.onTouch ("LOOPER", "PLAY"); };
    loop.stop->onClick = [this] { ctx.proc.looperCommand (BabyagaProcessor::LoopCmd::Stop); if (ctx.onTouch) ctx.onTouch ("LOOPER", "STOP"); };
    loop.clr->onClick  = [this] { ctx.proc.looperCommand (BabyagaProcessor::LoopCmd::Clear); if (ctx.onTouch) ctx.onTouch ("LOOPER", "CLEAR"); };

    loopButton.getProperties().set ("style", "cap");
    loopButton.setClickingTogglesState (true);
    loopButton.setTooltip ("Flip the panel to the Matrix Looper");
    loopButton.onClick = [this] { setPage (loopButton.getToggleState() ? 2 : 0); };
    addAndMakeVisible (loopButton);
    setPage (0);
}

void Panel::layoutLoopPage (juce::Rectangle<int> btn)
{
    if (! hasLoopPage) return;
    loopButton.setBounds (btn);
    const int w = getWidth(), m = 8, half = (w - 2 * m - 6) / 2;
    place (*loop.on, 20, 74, 14);
    loop.sync->setBounds (w - 52, 66, 44, 15);
    loopMatrix.setBounds (m, 86, w - 2 * m, 72);
    const int q = (w - 2 * m - 9) / 4;
    loop.rec->setBounds (m, 164, q, 16);  loop.play->setBounds (m + q + 3, 164, q, 16);
    loop.stop->setBounds (m + 2 * (q + 3), 164, q, 16); loop.clr->setBounds (m + 3 * (q + 3), 164, q, 16);
    loop.len->setBounds (m, 198, half, 18); loop.res->setBounds (m + half + 6, 198, half, 18);
    place (*loop.fb, col (0, 2), 246, 36); place (*loop.vol, col (1, 2), 246, 36);
    loop.src->setBounds (m, 292, w - 2 * m, 18);
}

void Panel::paintLoopDecor (juce::Graphics& g)
{
    const float w = (float) getWidth();
    divider (g, 58, "MATRIX LOOPER");
    Draw::engraved (g, "ON", { 30, 69, 40, 10 }, light, 8.0f, juce::Justification::centredLeft);
    Draw::engraved (g, "LENGTH", { 8, 187, w * 0.5f, 10 }, light, 7.4f, juce::Justification::centredLeft);
    Draw::engraved (g, "RESOLUTION", { w * 0.5f + 3, 187, w * 0.5f, 10 }, light, 7.4f, juce::Justification::centredLeft);
    Draw::engraved (g, "SOURCE", { 8, 281, w - 16, 10 }, light, 7.4f, juce::Justification::centredLeft);
}

void Panel::layoutArpPage (juce::Rectangle<int> btn)
{
    if (! hasArpPage) return;
    arpButton.setBounds (btn);
    const int w = getWidth(), m = 8, half = (w - 2 * m - 6) / 2;
    place (*arp.on, 20, 74, 14);
    arp.midi->setBounds (w - 52, 66, 44, 15);
    arp.mode->setBounds (m, 98, w - 2 * m, 18);
    arp.oct->setBounds (m, 132, half, 18);
    arp.div->setBounds (m + half + 6, 132, half, 18);
    place (*arp.gate, col (0, 3), 182, 36); place (*arp.swing, col (1, 3), 182, 36); place (*arp.rate, col (2, 3), 184, 30);
    const int third = (w - 2 * m - 8) / 3;
    arp.sync->setBounds (m, 220, third, 15); arp.hold->setBounds (m + third + 4, 220, third, 15); arp.latch->setBounds (m + 2 * (third + 4), 220, third, 15);
    if (arp.target != nullptr) arp.target->setBounds (m, 256, w - 2 * m, 18);
    if (arp.link != nullptr)   arp.link->setBounds (m, 256, w - 2 * m, 16);
}

void Panel::paintArpDecor (juce::Graphics& g)
{
    const float w = (float) getWidth();
    divider (g, 58, "ARPEGGIATOR");
    Draw::engraved (g, "ON", { 30, 69, 40, 10 }, light, 8.0f, juce::Justification::centredLeft);
    Draw::engraved (g, "DIRECTION", { 8, 87, w - 16, 10 }, light, 7.4f, juce::Justification::centredLeft);
    Draw::engraved (g, "OCTAVES", { 8, 121, w * 0.5f, 10 }, light, 7.4f, juce::Justification::centredLeft);
    Draw::engraved (g, "DIVISION", { w * 0.5f + 3, 121, w * 0.5f, 10 }, light, 7.4f, juce::Justification::centredLeft);
    if (arp.target != nullptr) Draw::engraved (g, "SOURCES", { 8, 245, w - 16, 10 }, light, 7.4f, juce::Justification::centredLeft);
    if (arp.link != nullptr)   Draw::engraved (g, "ALL ZED ARPS FOLLOW THIS ONE", { 8, 274, w - 16, 10 }, light, 6.8f);
}

void Panel::paint (juce::Graphics& g)
{
    paintPlate (g);
    for (auto& [comp, text] : captions)
    {
        if (! comp->isVisible() || text.isEmpty()) continue;
        auto b = comp->getBounds().toFloat();
        Draw::engraved (g, text, { b.getCentreX() - 32.0f, b.getBottom() - 1.0f, 64.0f, 10.0f }, light, 8.4f);
    }
    paintHeader (g);
    if (page == 1) paintArpDecor (g);
    else if (page == 2) paintLoopDecor (g);
    else if (page >= 3) paintExtraPage (g, page);
    else paintDecor (g);
}

// ================================================================== SYSTEM
SystemModule::SystemModule (UiContext& c) : Panel (c, Material::Aluminium, true, 12)
{
    addAndMakeVisible (display);
    display.setDotPitch (1.0f);
    addAndMakeVisible (outMeter);
    ejchOn = &toggle ("g_ejch_on", "EJCH", "bat");
    zedOn  = &toggle ("g_zed_on", "ZED", "bat");
    master = &knob ("g_vol", "MASTER");
    scale.addItemList ({ "50%", "75%", "100%", "125%", "150%" }, 1);
    scale.setTooltip ("Interface scale");
    scale.onChange = [this] { if (onScale) onScale (0.25f + 0.25f * (float) scale.getSelectedId()); };
    addAndMakeVisible (scale);
    fxButton.setTooltip ("Master effects: delay, reverb, distortion, saturation");
    fxButton.onClick = [this] { if (onFx) onFx(); };
    addAndMakeVisible (fxButton);
    const char* tips[] { "Central preset browser (1200 factory sounds, user banks)", "Global patch matrix", "MPE editor",
                         "Keyboard split (up to four zones)", "Protect sections from RANDOM" };
    const char* names[] { "PRESETS", "PATCH", "MPE", "SPLIT", "LOCK" };
    for (int i = 0; i < 5; ++i)
    {
        auto* b = windowButtons.add (new CapButton (names[i], i == 4 ? Palette::aluShade : Palette::amber));
        b->setTooltip (tips[i]);
        b->onClick = [this, i] { if (onWindow) onWindow (i); };
        addAndMakeVisible (b);
    }
    prevPreset.onClick = [this] { ctx.proc.presets.step (bby::presets::Global, -1); };
    nextPreset.onClick = [this] { ctx.proc.presets.step (bby::presets::Global, 1); };
    prevPreset.setTooltip ("Previous global preset"); nextPreset.setTooltip ("Next global preset");
    addAndMakeVisible (prevPreset); addAndMakeVisible (nextPreset);
    display.onClick = [this] { if (onWindow) onWindow (0); };
    display.setTooltip ("Global preset — click to open the preset browser");
    startTimerHz (30);
}

void SystemModule::resized()
{
    display.setBounds (8, 62, getWidth() - 16, 40);
    prevPreset.setBounds (8, 106, 28, 16); nextPreset.setBounds (getWidth() - 36, 106, 28, 16);
    outMeter.setBounds ((int) cx() - 40, 106, 80, 46);
    place (*ejchOn, 24, 186, 26); place (*zedOn, (float) getWidth() - 24, 186, 26);
    place (*master, cx(), 182, 42);
    // window caps: PRESETS · FX / PATCH · MPE / SPLIT · LOCK
    juce::TextButton* grid[] { windowButtons[0], &fxButton, windowButtons[1], windowButtons[2], windowButtons[3], windowButtons[4] };
    const int bw = (getWidth() - 22) / 2;
    for (int k = 0; k < 6; ++k) grid[k]->setBounds (8 + (k % 2) * (bw + 6), 222 + (k / 2) * 24, bw, 19);
    scale.setBounds ((int) cx() - 40, 300, 80, 16);
}

void SystemModule::paintDecor (juce::Graphics& g)
{
    // BABYAGA — Montserrat ExtraBold, embossed (upper-left of the instrument)
    const auto logo = juce::Rectangle<float> (0, 18, (float) getWidth(), 28);
    g.setFont (Fonts::extraBold (27.0f).withExtraKerningFactor (0.02f));
    g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawText ("BABYAGA", logo.translated (0, 1.0f), juce::Justification::centred, false);
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawText ("BABYAGA", logo.translated (0, -0.8f), juce::Justification::centred, false);
    g.setColour (Palette::engraveDark); g.drawText ("BABYAGA", logo, juce::Justification::centred, false);
    g.setFont (Fonts::thin (8.0f).withExtraKerningFactor (0.3f));
    g.drawText ("EMF POLYPHONIC SYNTH", juce::Rectangle<float> (0, 46, (float) getWidth(), 10), juce::Justification::centred, false);
    Draw::engraved (g, "UI SCALE", { cx() - 46.0f, 317.0f, 92.0f, 10.0f }, true, 7.4f);
}

void SystemModule::showParameter (const juce::String& name, const juce::String& value)
{
    lastName = name.toUpperCase(); lastValue = value.toUpperCase(); touchHold = 60;
}

void SystemModule::timerCallback()
{
    outMeter.setLevel (ctx.proc.ejchLevel.load());
    if (touchHold > 0) { --touchHold; display.setLines ({ lastName.substring (0, 19), ">" + lastValue.substring (0, 18) }); return; }
    display.setLines ({ ctx.proc.presets.currentName (bby::presets::Global).toUpperCase().substring (0, 19),
                        "BPM " + juce::String (ctx.proc.hostBpm.load(), 0) + (ctx.proc.hostPlaying.load() ? " PLAY " : " STOP ")
                            + "V" + juce::String (ctx.proc.activeVoices.load()).paddedLeft ('0', 2) });
}

// =============================================================== EM module
EmModuleTile::EmModuleTile (UiContext& c, int index) : Panel (c, Material::Anthracite, false, 7), idx (index)
{
    pre = "em" + juce::String (idx + 1);
    on    = &toggle (pre + "_on", "", "lamp");
    sync  = &toggle (pre + "_sync", "SYNC", "cap");
    model = &combo (pre + "_model");
    level = &knob (pre + "_level", "VOL");
    tune  = &knob (pre + "_tune", "TUNE");
    pan   = &knob (pre + "_pan", "PAN");
    rate  = &knob (pre + "_rate", "RATE");
    rnd   = &randomButton ((Section) ((int) Section::Em1 + idx));
    addAndMakeVisible (info);
    info.setDotPitch (1.0f);
    startTimerHz (8);
}

void EmModuleTile::resized()
{
    const float w = (float) getWidth();
    place (*on, cx(), 41, 14);
    model->setBounds (5, 52, getWidth() - 10, 18);
    info.setBounds (5, 74, getWidth() - 10, 28);
    place (*level, cx(), 138, 44);
    place (*tune, cx() - 22, 202, 32); place (*pan, cx() + 22, 202, 32);
    place (*rate, cx(), 262, 40);
    sync->setBounds (5, 298, (int) (w * 0.5f) - 7, 16);
    rnd->setBounds ((int) (w * 0.5f) + 2, 298, (int) (w * 0.5f) - 7, 16);
}

void EmModuleTile::paintDecor (juce::Graphics& g) { title (g, "EM " + juce::String (idx + 1)); }

void EmModuleTile::timerCallback()
{
    const int m = (int) ctx.apvts.getRawParameterValue (pre + "_model")->load();
    const bool s = ctx.apvts.getRawParameterValue (pre + "_sync")->load() > 0.5f;
    const float r = ctx.apvts.getRawParameterValue (pre + "_rate")->load();
    const juce::String rateText = s ? juce::String (syncDivisionName (juce::jlimit (0, 11, (int) (r * 11.99f))))
                                    : juce::String (0.1f * std::pow (400.0f, r), 1) + "HZ";
    info.setLines ({ juce::String (emModelCategory (m)).substring (0, 10), rateText });
}

// ================================================================= Texture
TexturePanel::TexturePanel (UiContext& c) : Panel (c, Material::Bronze, false, 10)
{
    on = &toggle ("tex_on", "", "lamp");
    sync = &toggle ("tex_sync", "SYNC", "cap");
    rnd = &randomButton (Section::Texture);
    const char* gn[] { "EMF", "MAG", "COIL", "BURST", "XFMR", "FIELD" };
    for (int i = 0; i < 6; ++i) gen[(size_t) i] = &knob ("tex_g" + juce::String (i + 1), gn[i], true);
    const char* ids[] { "tex_freq", "tex_tune", "tex_harm", "tex_mod", "tex_width", "tex_dens", "tex_int", "tex_tex", "tex_vol" };
    const char* cap[] { "FREQ", "TUNE", "HARM", "MOD", "WIDTH", "DENS", "INT", "GRAIN", "VOL" };
    for (int i = 0; i < 9; ++i) macro[(size_t) i] = &knob (ids[i], cap[i]);
}

void TexturePanel::resized()
{
    place (*on, 18, 42, 14);
    sync->setBounds (32, 34, 42, 16);
    rnd->setBounds (getWidth() - 48, 34, 40, 16);
    for (int i = 0; i < 6; ++i) place (*gen[(size_t) i], col (i % 3, 3), 84.0f + 40.0f * (float) (i / 3), 28);
    for (int i = 0; i < 9; ++i) place (*macro[(size_t) i], col (i % 3, 3), 184.0f + 46.0f * (float) (i / 3), 34);
}

void TexturePanel::paintDecor (juce::Graphics& g)
{
    title (g, "TEXTURE");
    Draw::engraved (g, "GENERATORS", { 8, 56, (float) getWidth() - 16, 10 }, light, 7.4f);
    divider (g, 154, "FIELD SHAPING");
}

// ================================================================== Hybrid
HybridPanel::HybridPanel (UiContext& c) : Panel (c, Material::Bronze, false, 10)
{
    on = &toggle ("hyb_on", "", "lamp");
    rnd = &randomButton (Section::Hybrid);
    body = &combo ("hyb_body");
    const char* ids[] { "hyb_vol", "hyb_tune", "hyb_blend", "hyb_excite", "hyb_res", "hyb_damp", "hyb_mat", "hyb_size", "hyb_mod" };
    const char* cap[] { "VOL", "TUNE", "BLEND", "EXCITE", "RESON", "DAMP", "MATER", "SIZE", "MOD" };
    for (int i = 0; i < 9; ++i) k[(size_t) i] = &knob (ids[i], cap[i]);
    const char* e[] { "A", "D", "S", "R" };
    const char* eid[] { "hyb_a", "hyb_d", "hyb_s", "hyb_r" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (eid[i], e[i], true);
}

void HybridPanel::resized()
{
    place (*on, 18, 42, 14);
    rnd->setBounds (getWidth() - 48, 34, 40, 16);
    body->setBounds (6, 58, getWidth() - 12, 18);
    for (int i = 0; i < 9; ++i) place (*k[(size_t) i], col (i % 3, 3), 106.0f + 48.0f * (float) (i / 3), 34);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], col (i, 4), 262, 24);
}

void HybridPanel::paintDecor (juce::Graphics& g)
{
    title (g, "HYBRID PM");
    divider (g, 232, "EXCITER > BODY");
}

// ============================================================ EJCH master
EjchMasterPanel::EjchMasterPanel (UiContext& c) : Panel (c, Material::Aluminium, true, 10)
{
    rnd    = &randomButton (Section::EjchAll);
    morph  = &knob ("ejch_morph", "MORPH");
    spread = &knob ("ejch_spread", "SPREAD");
    vol    = &knob ("ejch_vol", "VOL");
    glide  = &toggle ("ejch_glide_on", "GLIDE", "lamp");
    gtime  = &knob ("ejch_glide_time", "SPEED");
    gpitch = &knob ("ejch_glide_pitch", "PITCH");
    const char* e[] { "A", "D", "S", "R" };
    const char* eid[] { "ejch_a", "ejch_d", "ejch_s", "ejch_r" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (eid[i], e[i], true);
    sOn   = &toggle ("self_on", "S-OSC", "cap");
    sSync = &toggle ("self_sync", "SYNC", "cap");
    sQnt  = &toggle ("self_quant", "QNT", "cap");
    sMidi = &toggle ("self_midi", "MIDI", "cap");
    freq  = &knob ("self_freq", "FREQ");
    rate  = &knob ("self_rate", "RATE", true);
    buildArpPage ("earp", true, false);
    buildLoopPage();
    startTimerHz (30);
}

void EjchMasterPanel::timerCallback()
{
    if (page != 2) return;
    const auto& lp = ctx.proc.looper();
    std::array<float, 32> cells {};
    for (int i = 0; i < 32; ++i) cells[(size_t) i] = lp.cells[(size_t) i].load();
    const int len = (int) ctx.apvts.getRawParameterValue ("loop_len")->load();
    const bool sync = ctx.apvts.getRawParameterValue ("loop_sync")->load() > 0.5f;
    loopMatrix.setState (cells, lp.position.load(), lp.state.load(), sync ? juce::String (loopLengthName (len)) : juce::String ("FREE"));
}

void EjchMasterPanel::resized()
{
    const int w = getWidth();
    rnd->setBounds (6, 34, 36, 16);
    layoutArpPage ({ 45, 34, 37, 16 });
    layoutLoopPage ({ 85, 34, 36, 16 });
    place (*morph, 40, 86, 50); place (*spread, (float) w - 28, 74, 32); place (*vol, (float) w - 28, 122, 32);
    place (*glide, 20, 168, 14); place (*gtime, 64, 166, 30); place (*gpitch, (float) w - 22, 166, 30);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], col (i, 4), 214, 24);
    const int bw = w / 2 - 9;
    sOn->setBounds (6, 250, bw, 15); sSync->setBounds (w / 2 + 3, 250, bw, 15);
    sQnt->setBounds (6, 268, bw, 15); sMidi->setBounds (w / 2 + 3, 268, bw, 15);
    place (*freq, col (0, 2), 306, 30); place (*rate, col (1, 2), 306, 26);
}

void EjchMasterPanel::paintHeader (juce::Graphics& g) { title (g, "EJCH MASTER", 13.0f, 11.5f); }

void EjchMasterPanel::paintDecor (juce::Graphics& g)
{
    divider (g, 236, "SELF-OSCILLATOR");
}

// ============================================================== ZED module
ZedModulePanel::ZedModulePanel (UiContext& c, int index) : Panel (c, Material::Graphite, false, 20), idx (index)
{
    zone = idx == 0 ? Palette::zoneOlive : (idx == 1 ? Palette::zoneRed : Palette::zoneCream);
    const auto pre = "z" + juce::String (idx + 1);
    on    = &toggle (pre + "_on", "", "lamp");
    osc1  = &toggle (pre + "_osc1", "OSC 1", "cap");
    osc2  = &toggle (pre + "_osc2", "OSC 2", "cap");
    rnd   = &randomButton ((Section) ((int) Section::Peak + idx));
    vol   = &knob (pre + "_vol", "VOL");
    tune  = &knob (pre + "_tune", "TUNE");
    glide = &knob (pre + "_glide", "GLIDE");
    gtime = &knob (pre + "_gtime", "TIME");
    cut   = &knob (pre + "_cut", "CUTOFF");
    res   = &knob (pre + "_res", "RESO");
    hpf   = &knob (pre + "_hpf", "HPF");
    envAmt= &knob (pre + "_env", "ENV");
    lpf24 = &toggle (pre + "_lpf24", "LPF 24", "cap");
    wave  = &knob (pre + "_wave", idx == 2 ? "PWM" : "WAVE");
    color = &knob (pre + "_color", idx == 0 ? "FM" : (idx == 1 ? "SYNC" : "SUB"));
    detune= &knob (pre + "_detune", "OSC2");
    const char* e[] { "A", "D", "S", "R" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (pre + "_" + juce::String (e[i]).toLowerCase(), e[i], true);
    if (idx == 2) chorus = &combo ("z3_chorus");
    addAndMakeVisible (info); assign (&info);
    buildArpPage ("z" + juce::String (idx + 1) + "arp", false, idx == 0);
    buildEditPage();
    info.onClick = [this] { showPresetMenu (ctx, bby::presets::Durmitor + idx, info, [this] { if (onBrowse) onBrowse (bby::presets::Durmitor + idx); }); };
    info.setTooltip ("Module preset (200 factory + 200 user) — click to choose");
    info.setDotPitch (1.0f);
    startTimerHz (8);
}

void ZedModulePanel::resized()
{
    const int w = getWidth();
    place (*on, 20, 48, 14);
    osc1->setBounds (34, 40, 46, 16); osc2->setBounds (83, 40, 46, 16);
    editButton.setBounds (132, 40, 38, 16);
    layoutArpPage ({ 173, 40, 36, 16 });
    rnd->setBounds (212, 40, w - 220, 16);
    layoutEditPage();
    if (chorus != nullptr) { info.setBounds (12, 62, w - 122, 20); chorus->setBounds (w - 104, 62, 92, 20); }
    else info.setBounds (12, 62, w - 24, 20);
    place (*vol, col (0, 4), 122, 46); place (*tune, col (1, 4), 122, 46); place (*glide, col (2, 4), 122, 46); place (*gtime, col (3, 4), 122, 46);
    place (*cut, col (0, 4), 186, 52); place (*res, col (1, 4), 186, 46); place (*hpf, col (2, 4), 186, 46); place (*envAmt, col (3, 4), 186, 46);
    place (*wave, col (0, 4), 250, 46); place (*color, col (1, 4), 250, 46); place (*detune, col (2, 4), 250, 46);
    lpf24->setBounds ((int) col (3, 4) - 26, 242, 52, 17);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], col (i, 4), 305, 34);
}

void ZedModulePanel::paintHeader (juce::Graphics& g)
{
    // painted cockpit-style zone band carrying the module name
    auto band = juce::Rectangle<float> (2.0f, 16.0f, (float) getWidth() - 4.0f, 18.0f);
    g.setColour (zone.withAlpha (0.92f)); g.fillRect (band);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawHorizontalLine ((int) band.getBottom(), band.getX(), band.getRight());
    g.setColour (juce::Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) band.getY(), band.getX(), band.getRight());
    g.setFont (Fonts::extraBold (15.0f).withExtraKerningFactor (0.12f));
    g.setColour (Palette::gaugeInk); g.drawText (zedDisplayName (idx), band, juce::Justification::centred, false);
}

void ZedModulePanel::paintDecor (juce::Graphics& g)
{
    g.setColour (zone.withAlpha (0.5f)); g.drawHorizontalLine (90, 10.0f, (float) getWidth() - 10.0f);
}

void ZedModulePanel::buildEditPage()
{
    const auto pre = "z" + juce::String (idx + 1);
    buildPage = 3;
    const juce::String o1[] { "_wave", "_o1oct", "_o1fine", "_o1lvl", "_noise" }, o2[] { "_o2wave", "_o2oct", "_o2fine", "_o2lvl", "_drive" };
    const char* c1[] { "WAVE 1", "OCT 1", "FINE 1", "LEVEL 1", "NOISE" };
    const char* c2[] { "WAVE 2", "OCT 2", "FINE 2", "LEVEL 2", "DRIVE" };
    for (int i = 0; i < 5; ++i) { edit.osc1[(size_t) i] = &knob (pre + o1[i], c1[i], i == 1); edit.osc2[(size_t) i] = &knob (pre + o2[i], c2[i], i == 1); }
    for (int l = 0; l < 2; ++l)
    {
        const auto lp = pre + "_l" + juce::String (l + 1);
        auto& L = edit.lfo[l];
        L.shape = &combo (lp + "shape"); L.sync = &toggle (lp + "sync", "SYNC", "cap"); L.div = &combo (lp + "div");
        L.dest = &combo (lp + "dest"); L.rate = &knob (lp + "rate", "RATE", true); L.amt = &knob (lp + "amt", "AMT");
    }
    const char* e[] { "A", "D", "S", "R" };
    for (int i = 0; i < 4; ++i) edit.menv[(size_t) i] = &knob (pre + "_me_" + juce::String (e[i]).toLowerCase(), e[i], true);
    edit.meDest = &combo (pre + "_medest");
    edit.meAmt = &knob (pre + "_meamt", "AMT");
    const juce::String pf[] { "_velamp", "_velcut", "_keytrk", "_spread" };
    const char* pc[] { "VEL AMP", "VEL CUT", "KEY TRK", "SPREAD" };
    for (int i = 0; i < 4; ++i) edit.perf[(size_t) i] = &knob (pre + pf[i], pc[i], true);
    buildPage = 0;
    addFlipButton (editButton, 3, "Advanced editing: oscillators, LFOs, mod envelope, velocity");
    setPage (0);
}

void ZedModulePanel::layoutEditPage()
{
    for (int i = 0; i < 5; ++i) { place (*edit.osc1[(size_t) i], col (i, 5), 84, 28); place (*edit.osc2[(size_t) i], col (i, 5), 128, 28); }
    for (int l = 0; l < 2; ++l)
    {
        const int y = 171 + 49 * l;
        auto& L = edit.lfo[l];
        L.shape->setBounds (8, y, 60, 15); L.sync->setBounds (72, y, 34, 15); L.div->setBounds (110, y, 52, 15);
        L.dest->setBounds (8, y + 18, 154, 15);
        place (*L.rate, 190, (float) y + 14, 26); place (*L.amt, 232, (float) y + 14, 26);
    }
    for (int i = 0; i < 4; ++i) place (*edit.menv[(size_t) i], 20.0f + 26.0f * (float) i, 278, 20);
    edit.meDest->setBounds (118, 271, 86, 15);
    place (*edit.meAmt, 232, 278, 24);
    for (int i = 0; i < 4; ++i) place (*edit.perf[(size_t) i], col (i, 4), 313, 20);
}

void ZedModulePanel::paintExtraPage (juce::Graphics& g, int)
{
    divider (g, 58, "OSCILLATORS");
    divider (g, 158, "LFO 1");
    divider (g, 207, "LFO 2");
    divider (g, 256, "MOD ENV  ·  VELOCITY  ·  KEY");
}

void ZedModulePanel::timerCallback()
{
    // preset selector line: current module preset + filter mode
    const auto pre = "z" + juce::String (idx + 1);
    const bool l24 = ctx.apvts.getRawParameterValue (pre + "_lpf24")->load() > 0.5f;
    const auto tag = juce::String (idx == 0 ? "SVF" : "LDR") + (l24 ? "24" : "12");
    const int maxName = chorus != nullptr ? 14 : 30;
    info.setLines ({ ctx.proc.presets.currentName (bby::presets::Durmitor + idx).toUpperCase().substring (0, maxName).paddedRight (' ', maxName) + " " + tag });
}

// ============================================================== ZED master
ZedMasterPanel::ZedMasterPanel (UiContext& c) : Panel (c, Material::Aluminium, true, 12)
{
    rnd    = &randomButton (Section::ZedAll);
    morph  = &knob ("zm_morph", "BLEND/MORPH");
    spread = &knob ("zm_spread", "SPREAD");
    vol    = &knob ("zm_vol", "VOL");
    glide  = &knob ("zm_glide", "GLIDE");
    const char* e[] { "A", "D", "S", "R" };
    const char* eid[] { "zm_a", "zm_d", "zm_s", "zm_r" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (eid[i], e[i], true);

    // ROUTE page
    buildPage = 4;
    addAndMakeVisible (diagram); assign (&diagram);
    const char* ids[] { "zr_12", "zr_13", "zr_21", "zr_23", "zr_31", "zr_32" };
    const char* cap[] { "D > L", "D > P", "L > D", "L > P", "P > D", "P > L" };
    for (int i = 0; i < 6; ++i) links[(size_t) i] = &knob (ids[i], cap[i], true);
    const char* oc[] { "D OUT", "L OUT", "P OUT" };
    for (int m = 0; m < 3; ++m) outs[(size_t) m] = &toggle ("zr_out" + juce::String (m + 1), oc[m], "cap");
    buildPage = 0;
    addFlipButton (routeButton, 4, "Serial / parallel routing between the three ZED modules");
    setPage (0);
    startTimerHz (15);
}

void ZedMasterPanel::timerCallback()
{
    if (page != 4) return;
    float L[3][3] {}; bool o[3] {};
    for (int a = 0; a < 3; ++a)
    {
        o[a] = ctx.apvts.getRawParameterValue ("zr_out" + juce::String (a + 1))->load() > 0.5f;
        for (int b = 0; b < 3; ++b)
            if (a != b) L[a][b] = ctx.apvts.getRawParameterValue ("zr_" + juce::String (a + 1) + juce::String (b + 1))->load();
    }
    diagram.setState (L, ctx.proc.zed().activeLinks.load(), ctx.proc.zed().droppedLinks.load(), o);
}

void ZedMasterPanel::paintExtraPage (juce::Graphics& g, int)
{
    divider (g, 58, "SIGNAL ROUTING");
    divider (g, 288, "D DURMITOR  L LOVCEN  P PROKLETIJE");
}

void ZedMasterPanel::resized()
{
    const int w = getWidth();
    rnd->setBounds (6, 34, 40, 16);
    routeButton.setBounds (w - 62, 34, 54, 16);
    diagram.setBounds (8, 68, w - 16, 118);
    for (int i = 0; i < 6; ++i) place (*links[(size_t) i], col (i % 3, 3), 208.0f + 40.0f * (float) (i / 3), 26);
    const int third = (w - 16 - 8) / 3;
    for (int m = 0; m < 3; ++m) outs[(size_t) m]->setBounds (8 + m * (third + 4), 270, third, 15);
    place (*morph, cx(), 102, 58);
    place (*spread, col (0, 3), 184, 34); place (*vol, col (1, 3), 184, 34); place (*glide, col (2, 3), 184, 34);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], col (i, 4), 262, 28);
}

void ZedMasterPanel::paintHeader (juce::Graphics& g) { title (g, "ZED MASTER"); }

void ZedMasterPanel::paintDecor (juce::Graphics& g)
{
    // morph destinations around the big knob
    Draw::engraved (g, zedDisplayName (1), { cx() - 34.0f, 62, 68, 9 }, true, 6.8f);
    Draw::engraved (g, zedDisplayName (0), { 2.0f, 110, 52, 9 }, true, 6.4f);
    Draw::engraved (g, zedDisplayName (2), { (float) getWidth() - 56.0f, 110, 54, 9 }, true, 6.4f);
    divider (g, 222, "MASTER CONTOUR");
}

// ================================================================ PERFORM
PerformModule::PerformModule (UiContext& c) : Panel (c, Material::Anthracite, false, 12)
{
    makerMark = false;     // this module carries the large fiftyONE³ mark
    target = &combo ("g_ribbon_target");
    bend = &knob ("g_bend", "BEND", true);
    addAndMakeVisible (ribbon);
    ribbonAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ctx.apvts, "g_ribbon", ribbon);
    ribbon.setDoubleClickReturnValue (true, 0.5);
    ribbon.getProperties().set ("paramId", "g_ribbon");   // right-click → MIDI LEARN (for controllers without a ribbon)
    ribbon.onValueChange = [this] { if (ctx.onTouch) ctx.onTouch ("RIBBON " + target->getText(), juce::String (ribbon.getValue() * 2.0 - 1.0, 2)); };
    // pitch / filter / morph spring back to centre like a hardware ribbon; glide / modulation hold
    target->onChange = [this] { const int i = target->getSelectedItemIndex(); ribbon.springBack = i == 0 || i == 2 || i == 4; };
    globalRnd = buttons.add (new CapButton ("RANDOM", Palette::zoneRed));
    globalRnd->onClick = [this] { ctx.proc.randomize (Section::Global); if (ctx.onTouch) ctx.onTouch ("GLOBAL RANDOM", "ALL MODULES"); };
    addAndMakeVisible (globalRnd);
    target->onChange();
}

void PerformModule::resized()
{
    const int w = getWidth();
    ribbon.setBounds (14, 40, 40, 252);
    target->setBounds (62, 52, w - 70, 18);
    place (*bend, 62.0f + (float) (w - 70) * 0.5f, 120, 40);
    globalRnd->setBounds (62, 170, w - 70, 26);
}

void PerformModule::paintDecor (juce::Graphics& g)
{
    title (g, "PERFORM");
    const float colX = 62.0f, colW = (float) getWidth() - 70.0f;
    Draw::engraved (g, "RIBBON", { 10, 296, 48, 10 }, light, 8.0f);
    Draw::engraved (g, "TARGET", { colX, 72, colW, 10 }, light, 7.6f);
    Draw::engraved (g, "GLOBAL", { colX, 198, colW, 10 }, light, 7.6f);

    // fiftyONE³ — Montserrat, lower-right corner of the instrument
    const auto r = juce::Rectangle<float> (colX, 302, colW + 2.0f, 26);
    auto fl = Fonts::light (17.0f), fb = Fonts::extraBold (17.0f);
    const float wa = juce::GlyphArrangement::getStringWidth (fl, "fifty");
    const float wb = juce::GlyphArrangement::getStringWidth (fb, "ONE");
    const float x = r.getRight() - wa - wb - 7.0f;
    g.setColour (light ? Palette::engraveDark : Palette::engraveLight);
    g.setFont (fl); g.drawText ("fifty", juce::Rectangle<float> (x, r.getY(), wa + 2, r.getHeight()), juce::Justification::centredLeft, false);
    g.setFont (fb); g.drawText ("ONE", juce::Rectangle<float> (x + wa, r.getY(), wb + 2, r.getHeight()), juce::Justification::centredLeft, false);
    g.setFont (Fonts::semiBold (10.0f));
    g.drawText (juce::String::fromUTF8 ("\xc2\xb3"), juce::Rectangle<float> (x + wa + wb + 1, r.getY() - 5, 8, r.getHeight()), juce::Justification::centredLeft, false);
}
} // namespace bby::ui
