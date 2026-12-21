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

    private:
        void save() const;
        juce::File file;
        DrawerSide side = DrawerSide::Left;
    };
}
