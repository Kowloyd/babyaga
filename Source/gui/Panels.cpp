// BABYAGA — Panels.cpp
#include "Panels.h"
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
    s->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    s->setMouseDragSensitivity (220);
    s->setPopupDisplayEnabled (false, false, nullptr);
    addAndMakeVisible (s);
    sAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (ctx.apvts, id, *s));
    if (auto* p = ctx.apvts.getParameter (id))
    {
        s->setTooltip (p->getName (64));
        s->onValueChange = [this, s, p] { if (ctx.onTouch) ctx.onTouch (p->getName (32), p->getCurrentValueAsText()); juce::ignoreUnused (s); };
        s->setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
    captions[s] = caption;
    return *s;
}

juce::ToggleButton& Panel::toggle (const juce::String& id, const juce::String& text, const juce::String& style)
{
    auto* b = toggles.add (new juce::ToggleButton (text));
    b->getProperties().set ("style", style);
    addAndMakeVisible (b);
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
    addAndMakeVisible (c);
    cAtt.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (ctx.apvts, id, *c));
    return *c;
}

CapButton& Panel::randomButton (Section s, juce::Colour ring)
{
    auto* b = buttons.add (new CapButton ("RND", ring));
    b->setTooltip ("Randomise (musical ranges)");
    b->onClick = [this, s] { ctx.proc.randomize (s); if (ctx.onTouch) ctx.onTouch ("RANDOM", "NEW SETTINGS"); };
    addAndMakeVisible (b);
    return *b;
}

void Panel::place (juce::Component& c, float cx, float cy, float d)
{
    c.setBounds (juce::Rectangle<float> (cx - d * 0.5f, cy - d * 0.5f, d, d).toNearestInt());
}

void Panel::paintPlate (juce::Graphics& g) { Draw::plate (g, getLocalBounds().toFloat().reduced (0.5f), material, true); }

void Panel::title (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, float h)
{
    g.setFont (Fonts::extraBold (h * 1.2f).withExtraKerningFactor (0.1f));
    g.setColour (light ? juce::Colours::white.withAlpha (0.7f) : juce::Colours::black.withAlpha (0.7f));
    g.drawText (t, r.translated (0, light ? 0.7f : -0.7f), juce::Justification::centredLeft, false);
    g.setColour (light ? Palette::engraveDark : Palette::engraveLight);
    g.drawText (t, r, juce::Justification::centredLeft, false);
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
    paintDecor (g);
}

// =============================================================== EM module
EmModuleTile::EmModuleTile (UiContext& c, int index) : Panel (c, Material::Anthracite, false), idx (index)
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
    info.setDotPitch (1.05f);
    startTimerHz (8);
}

void EmModuleTile::resized()
{
    place (*on, 22, 17, 16);
    sync->setBounds (98, 9, 30, 15);
    rnd->setBounds (131, 9, 27, 15);
    model->setBounds (12, 29, 148, 18);
    const float y = 76, d = 42;
    place (*level, 31, y, d); place (*tune, 67, y, d); place (*pan, 105, y, d); place (*rate, 141, y, d);
    info.setBounds (12, 112, 148, 18);
}

void EmModuleTile::paintDecor (juce::Graphics& g)
{
    title (g, "EM " + juce::String (idx + 1), { 34, 9, 60, 15 }, 10.5f);
}

void EmModuleTile::timerCallback()
{
    const int m = (int) ctx.apvts.getRawParameterValue (pre + "_model")->load();
    const bool s = ctx.apvts.getRawParameterValue (pre + "_sync")->load() > 0.5f;
    const float r = ctx.apvts.getRawParameterValue (pre + "_rate")->load();
    const juce::String rateText = s ? juce::String (syncDivisionName (juce::jlimit (0, 11, (int) (r * 11.99f))))
                                    : juce::String (0.1f * std::pow (400.0f, r), 1) + "HZ";
    info.setLines ({ juce::String (emModelCategory (m)).substring (0, 12).paddedRight (' ', 13) + rateText });
}

