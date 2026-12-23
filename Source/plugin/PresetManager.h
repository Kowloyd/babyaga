// BABYAGA — PresetManager.h
// Central preset management: six banks (GLOBAL, ENGINE ONE, HYBRID PM, DURMITOR,
// LOVĆEN, PROKLETIJE), each with a factory bank (generated in the DSP core) and a
// user bank on disk, favourites, search and category filters.
//
// User presets: <user app data>/BABYAGA/Presets/<bank>/<name>.bbypreset (XML).
// A preset file stores the full parameter set; loading applies only the bank's
// scope (bby::presets::applyScope), so a DURMITOR preset never touches EJCH.
#pragma once
#include <JuceHeader.h>
#include "dsp/presets/FactoryPresets.h"

class BabyagaProcessor;

class PresetManager
{
public:
    explicit PresetManager (BabyagaProcessor& p);

    struct Entry
    {
        bool user = false;
        int factoryIndex = -1;       // into bby::presets::factory (bank)
        juce::File file;             // user presets
        juce::String name;
        int category = 0;
        bool favourite = false;
    };
    enum class Source { Factory, User, Favourites, All };

    /** Entries of a bank, filtered (category < 0 = all; search matches name, case-insensitive). */
    std::vector<Entry> list (int bank, Source src, int category = -1, const juce::String& search = {}) const;

    bool load (int bank, const Entry&);
    /** Previous / next within the bank (factory then user), wrapping. */
    bool step (int bank, int delta);

    /** Save the current state as a new user preset. Fails (returns message) on a full bank or a bad name. */
    juce::String saveAs (int bank, const juce::String& name, int category);
    /** Overwrite the current user preset of the bank. */
    juce::String save (int bank);
    juce::String rename (int bank, const Entry&, const juce::String& newName);
    juce::String remove (int bank, const Entry&);
    void toggleFavourite (int bank, const Entry&);

    juce::String currentName (int bank) const { return current[(size_t) bank].name; }
    const Entry& currentEntry (int bank) const { return current[(size_t) bank]; }
    bool currentIsUser (int bank) const { return current[(size_t) bank].user; }
    int userCount (int bank) const;
    static int userCapacity (int bank) { return bby::presets::bankInfo (bank).user; }
    juce::File bankFolder (int bank) const;

    /** Persisted with the plugin state: the last preset per bank. */
    juce::ValueTree toTree() const;
    void fromTree (const juce::ValueTree&);
    std::atomic<int> version { 0 };   // bumps on any change (GUI refresh)

private:
    BabyagaProcessor& proc;
    std::array<Entry, bby::presets::BankCount> current;
    juce::StringArray favourites;     // "f|bank|name" / "u|bank|name"
    juce::File root() const;
    juce::String favKey (int bank, const Entry&) const;
    void loadFavourites();
    void saveFavourites() const;
    std::vector<Entry> userEntries (int bank) const;
    static bool validName (const juce::String&);
};
