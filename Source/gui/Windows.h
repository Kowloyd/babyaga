// BABYAGA — Windows.h
// The separate windows opened from the SYSTEM module, each an 84 HP row of
// Eurorack modules over the dimmed instrument (same shell as the FX rack):
//   PATCH   global patch matrix + FIELD resonator
//   MPE     zone / channel set-up and the three per-note dimensions
//   SPLIT   keyboard map + four zones (EJCH · DURMITOR · LOVĆEN · PROKLETIJE)
//   LOCK    sections protected from RANDOM
//   PRESETS central preset browser (6 banks, factory / user / favourites)
// Every control is attached to a real parameter or calls the PresetManager.
#pragma once
#include "Panels.h"

namespace bby::ui
{
/** Rack shell shared by every window: dims the instrument, wood cheeks, rails, placard, CLOSE. */
class OverlayWindow : public juce::Component
{
public:
    OverlayWindow (const juce::String& title, const juce::String& subtitle);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    std::function<void()> onClose;
protected:
    /** Modules laid out left to right by HP (must sum to 84). */
    void setModules (std::initializer_list<std::pair<Panel*, int>>);
private:
    juce::String title, subtitle;
    std::vector<std::pair<Panel*, int>> modules;
    CapButton close { "CLOSE", Palette::aluShade };
    juce::Rectangle<int> rackArea;
};

// ===================================================================== PATCH
/** Interactive matrix: drag a cell vertically to set the amount, click toggles 0 ↔ 1. */
class PatchGrid : public juce::Component, private juce::Timer
{
public:
    explicit PatchGrid (UiContext&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = { -1, -1 }; repaint(); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    static constexpr int kRows = 12, kCols = 11;
    juce::String hoverText() const;
private:
    enum class Kind { Invalid, Float, Bool, LoopSource };
    struct Cell { Kind kind = Kind::Invalid; juce::RangedAudioParameter* p = nullptr; int loopChoice = 0; };
    Cell cells[kRows][kCols];
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> cellRect (int r, int c) const;
    juce::Point<int> cellAt (juce::Point<float>) const;
    float valueOf (int r, int c) const;
    void setValue (int r, int c, float v);
    UiContext& ctx;
    juce::Point<int> hover { -1, -1 }, pressed { -1, -1 };
    float dragStart = 0.0f; bool dragged = false;
    static constexpr float kLabelW = 64.0f, kHeadH = 30.0f;
};

class PatchMatrixModule : public Panel, private juce::Timer
{
public:
    explicit PatchMatrixModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    PatchGrid grid;
    MatrixDisplay status;
};

class FieldModule : public Panel
{
public:
    explicit FieldModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ComboBox* type {};
    juce::Slider *freq {}, *res {}, *lvl {};
};

class PatchWindow : public OverlayWindow
{
public:
    explicit PatchWindow (UiContext&);
private:
    PatchMatrixModule matrix;
    FieldModule field;
};

// ======================================================================= MPE
class MpeZoneModule : public Panel
{
public:
    explicit MpeZoneModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton* on {};
    juce::ComboBox *zone {}, *members {};
    juce::Slider *pbr {}, *smooth {};
};

/** Response curve of one MPE dimension (amount sign and curve), redrawn live. */
class CurveView : public juce::Component, private juce::Timer
{
public:
    CurveView (UiContext&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    UiContext& ctx;
    juce::String pre;
};

class MpeDimModule : public Panel
{
public:
    MpeDimModule (UiContext&, const juce::String& prefix, const juce::String& title, const juce::String& source);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::String name, src;
    juce::ComboBox* dest {};
    juce::Slider *amt {}, *curve {};
    CurveView view;
};

class MpeWindow : public OverlayWindow
{
public:
    explicit MpeWindow (UiContext&);
private:
    MpeZoneModule zone;
    MpeDimModule press, slide, strike;
};

// ===================================================================== SPLIT
/** 128-key strip with the four zone ranges (colour bars, layering visible as stacked bars). */
class KeyMap : public juce::Component, private juce::Timer
{
public:
    explicit KeyMap (UiContext& c) : ctx (c) { startTimerHz (15); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    UiContext& ctx;
};

class SplitMapModule : public Panel
{
public:
    explicit SplitMapModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    juce::ToggleButton* on {};
    KeyMap map;
};

class SplitZoneModule : public Panel
{
public:
    SplitZoneModule (UiContext&, int zone);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    int z;
    juce::ToggleButton* on {};
    juce::ComboBox *lo {}, *hi {}, *ch {}, *oct {};
    juce::Slider *tr {}, *vlo {}, *vhi {}, *vol {};
};

class SplitWindow : public OverlayWindow
{
public:
    explicit SplitWindow (UiContext&);
private:
    SplitMapModule map;
    std::array<std::unique_ptr<SplitZoneModule>, 4> zones;
};

// ====================================================================== LOCK
class LockModule : public Panel
{
public:
    explicit LockModule (UiContext&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    std::vector<juce::ToggleButton*> locks;
    CapButton all { "LOCK ALL", Palette::amber }, none { "UNLOCK ALL", Palette::aluShade };
};

class LockWindow : public OverlayWindow
{
public:
    explicit LockWindow (UiContext&);
private:
    LockModule lock;
};

// =================================================================== PRESETS
class PresetBrowserState
{
public:
    int bank = 0, category = -1;
    PresetManager::Source source = PresetManager::Source::All;
    juce::String search;
    std::vector<PresetManager::Entry> entries;
    int selected = -1;
    std::function<void()> changed;
};

class PresetBankModule : public Panel
{
public:
    PresetBankModule (UiContext&, PresetBrowserState&);
    void resized() override;
    void refresh();
private:
    void paintDecor (juce::Graphics&) override;
    PresetBrowserState& st;
    juce::OwnedArray<juce::ToggleButton> banks, sources;
};

class PresetLibraryModule : public Panel, private juce::ListBoxModel, private juce::Timer
{
public:
    PresetLibraryModule (UiContext&, PresetBrowserState&);
    void resized() override;
    void refresh();
private:
    void paintDecor (juce::Graphics&) override;
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void timerCallback() override;
    PresetBrowserState& st;
    juce::TextEditor search;
    juce::OwnedArray<juce::ToggleButton> cats;
    juce::ListBox listBox { "presets", this };
    int seenVersion = -1;
};

class PresetActionModule : public Panel, private juce::Timer
{
public:
    PresetActionModule (UiContext&, PresetBrowserState&);
    void resized() override;
private:
    void paintDecor (juce::Graphics&) override;
    void timerCallback() override;
    void askName (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&, int)> done, bool withCategory);
    void message (const juce::String&);
    PresetBrowserState& st;
    MatrixDisplay current, status;
    CapButton prev { "< PREV", Palette::aluShade }, next { "NEXT >", Palette::aluShade };
    CapButton save { "SAVE", Palette::amber }, saveAs { "SAVE AS", Palette::amber }, rename { "RENAME", Palette::aluShade };
    CapButton del { "DELETE", Palette::zoneRed }, fav { "FAVOURITE", Palette::amber };
    juce::String msg; int msgHold = 0;
};

class PresetWindow : public OverlayWindow
{
public:
    explicit PresetWindow (UiContext&);
    void showBank (int bank);
private:
    PresetBrowserState state;
    PresetBankModule bank;
    PresetLibraryModule library;
    PresetActionModule actions;
};

/** Popup preset selector used by the module headers (ZED modules): categories → presets, user bank, prev/next. */
void showPresetMenu (UiContext&, int bank, juce::Component& target, std::function<void()> openBrowser);
} // namespace bby::ui
