#pragma once
#include "BrowserGeometry.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    juce::Font chipFont();

    // Lays chips out left to right, wrapping to new rows; a chip wider than `width` is cut
    // to `width`. Fills `out` with one rectangle per label; returns the total height.
    int layoutChips (const juce::StringArray& labels, int width, juce::Array<juce::Rectangle<int>>& out);

    // A titled block of chips that wrap. Click selects; right-click (or ctrl-click) asks for a menu.
    class SectionView : public juce::Component, public juce::TooltipClient, public juce::DragAndDropTarget
    {
    public:
        void setEmptyNote (juce::String note) { emptyNote = std::move (note); }
        void setShowEmptyNote (bool show) { showNote = show; }
        void setTitle (const juce::String&);
        void setChips (const juce::StringArray& labels);
        void setSelected (int index);   // -1 for none
        int getSelected() const { return selected; }
        int heightForWidth (int width) const;

        std::function<void (int)> onClick;
        std::function<void (int, juce::Point<int>)> onMenu;  // chip index and screen position

        int titleHeight = 24;   // more when the title row holds buttons
        int dropChipCount = 0;
        std::function<void (juce::String, int)> onPresetDrop;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragMove (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;

        void paint (juce::Graphics&) override;
        juce::String getTooltip() override;
        void resized() override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int chipAt (juce::Point<int>) const;
        static constexpr int kBottomPad = 10, kSidePad = kBrowserInset;
        juce::String title, emptyNote;
        bool showNote = false;
        int chipsTop() const { return (title.isEmpty() ? 0 : titleHeight) + (showNote ? 36 : 0); }
        juce::StringArray chips;
        juce::Array<juce::Rectangle<int>> rects;
        int selected = -1, dropChip = -1, hover = -1, pressed = -1;
    };
}