// ================================================================= Texture
TexturePanel::TexturePanel (UiContext& c) : Panel (c, Material::Bronze, false)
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
    place (*on, 22, 17, 16);
    rnd->setBounds (139, 9, 27, 15);
    sync->setBounds (134, 31, 32, 14);
    const float cx[] { 32, 89, 146 };
    for (int i = 0; i < 6; ++i) place (*gen[(size_t) i], cx[i % 3], 66.0f + 40.0f * (float) (i / 3), 32);
    for (int i = 0; i < 9; ++i) place (*macro[(size_t) i], cx[i % 3], 162.0f + 50.0f * (float) (i / 3), 40);
}

void TexturePanel::paintDecor (juce::Graphics& g)
{
    title (g, "EM TEXTURE", { 34, 9, 100, 15 });
    Draw::engraved (g, "GENERATORS", { 14, 31, 100, 14 }, false, 8.0f, juce::Justification::centredLeft);
    g.setColour (Palette::engraveLight.withAlpha (0.25f));
    g.drawHorizontalLine (134, 14.0f, (float) getWidth() - 14.0f);
    Draw::engraved (g, "FIELD SHAPING", { 14, 134, 100, 10 }, false, 7.6f, juce::Justification::centredLeft);
}

// ================================================================== Hybrid
HybridPanel::HybridPanel (UiContext& c) : Panel (c, Material::Bronze, false)
{
    on = &toggle ("hyb_on", "", "lamp");
    rnd = &randomButton (Section::Hybrid);
    body = &combo ("hyb_body");
    const char* ids[] { "hyb_vol", "hyb_tune", "hyb_blend", "hyb_excite", "hyb_res", "hyb_damp", "hyb_mat", "hyb_size", "hyb_mod" };
    const char* cap[] { "VOL", "TUNE", "BLEND", "EXCITE", "RESON", "DAMPING", "MATERIAL", "SIZE", "MOD" };
    for (int i = 0; i < 9; ++i) k[(size_t) i] = &knob (ids[i], cap[i]);
    const char* e[] { "A", "D", "S", "R" };
    const char* eid[] { "hyb_a", "hyb_d", "hyb_s", "hyb_r" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (eid[i], e[i], true);
}

void HybridPanel::resized()
{
    place (*on, 22, 17, 16);
    rnd->setBounds (139, 9, 27, 15);
    body->setBounds (12, 30, 154, 18);
    const float cx[] { 32, 89, 146 };
    for (int i = 0; i < 9; ++i) place (*k[(size_t) i], cx[i % 3], 80.0f + 52.0f * (float) (i / 3), 40);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], 26.0f + 42.0f * (float) i, 264, 30);
}

void HybridPanel::paintDecor (juce::Graphics& g)
{
    title (g, "HYBRID PM", { 34, 9, 100, 15 });
    g.setColour (Palette::engraveLight.withAlpha (0.25f));
    g.drawHorizontalLine (236, 14.0f, (float) getWidth() - 14.0f);
    Draw::engraved (g, "EM EXCITER  >  BODY  ·  ENVELOPE", { 14, 236, 150, 10 }, false, 7.2f, juce::Justification::centredLeft);
}

// ============================================================ EJCH master
EjchMasterPanel::EjchMasterPanel (UiContext& c) : Panel (c, Material::Aluminium, true)
{
    rnd    = &randomButton (Section::EjchAll);
    morph  = &knob ("ejch_morph", "BLEND/MORPH");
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
}

void EjchMasterPanel::resized()
{
    rnd->setBounds (124, 9, 27, 15);
    place (*morph, 38, 62, 54); place (*spread, 92, 64, 38); place (*vol, 136, 64, 38);
    place (*glide, 38, 124, 16); place (*gtime, 92, 124, 36); place (*gpitch, 136, 124, 36);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], 22.0f + 40.0f * (float) i, 178, 28);
    sOn->setBounds (12, 222, 34, 15); sSync->setBounds (49, 222, 34, 15); sQnt->setBounds (86, 222, 34, 15); sMidi->setBounds (123, 222, 31, 15);
    place (*freq, 52, 270, 40); place (*rate, 114, 272, 32);
}

