#pragma once
#include "ChainHabits.h"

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

        // Keep the bank and category sections in place while the preset list scrolls.
        bool sectionsPinned() const { return pinned; }
        void setSectionsPinned (bool);

        Wildness chainWildness() const { return wildness; }
        void setChainWildness (Wildness);

        // Banks a random chain takes modules from; empty means the list being viewed.
        const juce::StringArray& chainBanks() const { return banks; }
        void setChainBanks (juce::StringArray bankIds);

    private:
        void load();
        void save() const;
        juce::File file;
        DrawerSide side = DrawerSide::Right;   // leaves ShaperBox's module tabs and drawing tools in view
        juce::StringArray banks;
        bool pinned = false;
        Wildness wildness = Wildness::Balanced;
    };
}
