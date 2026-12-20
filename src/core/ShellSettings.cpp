#include "ShellSettings.h"
#include "UserLists.h"

namespace shapershell
{
juce::File ShellSettings::defaultFile() { return UserLists::defaultRoot().getChildFile ("settings.json"); }

ShellSettings::ShellSettings (juce::File f) : file (std::move (f)) { load(); }

void ShellSettings::load()
{
    side = DrawerSide::Left;
    themeName = "Original";
    const auto v = juce::JSON::parse (file.loadFileAsString());
    if (! v.isObject()) return;
    if (v["drawerSide"].toString() == "right") side = DrawerSide::Right;
    if (v["theme"].isString() && v["theme"].toString().isNotEmpty()) themeName = v["theme"].toString();
}

// Each setter reads the file first, so a change made by another owner (another instance,
// the theme store) is kept.
void ShellSettings::setDrawerSide (DrawerSide s) { load(); side = s; save(); }
void ShellSettings::setTheme (const juce::String& t) { load(); themeName = t; save(); }

void ShellSettings::save() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("drawerSide", side == DrawerSide::Right ? "right" : "left");
    o->setProperty ("theme", themeName);
    file.getParentDirectory().createDirectory();
    auto tmp = file.getSiblingFile (file.getFileName() + ".tmp");
    if (tmp.replaceWithText (juce::JSON::toString (juce::var (o))))
        tmp.moveFileTo (file);
}
}
