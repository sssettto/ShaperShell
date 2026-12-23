#include "ShellSettings.h"
#include "UserLists.h"

namespace shapershell
{
juce::File ShellSettings::defaultFile() { return UserLists::defaultRoot().getChildFile ("settings.json"); }

ShellSettings::ShellSettings (juce::File f) : file (std::move (f)) { load(); }

void ShellSettings::load()
{
    const auto v = juce::JSON::parse (file.loadFileAsString());
    if (! v.isObject()) return;
    if (v["drawerSide"].toString() == "right") side = DrawerSide::Right;
    else side = DrawerSide::Left;
    pinned = (bool) v["sectionsPinned"];
    banks.clear();
    if (auto* ids = v["chainBanks"].getArray())
        for (const auto& id : *ids) banks.add (id.toString());
}

// Re-read first, so one instance doesn't put back a setting another instance has changed.
void ShellSettings::setDrawerSide (DrawerSide s) { load(); side = s; save(); }
void ShellSettings::setSectionsPinned (bool p) { load(); pinned = p; save(); }
void ShellSettings::setChainBanks (juce::StringArray ids) { load(); banks = std::move (ids); save(); }

void ShellSettings::save() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("drawerSide", side == DrawerSide::Right ? "right" : "left");
    o->setProperty ("sectionsPinned", pinned);
    o->setProperty ("chainBanks", juce::var (banks));
    file.getParentDirectory().createDirectory();
    auto tmp = file.getSiblingFile (file.getFileName() + ".tmp");
    if (tmp.replaceWithText (juce::JSON::toString (juce::var (o))))
        tmp.moveFileTo (file);
}
}
