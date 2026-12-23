// BABYAGA — Panels.h
// Every module of the main window, laid out as Eurorack faceplates in a
// two-row 84 HP case. Each visible control is attached to a host-automatable
// parameter (APVTS attachment) or triggers a real action (RANDOM).
// Layout is in unscaled 1100×760 "design pixels"; the editor scales the
// whole content with an AffineTransform (50 %–150 %).
//
//  Row 1 (ENGINE ONE · EJCH):  SYSTEM 12HP · EM 1–6 7HP · TEXTURE 10HP · HYBRID 10HP · EJCH MASTER 10HP
//  Row 2 (ENGINE TWO · ZED):   DURMITOR 20HP · LOVĆEN 20HP · PROKLETIJE 20HP · ZED MASTER 12HP · PERFORM 12HP
#pragma once
#include <JuceHeader.h>
#include "Widgets.h"
#include "plugin/PluginProcessor.h"

namespace bby::ui
{
struct UiContext
{
    BabyagaProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<void (const juce::String& name, const juce::String& value)> onTouch;
};

/** Base: owns controls + attachments, draws its faceplate and engraved captions. */
class Panel : public juce::Component
{
public:
    Panel (UiContext& c, Material m, bool onLight, int widthHp)
        : ctx (c), material (kUniformGreyFaceplates ? Material::Aluminium : m), light (kUniformGreyFaceplates || onLight), hp (widthHp) {}
    void paint (juce::Graphics&) override;
    int widthHp() const { return hp; }

protected:
    juce::Slider& knob (const juce::String& paramId, const juce::String& caption, bool bakelite = false);
    juce::ToggleButton& toggle (const juce::String& paramId, const juce::String& text, const juce::String& style);
    juce::ComboBox& combo (const juce::String& paramId);
    CapButton& randomButton (params::Section s, juce::Colour ring = Palette::zoneRed);

    /** Place a component centred at (cx, cy) with diameter d; knob captions are drawn underneath. */
    static void place (juce::Component& c, float cx, float cy, float d);
    /** x-centre of column i of n equal columns. */
    float col (int i, int n) const { return (float) getWidth() * ((float) i + 0.5f) / (float) n; }
    float cx() const { return (float) getWidth() * 0.5f; }

    virtual void paintPlate (juce::Graphics&);
    virtual void paintDecor (juce::Graphics&) {}
    /** Drawn on every page (module name). */
    virtual void paintHeader (juce::Graphics&) {}

    // ---- faceplate pages: 0 = main, 1 = arpeggiator (flipped with the ARP cap) ----
    struct ArpPage
    {
        juce::ToggleButton *on {}, *sync {}, *hold {}, *latch {}, *midi {}, *link {};
        juce::ComboBox *mode {}, *oct {}, *div {}, *target {};
        juce::Slider *gate {}, *swing {}, *rate {};
    };
    /** Creates the arp page controls for parameter prefix `pre` (earp / z1arp …) and the ARP flip cap. */
    void buildArpPage (const juce::String& pre, bool withTarget, bool withLink);
    void layoutArpPage (juce::Rectangle<int> arpButtonBounds);
    void paintArpDecor (juce::Graphics&);
    void setPage (int p);
    struct LoopPage
    {
        juce::ToggleButton *on {}, *sync {}, *rec {}, *play {};
        CapButton *stop {}, *clr {};
        juce::ComboBox *len {}, *res {}, *src {};
        juce::Slider *fb {}, *vol {};
    };
    void buildLoopPage();
    void layoutLoopPage (juce::Rectangle<int> loopButtonBounds);
    void paintLoopDecor (juce::Graphics&);
    bool hasLoopPage = false;
    LoopPage loop;
    juce::ToggleButton loopButton { "LOOP" };
    LoopMatrix loopMatrix;
    // extra pages: 3 = EDIT (ZED modules), 4 = ROUTE (ZED master)
    juce::ToggleButton editButton { "EDIT" }, routeButton { "ROUTE" };
    void addFlipButton (juce::ToggleButton& b, int pageIndex, const juce::String& tip);
    virtual void paintExtraPage (juce::Graphics&, int) {}
    void assign (juce::Component* c) { pageOf[c] = buildPage; }
    int page = 0, buildPage = 0;
    bool hasArpPage = false;
    ArpPage arp;
    juce::ToggleButton arpButton { "ARP" };
    std::map<juce::Component*, int> pageOf;
    /** Module name engraved at the top of the faceplate. */
    void title (juce::Graphics&, const juce::String&, float y = 13.0f, float h = 12.5f);
    void divider (juce::Graphics&, float y, const juce::String& text);