void EjchMasterPanel::paintDecor (juce::Graphics& g)
{
    title (g, "EJCH MASTER", { 14, 9, 108, 15 });
    g.setColour (Palette::engraveDark.withAlpha (0.35f));
    g.drawHorizontalLine (204, 12.0f, (float) getWidth() - 12.0f);
    Draw::engraved (g, "SELF-OSCILLATOR", { 12, 206, 140, 12 }, true, 8.2f, juce::Justification::centredLeft);
}

// ============================================================== ZED module
ZedModulePanel::ZedModulePanel (UiContext& c, int index) : Panel (c, Material::Graphite, false), idx (index)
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
    addAndMakeVisible (meter);
    addAndMakeVisible (info);
    info.setDotPitch (1.05f);
    startTimerHz (30);
}

void ZedModulePanel::resized()
{
    // zone frame occupies the outer 5 px; plate inside
    place (*on, 24, 22, 16);
    osc1->setBounds (128, 14, 36, 16); osc2->setBounds (167, 14, 36, 16); rnd->setBounds (210, 14, 30, 16);
    meter.setBounds (16, 38, 104, 64);
    place (*vol, 142, 60, 36); place (*tune, 178, 60, 36); place (*glide, 214, 60, 36); place (*gtime, 250, 60, 36);
    place (*cut, 34, 132, 40); place (*res, 78, 132, 36); place (*hpf, 118, 132, 36); place (*envAmt, 158, 132, 36);
    lpf24->setBounds (196, 125, 50, 16);
    place (*wave, 34, 184, 36); place (*color, 74, 184, 36); place (*detune, 114, 184, 36);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], 156.0f + 30.0f * (float) i, 184, 28);
    if (chorus != nullptr) { info.setBounds (16, 222, 150, 17); chorus->setBounds (172, 222, 92, 17); }
    else info.setBounds (16, 222, 248, 17);
}

void ZedModulePanel::paint (juce::Graphics& g)
{
    Draw::zoneFrame (g, getLocalBounds().toFloat(), zone);
    Draw::plate (g, getLocalBounds().toFloat().reduced (5.0f), Material::Graphite, true);
    for (auto& [comp, text] : captions)
    {
        if (! comp->isVisible() || text.isEmpty()) continue;
        auto b = comp->getBounds().toFloat();
        Draw::engraved (g, text, { b.getCentreX() - 32.0f, b.getBottom() - 1.0f, 64.0f, 10.0f }, false, 8.4f);
    }
    paintDecor (g);
}

void ZedModulePanel::paintDecor (juce::Graphics& g)
{
    title (g, zedModuleName (idx), { 38, 14, 90, 16 }, 14.0f);
    g.setColour (zone.withAlpha (0.55f));
    g.drawHorizontalLine (108, 16.0f, (float) getWidth() - 16.0f);
    Draw::engraved (g, "FILTER", { 196, 108, 60, 12 }, false, 7.6f, juce::Justification::centredLeft);
}

void ZedModulePanel::timerCallback()
{
    meter.setLevel (ctx.proc.zedLevel[idx].load() * 2.0f);
    static const char* osc[] { "MORPH+FM", "SAW/PULSE+SYNC", "DCO+SUB" };
    const auto pre = "z" + juce::String (idx + 1);
    const bool l24 = ctx.apvts.getRawParameterValue (pre + "_lpf24")->load() > 0.5f;
    info.setLines ({ juce::String (osc[idx]) + (idx == 2 ? juce::String() : "  " + juce::String (l24 ? "24DB" : "12DB") + (idx == 0 ? " SVF" : " LADDER")) });
}

// ============================================================== ZED master
ZedMasterPanel::ZedMasterPanel (UiContext& c) : Panel (c, Material::Aluminium, true)
{
    rnd    = &randomButton (Section::ZedAll);
    morph  = &knob ("zm_morph", "BLEND/MORPH");
    spread = &knob ("zm_spread", "SPREAD");
    vol    = &knob ("zm_vol", "VOL");
    glide  = &knob ("zm_glide", "GLIDE");
    const char* e[] { "A", "D", "S", "R" };
    const char* eid[] { "zm_a", "zm_d", "zm_s", "zm_r" };
    for (int i = 0; i < 4; ++i) env[(size_t) i] = &knob (eid[i], e[i], true);
}

