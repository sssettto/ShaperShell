#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    constexpr int kChipHeight = 22, kChipGap = 5, kChipPadX = 9;
    juce::Font chipFont();

    // Lays chips out left to right, wrapping to new rows; a chip wider than `width` is cut
    // to `width`. Fills `out` with one rectangle per label; returns the total height.
    int layoutChips (const juce::StringArray& labels, int width, juce::Array<juce::Rectangle<int>>& out);

    // A titled block of chips that wrap. Click selects; right-click (or ctrl-click) asks for a menu.
    class SectionView : public juce::Component, public juce::DragAndDropTarget
    {
    public:
        void setEmptyNote (juce::String note) { emptyNote = std::move (note); }
        void setShowEmptyNote (bool show) { showNote = show; }
        void setTitle (const juce::String&);
        void setChips (const juce::StringArray& labels, bool outlined = false);
        void setSelected (int index);   // -1 for none
        int getSelected() const { return selected; }
        int heightForWidth (int width) const;

        std::function<void (int)> onClick, onMenu;

        int dropChipCount = 0;
        std::function<void (juce::String, int)> onPresetDrop;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragMove (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int chipAt (juce::Point<int>) const;
        static constexpr int kTitleHeight = 20, kBottomPad = 8, kSidePad = 10;
        juce::String title, emptyNote;
        bool showNote = false;
        int chipsTop() const { return kTitleHeight + (showNote ? 36 : 0); }
        juce::StringArray chips;
        juce::Array<juce::Rectangle<int>> rects;
        bool outline = false;
        int selected = -1, dropChip = -1;
    };
}