    UiContext& ctx;
    Material material;
    bool light;
    int hp;
    bool makerMark = true;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<CapButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
    std::map<juce::Component*, juce::String> captions;
};

/** SYSTEM 12HP — logo, status display, output meter, engine switches, master, UI scale. */
class SystemModule : public Panel, private juce::Timer
{
public:
    explicit SystemModule (UiContext&);
    void resized() override;
    void showParameter (const juce::String& name, const juce::String& value);
    juce::ComboBox scale;
    std::function<void (float)> onScale;
    CapButton fxButton { "FX", Palette::amber };
    std::function<void()> onFx;
    /** 0 PRESETS · 1 PATCH · 2 MPE · 3 SPLIT · 4 LOCK */
    std::function<void (int)> onWindow;
    juce::OwnedArray<CapButton> windowButtons;   // PRESETS · PATCH · MPE · SPLIT · LOCK
    CapButton prevPreset { "<", Palette::aluShade }, nextPreset { ">", Palette::aluShade };
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    MatrixDisplay display;
    AnalogMeter outMeter { "OUTPUT" };
    juce::ToggleButton *ejchOn {}, *zedOn {};
    juce::Slider* master {};
    juce::String lastName = "BABYAGA", lastValue = "READY";
    int touchHold = 0;
};

/** EM 1–6, 7HP each. */
class EmModuleTile : public Panel, private juce::Timer
{
public:
    EmModuleTile (UiContext&, int index);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    int idx;
    juce::String pre;
    juce::ToggleButton *on {}, *sync {};
    juce::ComboBox* model {};
    juce::Slider *level {}, *tune {}, *pan {}, *rate {};
    CapButton* rnd {};
    MatrixDisplay info;
};

class TexturePanel : public Panel
{
public:
    explicit TexturePanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton *on {}, *sync {};
    std::array<juce::Slider*, 6> gen {};
    std::array<juce::Slider*, 9> macro {};
    CapButton* rnd {};
};

class HybridPanel : public Panel
{
public:
    explicit HybridPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton* on {};
    juce::ComboBox* body {};
    std::array<juce::Slider*, 9> k {};
    std::array<juce::Slider*, 4> env {};
    CapButton* rnd {};
};

class EjchMasterPanel : public Panel, private juce::Timer
{
public:
    explicit EjchMasterPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void paintHeader (juce::Graphics&) override;
    void timerCallback() override;
    juce::Slider *morph {}, *spread {}, *vol {}, *gtime {}, *gpitch {}, *freq {}, *rate {};
    std::array<juce::Slider*, 4> env {};
    juce::ToggleButton *glide {}, *sOn {}, *sSync {}, *sQnt {}, *sMidi {};
    CapButton* rnd {};
};

class ZedModulePanel : public Panel, private juce::Timer
{
public:
    ZedModulePanel (UiContext&, int index);
    void resized() override;
    std::function<void (int bank)> onBrowse;   // open the preset browser on this bank
private:
    void paintDecor (juce::Graphics&) override;
    void paintHeader (juce::Graphics&) override;
    void paintExtraPage (juce::Graphics&, int) override;
    void timerCallback() override;
    void buildEditPage();
    void layoutEditPage();
    int idx;
    juce::Colour zone;
    struct EditPage
    {
        std::array<juce::Slider*, 5> osc1 {}, osc2 {};        // wave, oct, fine, level, noise|drive
        struct Lfo { juce::ComboBox *shape {}, *div {}, *dest {}; juce::ToggleButton* sync {}; juce::Slider *rate {}, *amt {}; } lfo[2];
        std::array<juce::Slider*, 4> menv {};
        juce::ComboBox* meDest {};
        juce::Slider* meAmt {};
        std::array<juce::Slider*, 4> perf {};                  // vel amp, vel cut, key track, spread
    } edit;
    juce::ToggleButton *on {}, *osc1 {}, *osc2 {}, *lpf24 {};
    juce::Slider *vol {}, *tune {}, *glide {}, *gtime {}, *cut {}, *res {}, *hpf {}, *envAmt {}, *wave {}, *color {}, *detune {};
    std::array<juce::Slider*, 4> env {};
    juce::ComboBox* chorus {};
    CapButton* rnd {};
    MatrixDisplay info;
};

class ZedMasterPanel : public Panel, private juce::Timer
{
public:
    explicit ZedMasterPanel (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void paintHeader (juce::Graphics&) override;
    void paintExtraPage (juce::Graphics&, int) override;
    void timerCallback() override;
    RouteDiagram diagram;
    std::array<juce::Slider*, 6> links {};
    std::array<juce::ToggleButton*, 3> outs {};
    juce::Slider *morph {}, *spread {}, *vol {}, *glide {};
    std::array<juce::Slider*, 4> env {};
    CapButton* rnd {};
};

/** PERFORM 12HP — vertical ribbon, ribbon target, bend range, GLOBAL RANDOM, fiftyONE³ mark. */
class PerformModule : public Panel
{
public:
    explicit PerformModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    RibbonSlider ribbon { true };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ribbonAtt;
    juce::ComboBox* target {};
    juce::Slider* bend {};
    CapButton* globalRnd {};
};
} // namespace bby::ui
