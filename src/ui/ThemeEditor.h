#pragma once
#include "SectionView.h"
#include "core/Theme.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace shapershell::ui
{
    // The Theme part of the settings page: pick a theme, duplicate / rename / trash it, and set
    // every colour. Changes are saved at once and every ShaperShell window follows.
    // Built-in themes can't change: editing one first makes a copy ("Light copy") and edits that.
    class ThemeEditor : public juce::Component, private juce::ChangeListener
    {
    public:
        ThemeEditor();
        ~ThemeEditor() override;
        int heightForWidth (int width) const;   // lays nothing out; for the scrolling page
        void refresh();                         // the store changed
        juce::Component* dialogParent = nullptr;   // where dialogs and the colour picker appear

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct SlotRow;
        void changeListenerCallback (juce::ChangeBroadcaster*) override;   // a colour picker moved
        void editSlot (int index);
        void setSlot (int index, std::optional<juce::Colour>);
        Theme& editable();                      // the active theme, copied first if it's built in
        juce::Component& dialogParentOrTop();

        juce::SharedResourcePointer<ThemeStore> store;
        Theme theme;
        juce::StringArray names;
        SectionView chips;
        juce::TextButton duplicateButton { "Duplicate" }, renameButton { "Rename" }, trashButton { "Trash" };
        juce::Label note;
        juce::OwnedArray<SlotRow> rows;
        int pickerSlot = -1;
        juce::Component::SafePointer<juce::ColourSelector> picker;
        static constexpr int kRowHeight = 36, kButtonsHeight = 34, kNoteHeight = 34;
    };
}