void ZedMasterPanel::resized()
{
    rnd->setBounds (166, 9, 28, 15);
    place (*morph, 50, 74, 60); place (*spread, 128, 70, 38); place (*vol, 172, 70, 38);
    place (*glide, 150, 132, 36);
    for (int i = 0; i < 4; ++i) place (*env[(size_t) i], 32.0f + 48.0f * (float) i, 200, 32);
}

void ZedMasterPanel::paintDecor (juce::Graphics& g)
{
    title (g, "ZED MASTER", { 14, 9, 120, 15 });
    // morph destination legend around the big knob
    Draw::engraved (g, "PEAK", { 0, 95, 40, 9 }, true, 6.8f);
    Draw::engraved (g, "PROPHET", { 30, 34, 40, 9 }, true, 6.8f);
    Draw::engraved (g, "JUNO", { 62, 95, 40, 9 }, true, 6.8f);
    g.setColour (Palette::engraveDark.withAlpha (0.35f));
    g.drawHorizontalLine (168, 12.0f, (float) getWidth() - 12.0f);
    Draw::engraved (g, "MASTER CONTOUR", { 12, 170, 140, 12 }, true, 8.0f, juce::Justification::centredLeft);
}

// ================================================================== Header
HeaderBar::HeaderBar (UiContext& c) : Panel (c, Material::Aluminium, true)
{
    addAndMakeVisible (display);
    display.setDotPitch (1.75f);
    addAndMakeVisible (outMeter);
    ejchOn = &toggle ("g_ejch_on", "EJCH", "bat");
    zedOn  = &toggle ("g_zed_on", "ZED", "bat");
    master = &knob ("g_vol", "MASTER");
    scale.addItemList ({ "50%", "75%", "100%", "125%", "150%" }, 1);
    scale.setTooltip ("Interface scale");
    scale.onChange = [this] { if (onScale) onScale (0.25f + 0.25f * (float) scale.getSelectedId()); };
    addAndMakeVisible (scale);
    startTimerHz (30);
}

void HeaderBar::resized()
{
    display.setBounds (330, 9, 372, 42);
    place (*ejchOn, 730, 24, 30); place (*zedOn, 768, 24, 30);
    outMeter.setBounds (800, 6, 84, 48);
    place (*master, 916, 24, 40);
    scale.setBounds (978, 16, 96, 18);
}

void HeaderBar::paintPlate (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::plate (g, r, Material::Aluminium, false, 0.0f);
}

void HeaderBar::paintDecor (juce::Graphics& g)
{
    // BABYAGA — Montserrat ExtraBold, embossed into the aluminium
    const auto logo = juce::Rectangle<float> (18, 1, 300, 40);
    g.setFont (Fonts::extraBold (39.0f).withExtraKerningFactor (0.03f));
    g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawText ("BABYAGA", logo.translated (0, 1.0f), juce::Justification::centredLeft, false);
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawText ("BABYAGA", logo.translated (0, -0.8f), juce::Justification::centredLeft, false);
    g.setColour (Palette::engraveDark); g.drawText ("BABYAGA", logo, juce::Justification::centredLeft, false);
    g.setFont (Fonts::thin (10.5f).withExtraKerningFactor (0.42f));
    g.setColour (Palette::engraveDark.withAlpha (0.9f));
    g.drawText ("EMF POLYPHONIC SYNTH", juce::Rectangle<float> (22, 39, 290, 12), juce::Justification::centredLeft, false);
    Draw::engraved (g, "UI SCALE", { 978, 36, 96, 10 }, true, 8.0f);
    Draw::screw (g, { 8, 8 }, 3.2f); Draw::screw (g, { 8, (float) getHeight() - 8 }, 3.2f);
    Draw::screw (g, { (float) getWidth() - 8, 8 }, 3.2f); Draw::screw (g, { (float) getWidth() - 8, (float) getHeight() - 8 }, 3.2f);
}

void HeaderBar::showParameter (const juce::String& name, const juce::String& value)
{
    lastName = name.toUpperCase(); lastValue = value.toUpperCase(); touchHold = 60;
}

