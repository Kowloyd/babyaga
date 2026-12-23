// BABYAGA — PresetManager.cpp
#include "PresetManager.h"
#include "PluginProcessor.h"
#include <map>

using namespace bby;
using namespace bby::presets;

namespace
{
const char* kExt = ".bbypreset";

juce::XmlElement toXml (const SynthParams& p, int bank, const juce::String& name, int category)
{
    juce::XmlElement x ("BABYAGAPRESET");
    x.setAttribute ("version", 1);
    x.setAttribute ("bank", bankInfo (bank).id);
    x.setAttribute ("name", name);
    x.setAttribute ("category", bankInfo (bank).categories[(size_t) juce::jlimit (0, (int) bankInfo (bank).categories.size() - 1, category)]);
    for (const auto& d : params::definitions())
    {
        if (d.id.startsWith ("lock_")) continue;
        auto* e = x.createNewChildElement ("P");
        e->setAttribute ("id", d.id);
        e->setAttribute ("v", (double) d.get (p));
    }
    return x;
}

SynthParams fromXml (const juce::XmlElement& x)
{
    SynthParams p;   // defaults for anything missing (older files)
    std::map<juce::String, float> values;
    for (auto* e : x.getChildWithTagNameIterator ("P")) values[e->getStringAttribute ("id")] = (float) e->getDoubleAttribute ("v");
    for (const auto& d : params::definitions())
        if (auto it = values.find (d.id); it != values.end()) d.set (p, d.range.snapToLegalValue (it->second));
    return p;
}

int categoryIndex (int bank, const juce::String& cat)
{
    const auto& c = bankInfo (bank).categories;
    for (size_t i = 0; i < c.size(); ++i) if (cat.equalsIgnoreCase (c[i])) return (int) i;
    return 0;
}
} // namespace

PresetManager::PresetManager (BabyagaProcessor& p) : proc (p)
{
    for (int b = 0; b < BankCount; ++b) { current[(size_t) b].name = "INIT"; }
    loadFavourites();
}

juce::File PresetManager::root() const
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    dir = dir.getChildFile ("Application Support");
   #endif
    return dir.getChildFile ("BABYAGA").getChildFile ("Presets");
}

juce::File PresetManager::bankFolder (int bank) const { return root().getChildFile (bankInfo (bank).id); }

bool PresetManager::validName (const juce::String& n)
{
    const auto t = n.trim();
    return t.isNotEmpty() && t.length() <= 32 && ! t.containsAnyOf ("\\/:*?\"<>|");
}

std::vector<PresetManager::Entry> PresetManager::userEntries (int bank) const
{
    std::vector<Entry> v;
    for (const auto& f : bankFolder (bank).findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt))
    {
        Entry e; e.user = true; e.file = f; e.name = f.getFileNameWithoutExtension();
        if (auto x = juce::XmlDocument::parse (f)) e.category = categoryIndex (bank, x->getStringAttribute ("category"));
        v.push_back (e);
    }
    std::sort (v.begin(), v.end(), [] (const Entry& a, const Entry& b)
               { return a.category != b.category ? a.category < b.category : a.name.compareIgnoreCase (b.name) < 0; });
    return v;
}

int PresetManager::userCount (int bank) const
{
    return bankFolder (bank).getNumberOfChildFiles (juce::File::findFiles, juce::String ("*") + kExt);
}

std::vector<PresetManager::Entry> PresetManager::list (int bank, Source src, int category, const juce::String& search) const
{
    std::vector<Entry> all;
    if (src != Source::User)
    {
        const auto& f = factory (bank);
        for (size_t i = 0; i < f.size(); ++i)
        {
            Entry e; e.factoryIndex = (int) i; e.name = juce::String (f[i].name); e.category = f[i].category;
            all.push_back (e);
        }
    }
    if (src != Source::Factory) for (auto& e : userEntries (bank)) all.push_back (e);
    std::vector<Entry> out;
    for (auto& e : all)
    {
        e.favourite = favourites.contains (favKey (bank, e));
        if (src == Source::Favourites && ! e.favourite) continue;
        if (category >= 0 && e.category != category) continue;
        if (search.isNotEmpty() && ! e.name.containsIgnoreCase (search)) continue;
        out.push_back (e);
    }
    return out;
}

bool PresetManager::load (int bank, const Entry& e)
{
    SynthParams src;
    if (e.user)
    {
        auto x = juce::XmlDocument::parse (e.file);
        if (x == nullptr || ! x->hasTagName ("BABYAGAPRESET")) return false;
        src = fromXml (*x);
    }
    else
    {
        const auto& f = factory (bank);
        if (e.factoryIndex < 0 || e.factoryIndex >= (int) f.size()) return false;
        src = f[(size_t) e.factoryIndex].p;
    }
    proc.applyPresetScope (bank, src);
    current[(size_t) bank] = e;
    ++version;
    return true;
}

