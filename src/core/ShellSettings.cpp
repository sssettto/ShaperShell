#include "ShellSettings.h"
#include "UserLists.h"

namespace shapershell
{
juce::File ShellSettings::defaultFile() { return UserLists::defaultRoot().getChildFile ("settings.json"); }

ShellSettings::ShellSettings (juce::File f) : file (std::move (f))
{
    const auto v = juce::JSON::parse (file.loadFileAsString());
    if (! v.isObject()) return;
    if (v["drawerSide"].toString() == "right") side = DrawerSide::Right;
}

void ShellSettings::setDrawerSide (DrawerSide s) { side = s; save(); }

void ShellSettings::save() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("drawerSide", side == DrawerSide::Right ? "right" : "left");
    file.getParentDirectory().createDirectory();
    auto tmp = file.getSiblingFile (file.getFileName() + ".tmp");
    if (tmp.replaceWithText (juce::JSON::toString (juce::var (o))))
        tmp.moveFileTo (file);
}
}
