#include "UserLists.h"
#include <juce_cryptography/juce_cryptography.h>

namespace shapershell
{
namespace
{
    constexpr int kMaxRecent = 50;

    juce::StringArray load (const juce::File& f)
    {
        juce::StringArray out;
        auto parsed = juce::JSON::parse (f);   // keep the var alive while reading its array
        if (auto* a = parsed.getArray())
            for (auto& v : *a)
                if (v.isString()) out.addIfNotAlreadyThere (v.toString());
        return out;
    }

    void save (const juce::File& f, const juce::StringArray& keys)
    {
        f.getParentDirectory().createDirectory();
        juce::Array<juce::var> a;
        for (auto& k : keys) a.add (k);
        juce::TemporaryFile tmp (f);
        if (tmp.getFile().replaceWithText (juce::JSON::toString (juce::var (a))))
            tmp.overwriteTargetFileWithTemporary();
    }
}

juce::String presetKey (const juce::MemoryBlock& blob)
{
    return juce::MD5 (blob.getData(), blob.getSize()).toHexString();
}

juce::File UserLists::defaultRoot()
{
    return rootIn (juce::File::getSpecialLocation (juce::File::userMusicDirectory));
}

juce::File UserLists::rootIn (const juce::File& music)
{
    const auto root = music.getChildFile ("Unbox"), old = music.getChildFile ("ShaperShell");
    return ! root.isDirectory() && old.isDirectory() ? old : root;
}

UserLists::UserLists (juce::File r)
    : root (std::move (r)),
      favs (load (root.getChildFile ("favourites.json"))),
      recents (load (root.getChildFile ("recent.json")))
{
}

bool UserLists::isFavourite (const juce::String& key) const { return favs.contains (key); }

void UserLists::setFavourite (const juce::String& key, bool on)
{
    favs = load (root.getChildFile ("favourites.json"));
    if (on == favs.contains (key) || key.isEmpty()) return;
    if (on) favs.add (key); else favs.removeString (key);
    save (root.getChildFile ("favourites.json"), favs);
}

juce::StringArray UserLists::favourites() const { return favs; }

void UserLists::noteLoaded (const juce::String& key)
{
    if (key.isEmpty()) return;
    recents = load (root.getChildFile ("recent.json"));
    recents.removeString (key);
    recents.insert (0, key);
    recents.removeRange (kMaxRecent, recents.size());
    save (root.getChildFile ("recent.json"), recents);
}

juce::StringArray UserLists::recent() const { return recents; }

void UserLists::rekey (const std::map<juce::String, juce::String>& aliases)
{
    auto migrate = [&] (juce::StringArray& keys, const char* name)
    {
        const auto file = root.getChildFile (name);
        const auto previous = load (file);
        keys.clear();
        for (const auto& key : previous)
        {
            const auto found = aliases.find (key);
            keys.addIfNotAlreadyThere (found == aliases.end() ? key : found->second);
        }
        if (keys != previous) save (file, keys);
    };
    migrate (favs, "favourites.json");
    migrate (recents, "recent.json");
}

juce::StringArray UserLists::existing (const juce::StringArray& keys, const std::set<juce::String>& known)
{
    juce::StringArray out;
    for (auto& k : keys)
        if (known.count (k) > 0) out.add (k);
    return out;
}
}
