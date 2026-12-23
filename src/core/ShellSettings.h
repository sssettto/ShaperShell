#pragma once
#include <juce_core/juce_core.h>

namespace shapershell
{
    enum class DrawerSide { Left, Right };

    // ShaperShell's own settings, shared by every instance: ~/Music/ShaperShell/settings.json.
    // Saved on every change; a missing or damaged file gives the defaults.
    class ShellSettings
    {
    public:
        static juce::File defaultFile();
        explicit ShellSettings (juce::File file = defaultFile());

        DrawerSide drawerSide() const { return side; }
        void setDrawerSide (DrawerSide);

        // Banks a random chain takes modules from; empty means the list being viewed.
        const juce::StringArray& chainBanks() const { return banks; }
        void setChainBanks (juce::StringArray bankIds);

    private:
        void load();
        void save() const;
        juce::File file;
        DrawerSide side = DrawerSide::Left;
        juce::StringArray banks;
    };
}
