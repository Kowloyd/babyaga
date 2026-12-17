// BABYAGA — FxPanel.cpp
#include "FxPanel.h"
#include "plugin/FxPresets.h"

namespace bby::ui
{
namespace
{
const bby::fxpresets::Preset* presetTable (int fx)
{
    switch (fx)
    {
        case 0: return bby::fxpresets::delay;
        case 1: return bby::fxpresets::reverb;
        case 2: return bby::fxpresets::distortion;
        default: return bby::fxpresets::saturation;
    }
}
}

// ================================================================= FxModule
FxModule::FxModule (UiContext& c, Material m, int widthHp, const juce::String& title, const juce::String& onId, int effectIndex)
    : Panel (c, m, m == Material::Aluminium, widthHp), name (title), fx (effectIndex)
{
    on = &toggle (onId, "", "lamp");
    const auto* table = presetTable (fx);
    for (int i = 0; i < 5; ++i) preset.addItem (table[i].name, i + 1);
    preset.setTextWhenNothingSelected ("PRESET");
    preset.setTooltip ("Factory presets");
    preset.onChange = [this]
    {
        const int i = preset.getSelectedItemIndex();
        if (i < 0) return;
        for (const auto& [id, value] : presetTable (fx)[i].values)
            if (auto* p = ctx.apvts.getParameter (id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (value));
                p->endChangeGesture();
            }
        if (ctx.onTouch) ctx.onTouch (name + " PRESET", preset.getText());
    };
    addAndMakeVisible (preset);
}

void FxModule::layoutHeader()
{
    place (*on, 20, 43, 14);
    preset.setBounds (34, 34, getWidth() - 42, 18);
}

void FxModule::paintDecor (juce::Graphics& g) { title (g, name); paintBody (g); }

// =============================================================== FX SENDS
FxSendsModule::FxSendsModule (UiContext& c) : Panel (c, Material::Aluminium, true, 12)
{
    mode = &combo ("fx_mode");
    const char* fx[] { "dly", "rev", "dist", "sat" };
    const char* cap[] { "DLY", "REV", "DIST", "SAT" };
    for (int i = 0; i < 4; ++i)
    {
        e[(size_t) i] = &knob (juce::String ("fxs_e_") + fx[i], cap[i], true);
        z[(size_t) i] = &knob (juce::String ("fxs_z_") + fx[i], cap[i], true);
    }
}

void FxSendsModule::resized()
{
    mode->setBounds (8, 50, getWidth() - 16, 18);
    for (int i = 0; i < 4; ++i) { place (*e[(size_t) i], col (i, 4), 112, 30); place (*z[(size_t) i], col (i, 4), 182, 30); }
}

void FxSendsModule::paintDecor (juce::Graphics& g)
{
    title (g, "FX SENDS");
    Draw::engraved (g, "ROUTING", { 8, 38, (float) getWidth() - 16, 10 }, true, 7.4f);
    divider (g, 82, "ENGINE ONE  EJCH");
    divider (g, 152, "ENGINE TWO  ZED");
    divider (g, 224, "INSERT ORDER");
    Draw::engraved (g, "DIST > SAT > DLY > REV", { 8, 240, (float) getWidth() - 16, 10 }, true, 7.4f);
    Draw::engraved (g, "SEND: PARALLEL RETURNS", { 8, 256, (float) getWidth() - 16, 10 }, true, 7.0f);
}

// ================================================================== DELAY
DelayModule::DelayModule (UiContext& c) : FxModule (c, Material::Anthracite, 18, "DELAY", "dly_on", 0)
{
    mode = &combo ("dly_mode");
    sync = &toggle ("dly_sync", "SYNC", "cap");
    div = &combo ("dly_div");
    const char* ids[] { "dly_time", "dly_fb", "dly_mix", "dly_width", "dly_lowcut", "dly_highcut", "dly_moddepth", "dly_modrate" };
    const char* cap[] { "TIME", "FEEDBACK", "MIX", "WIDTH", "LOW CUT", "HIGH CUT", "MOD DEPTH", "MOD RATE" };
    for (int i = 0; i < 8; ++i) k[(size_t) i] = &knob (ids[i], cap[i], i >= 4);
}

void DelayModule::resized()
{
    layoutHeader();
    const int w = getWidth();
    mode->setBounds (8, 74, w / 2 - 12, 18);
    sync->setBounds (w / 2 + 2, 74, 40, 18);
    div->setBounds (w / 2 + 46, 74, w / 2 - 54, 18);
    place (*k[0], col (0, 4), 140, 48);
    for (int i = 1; i < 4; ++i) place (*k[(size_t) i], col (i, 4), 140, 40);
    for (int i = 4; i < 8; ++i) place (*k[(size_t) i], col (i - 4, 4), 222, 34);
}

void DelayModule::paintBody (juce::Graphics& g)
{
    const float w = (float) getWidth();
    Draw::engraved (g, "STEREO MODE", { 8, 63, w / 2 - 12, 10 }, false, 7.2f, juce::Justification::centredLeft);
    Draw::engraved (g, "DIVISION (SYNC)", { w / 2 + 46, 63, w / 2 - 54, 10 }, false, 7.2f, juce::Justification::centredLeft);
    divider (g, 186, "FEEDBACK FILTER  ·  MODULATION");
}

// ================================================================= REVERB
ReverbModule::ReverbModule (UiContext& c) : FxModule (c, Material::Bronze, 20, "REVERB", "rev_on", 1)
{
    const char* ids[] { "rev_decay", "rev_predelay", "rev_size", "rev_mix", "rev_damp", "rev_diff", "rev_width", "rev_er", "rev_lowcut", "rev_highcut" };
    const char* cap[] { "DECAY", "PRE-DELAY", "SIZE", "MIX", "DAMPING", "DIFFUSION", "WIDTH", "EARLY REF", "LOW CUT", "HIGH CUT" };
    for (int i = 0; i < 10; ++i) k[(size_t) i] = &knob (ids[i], cap[i], i >= 8);
}

void ReverbModule::resized()
{
    layoutHeader();
    for (int i = 0; i < 4; ++i) place (*k[(size_t) i], col (i, 4), 100, i == 0 ? 48 : 40);
    for (int i = 4; i < 8; ++i) place (*k[(size_t) i], col (i - 4, 4), 168, 38);
    place (*k[8], col (1, 4), 236, 34); place (*k[9], col (2, 4), 236, 34);
}

// ============================================================= DISTORTION
DistortionModule::DistortionModule (UiContext& c) : FxModule (c, Material::Graphite, 17, "DISTORTION", "dist_on", 2)
{
    mode = &combo ("dist_mode");
    const char* ids[] { "dist_drive", "dist_tone", "dist_char", "dist_sym", "dist_mix", "dist_out" };
    const char* cap[] { "DRIVE", "TONE", "CHARACTER", "SYMMETRY", "MIX", "OUTPUT" };
    for (int i = 0; i < 6; ++i) k[(size_t) i] = &knob (ids[i], cap[i]);
}

void DistortionModule::resized()
{
    layoutHeader();
    mode->setBounds (8, 66, getWidth() - 16, 18);
    place (*k[0], col (0, 3), 132, 52); place (*k[1], col (1, 3), 132, 40); place (*k[2], col (2, 3), 132, 40);
    for (int i = 3; i < 6; ++i) place (*k[(size_t) i], col (i - 3, 3), 210, 40);
}

// ============================================================= SATURATION
SaturationModule::SaturationModule (UiContext& c) : FxModule (c, Material::Anthracite, 17, "SATURATION", "sat_on", 3)
{
    const char* ids[] { "sat_drive", "sat_warmth", "sat_harm", "sat_bias", "sat_tone", "sat_mix", "sat_out" };
    const char* cap[] { "DRIVE", "WARMTH", "HARMONICS", "BIAS", "TONE", "MIX", "OUTPUT" };
    for (int i = 0; i < 7; ++i) k[(size_t) i] = &knob (ids[i], cap[i]);
}

void SaturationModule::resized()
{
    layoutHeader();
    place (*k[0], col (0, 3), 104, 52); place (*k[1], col (1, 3), 104, 40); place (*k[2], col (2, 3), 104, 40);
    place (*k[3], col (0, 3), 176, 40); place (*k[4], col (1, 3), 176, 40); place (*k[5], col (2, 3), 176, 40);
    place (*k[6], col (1, 3), 244, 40);
}

// ================================================================ FxPanel
FxPanel::FxPanel (UiContext& c) : sends (c), delay (c), reverb (c), dist (c), sat (c)
{
    for (juce::Component* m : { (juce::Component*) &sends, (juce::Component*) &delay, (juce::Component*) &reverb, (juce::Component*) &dist, (juce::Component*) &sat })
        addAndMakeVisible (m);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void FxPanel::resized()
{
    const float side = 14.0f, hp = (1100.0f - 2.0f * side) / 84.0f;
    const int y = 214, h = 360;
    rackArea = { 0, y - 40, 1100, h + 56 };
    float x = side;
    for (auto [m, w] : { std::pair<Panel*, int> { &sends, 12 }, { &delay, 18 }, { &reverb, 20 }, { &dist, 17 }, { &sat, 17 } })
    {
        m->setBounds (juce::Rectangle<float> (x, (float) y, hp * (float) w - 1.0f, (float) h).toNearestInt());
        x += hp * (float) w;
    }
    close.setBounds (1100 - 14 - 96, y - 32, 96, 24);
}

void FxPanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));                       // dim the instrument behind
    auto r = rackArea.toFloat();
    juce::ColourGradient shell (Palette::graphite.brighter (0.15f), 0, r.getY(), Palette::bezel, 0, r.getBottom(), false);
    g.setGradientFill (shell); g.fillRect (r);
    Draw::rail (g, { 14, r.getY() + 30, 1072, 10 });
    Draw::rail (g, { 14, r.getBottom() - 16, 1072, 12 });
    for (auto sx : { 0.0f, 1086.0f })
    {
        Draw::plate (g, { sx, r.getY(), 14, r.getHeight() }, Material::Aluminium, false, 0.0f);
        Draw::reliefTread (g, { sx, r.getY(), 14, r.getHeight() }, 0.09f);
    }
    Draw::placard (g, { 16, r.getY() + 6, 260, 20 }, "MASTER EFFECTS  ·  FX", 12.5f);
    Draw::engraved (g, "ZERO-LATENCY  ·  4x / 2x IIR OVERSAMPLING ON THE NON-LINEAR STAGES", { 286, r.getY() + 6, 560, 20 }, false, 7.6f, juce::Justification::centredLeft);
}

void FxPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! rackArea.contains (e.getPosition()) && onClose) onClose();
}
} // namespace bby::ui
