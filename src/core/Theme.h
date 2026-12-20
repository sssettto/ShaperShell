#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <optional>

namespace shapershell
{
    // One of ShaperBox's own colours (docs/shaperbox-palette.json) and what a theme turns it into.
    struct ThemeSlot
    {
        juce::String id;
        juce::Colour original;
        std::optional<juce::Colour> mapped;   // none = left as original
        juce::Colour target() const { return mapped.value_or (original); }
    };

    struct Theme
    {
        juce::String name;
        juce::Array<ThemeSlot> slots;
        bool changesAnything() const;
    };

    // Where each slot appears in ShaperBox, for the editor ("editor and browser background").
    juce::String slotDescription (const juce::String& id);

    // Original, Light and Dusk. Built in: they can't be renamed, trashed or overwritten.
    juce::Array<Theme> builtinThemes();
    bool isBuiltinTheme (const juce::String& name);

    // Turns any colour into its themed colour.
    //  - Greys follow a ramp of the mapped grey slots, ordered by lightness, so shades in between
    //    two slots land in between their targets even when dark and light swap (no halos).
    //  - Saturated colours follow the slot of the nearest hue, darker and lighter shades included.
    //  - Colours in between are a blend of both by saturation. Far from every slot: unchanged.
    class ThemeMapper
    {
    public:
        explicit ThemeMapper (const Theme&);
        void map (float* rgb) const;                 // in place, 0..1
        juce::Colour map (juce::Colour) const;

    private:
        struct Grey   { float lightness; float delta[3]; };
        struct Accent { float chroma[3]; float value; float delta[3]; };
        std::vector<Grey> greys;       // mapped grey slots only, by lightness
        std::vector<Accent> accents;   // every saturated slot (unmapped ones hold their colours in place)
    };

    // CIColorCube data for the editor: size^3 RGBA float, red fastest, then green, then blue.
    juce::MemoryBlock buildCube (const Theme&, int size = 32);

    // Themes are JSON files in ~/Music/ShaperShell/Themes; the active one is in settings.json.
    // One store per process (use SharedResourcePointer<ThemeStore>) so every ShaperShell follows.
    // Every change notifies listeners at once.
    class ThemeStore : public juce::ChangeBroadcaster
    {
    public:
        static juce::File defaultDir();
        explicit ThemeStore (juce::File dir = defaultDir(), juce::File settingsFile = {});

        juce::Array<Theme> all() const;                       // built-ins first, then by name
        std::optional<Theme> find (const juce::String& name) const;
        Theme active() const;
        void setActive (const juce::String& name);

        bool save (const Theme&);                             // not over a built-in
        bool rename (const juce::String& from, const juce::String& to);
        juce::String duplicate (const juce::String& name);    // the copy's name, empty on failure
        bool trash (const juce::String& name);                // to the Trash

    private:
        juce::File fileFor (const juce::String& name) const;
        juce::File dir, settingsFile;
    };
}