bool PresetManager::step (int bank, int delta)
{
    const auto all = list (bank, Source::All);
    if (all.empty()) return false;
    int idx = -1;
    const auto& c = current[(size_t) bank];
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].user == c.user && (c.user ? all[i].file == c.file : all[i].factoryIndex == c.factoryIndex)) { idx = (int) i; break; }
    const int n = (int) all.size();
    idx = idx < 0 ? (delta > 0 ? 0 : n - 1) : ((idx + delta) % n + n) % n;
    return load (bank, all[(size_t) idx]);
}

juce::String PresetManager::saveAs (int bank, const juce::String& rawName, int category)
{
    const auto name = rawName.trim();
    if (! validName (name)) return "INVALID NAME";
    auto folder = bankFolder (bank);
    auto file = folder.getChildFile (name + kExt);
    if (! file.existsAsFile() && userCount (bank) >= userCapacity (bank)) return "USER BANK FULL";
    if (! folder.createDirectory()) return "CANNOT CREATE FOLDER";
    const auto x = toXml (proc.currentParams(), bank, name, category);
    if (! x.writeTo (file)) return "WRITE FAILED";
    Entry e; e.user = true; e.file = file; e.name = name; e.category = category;
    current[(size_t) bank] = e;
    ++version;
    return {};
}

juce::String PresetManager::save (int bank)
{
    const auto& c = current[(size_t) bank];
    if (! c.user) return "FACTORY PRESETS ARE READ-ONLY";
    return saveAs (bank, c.name, c.category);
}

juce::String PresetManager::rename (int bank, const Entry& e, const juce::String& rawName)
{
    const auto name = rawName.trim();
    if (! e.user) return "FACTORY PRESETS ARE READ-ONLY";
    if (! validName (name)) return "INVALID NAME";
    const auto target = e.file.getSiblingFile (name + kExt);
    if (target.existsAsFile()) return "NAME EXISTS";
    auto x = juce::XmlDocument::parse (e.file);
    if (x == nullptr) return "READ FAILED";
    x->setAttribute ("name", name);
    if (! x->writeTo (target)) return "WRITE FAILED";
    e.file.deleteFile();
    const bool fav = favourites.contains (favKey (bank, e));
    favourites.removeString (favKey (bank, e));
    Entry n = e; n.file = target; n.name = name;
    if (fav) { favourites.add (favKey (bank, n)); saveFavourites(); }
    if (current[(size_t) bank].user && current[(size_t) bank].file == e.file) current[(size_t) bank] = n;
    ++version;
    return {};
}

juce::String PresetManager::remove (int bank, const Entry& e)
{
    if (! e.user) return "FACTORY PRESETS ARE READ-ONLY";
    if (! e.file.moveToTrash() && ! e.file.deleteFile()) return "DELETE FAILED";
    favourites.removeString (favKey (bank, e)); saveFavourites();
    if (current[(size_t) bank].user && current[(size_t) bank].file == e.file) current[(size_t) bank] = Entry { false, -1, {}, "INIT", 0, false };
    ++version;
    return {};
}

juce::String PresetManager::favKey (int bank, const Entry& e) const
{
    return juce::String (e.user ? "u|" : "f|") + bankInfo (bank).id + "|" + e.name;
}

void PresetManager::toggleFavourite (int bank, const Entry& e)
{
    const auto k = favKey (bank, e);
    if (favourites.contains (k)) favourites.removeString (k); else favourites.add (k);
    saveFavourites();
    ++version;
}

void PresetManager::loadFavourites()
{
    favourites.clear();
    if (auto x = juce::XmlDocument::parse (root().getChildFile ("favourites.xml")))
        for (auto* e : x->getChildWithTagNameIterator ("FAV")) favourites.add (e->getStringAttribute ("key"));
}

void PresetManager::saveFavourites() const
{
    juce::XmlElement x ("BABYAGAFAVOURITES");
    for (const auto& k : favourites) x.createNewChildElement ("FAV")->setAttribute ("key", k);
    root().createDirectory();
    x.writeTo (root().getChildFile ("favourites.xml"));
}

juce::ValueTree PresetManager::toTree() const
{
    juce::ValueTree t ("PRESETS");
    for (int b = 0; b < BankCount; ++b)
    {
        juce::ValueTree c ("CURRENT");
        const auto& e = current[(size_t) b];
        c.setProperty ("bank", bankInfo (b).id, nullptr);
        c.setProperty ("name", e.name, nullptr);
        c.setProperty ("user", e.user, nullptr);
        c.setProperty ("index", e.factoryIndex, nullptr);
        c.setProperty ("file", e.file.getFullPathName(), nullptr);
        c.setProperty ("category", e.category, nullptr);
        t.appendChild (c, nullptr);
    }
    return t;
}

void PresetManager::fromTree (const juce::ValueTree& t)
{
    for (const auto& c : t)
        for (int b = 0; b < BankCount; ++b)
            if (c.getProperty ("bank").toString() == bankInfo (b).id)
            {
                Entry e; e.name = c.getProperty ("name", "INIT").toString(); e.user = (bool) c.getProperty ("user", false);
                e.factoryIndex = (int) c.getProperty ("index", -1); e.category = (int) c.getProperty ("category", 0);
                if (e.user) e.file = juce::File (c.getProperty ("file").toString());
                current[(size_t) b] = e;
            }
    ++version;
}