void HeaderBar::timerCallback()
{
    outMeter.setLevel (ctx.proc.ejchLevel.load());
    const auto bpm = juce::String (ctx.proc.hostBpm.load(), 1);
    const auto status = "BPM " + bpm + (ctx.proc.hostPlaying.load() ? "  PLAY" : "  STOP") + "   VOICES " + juce::String (ctx.proc.activeVoices.load()).paddedLeft ('0', 2);
    if (touchHold > 0) { --touchHold; display.setLines ({ lastName.substring (0, 34), "> " + lastValue.substring (0, 32) }); }
    else display.setLines ({ "BABYAGA  FIFTYONE3  V0.2", status });
}

// ================================================================== Footer
FooterBar::FooterBar (UiContext& c) : Panel (c, Material::Aluminium, true)
{
    target = &combo ("g_ribbon_target");
    bend = &knob ("g_bend", "BEND", true);
    addAndMakeVisible (ribbon);
    ribbonAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ctx.apvts, "g_ribbon", ribbon);
    ribbon.setDoubleClickReturnValue (true, 0.5);
    ribbon.onValueChange = [this] { if (ctx.onTouch) ctx.onTouch ("RIBBON " + target->getText(), juce::String (ribbon.getValue() * 2.0 - 1.0, 2)); };
    // pitch/filter/morph ribbons spring back to centre like a hardware ribbon; glide/modulation hold
    target->onChange = [this] { ribbon.springBack = target->getSelectedItemIndex() == 0 || target->getSelectedItemIndex() == 2 || target->getSelectedItemIndex() == 4; };
    globalRnd = buttons.add (new CapButton ("GLOBAL RANDOM", Palette::zoneRed));
    globalRnd->onClick = [this] { ctx.proc.randomize (Section::Global); if (ctx.onTouch) ctx.onTouch ("GLOBAL RANDOM", "ALL MODULES"); };
    addAndMakeVisible (globalRnd);
    target->onChange();
}

void FooterBar::resized()
{
    target->setBounds (78, 14, 104, 18);
    ribbon.setBounds (192, 8, 512, 30);
    place (*bend, 730, 20, 28);
    globalRnd->setBounds (760, 11, 128, 24);
}

void FooterBar::paintPlate (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    Draw::plate (g, r, Material::Aluminium, false, 0.0f);
    Draw::reliefTread (g, r.reduced (0, 3), 0.07f);     // raised diamond-tread relief band
}

void FooterBar::paintDecor (juce::Graphics& g)
{
    Draw::engraved (g, "RIBBON", { 18, 13, 60, 20 }, true, 9.5f, juce::Justification::centredLeft);
    // fiftyONE³ — Montserrat, lower-right corner
    const auto r = juce::Rectangle<float> ((float) getWidth() - 200.0f, 6, 186, 34);
    g.setFont (Fonts::light (27.0f));
    const juce::String a ("fifty"), b ("ONE");
    const float wa = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), a);
    auto f2 = Fonts::extraBold (27.0f);
    const float wb = juce::GlyphArrangement::getStringWidth (f2, b);
    const float x = r.getRight() - wa - wb - 10.0f;
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.drawText (a, juce::Rectangle<float> (x, r.getY() + 1, wa + 2, r.getHeight()), juce::Justification::centredLeft, false);
    g.setColour (Palette::engraveDark);
    g.drawText (a, juce::Rectangle<float> (x, r.getY(), wa + 2, r.getHeight()), juce::Justification::centredLeft, false);
    g.setFont (f2);
    g.drawText (b, juce::Rectangle<float> (x + wa, r.getY(), wb + 2, r.getHeight()), juce::Justification::centredLeft, false);
    g.setFont (Fonts::semiBold (14.0f));
    g.drawText (juce::String::fromUTF8 ("\xc2\xb3"), juce::Rectangle<float> (x + wa + wb + 1, r.getY() - 6, 12, r.getHeight()), juce::Justification::centredLeft, false);
    Draw::screw (g, { 8, 8 }, 3.2f); Draw::screw (g, { 8, (float) getHeight() - 8 }, 3.2f);
}
} // namespace bby::ui
