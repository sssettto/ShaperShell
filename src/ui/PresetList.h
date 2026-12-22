#pragma once
#include "core/Catalog.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    // Rows of presets: module dots, name, (origin), heart. Paints only the visible rows, so it
    // can be as tall as the list (the browser's Viewport scrolls it).
    class PresetList : public juce::Component, public juce::TooltipClient, public juce::DragAndDropTarget
    {
    public:
        static constexpr int kRowHeight = 24;

        void setRows (std::shared_ptr<const Catalog>, std::vector<int> entryIndexes, bool showOrigin,
                      const juce::String& emptyMessage);
        int numRows() const { return (int) rows.size(); }
        const CatalogEntry* entry (int row) const;
        int rowOfId (const juce::String& id) const;
        juce::Rectangle<int> rowBounds (int row) const { return { 0, row * kRowHeight, getWidth(), kRowHeight }; }
        int preferredHeight() const { return juce::jmax (1, numRows()) * kRowHeight + 6; }

        juce::Rectangle<int> menuArea (int row) const
        {
            return rowBounds (row).withRight (heartArea (row).getX()).removeFromRight (22)
                                   .withSizeKeepingCentre (22, 22);
        }
        int insertIndexAt (int y) const { return juce::jlimit (0, numRows(), (y + kRowHeight / 2) / kRowHeight); }
        std::function<void (int row)> onLoad, onToggleFavourite, onMenu;
        std::function<void (juce::String, int)> onDrop;
        bool canDrop = false;
        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragMove (const SourceDetails&) override;
        void itemDragExit (const SourceDetails&) override;
        void itemDropped (const SourceDetails&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        std::function<bool (const juce::String& key)> isFavourite;
        std::function<juce::String()> currentId;

        juce::String getTooltip() override
        {
            const auto p = getMouseXYRelative();
            const int row = p.y / kRowHeight;
            if (p.y >= 0 && row < numRows() && heartArea (row).contains (p))
                return isFavourite && isFavourite (entry (row)->key) ? "Remove from favourites" : "Add to favourites";
            if (p.y >= 0 && row < numRows() && menuArea (row).contains (p)) return "Preset actions";
            return {};
        }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<int> heartArea (int row) const { return rowBounds (row).removeFromRight (30); }
        std::shared_ptr<const Catalog> catalog;
        std::vector<int> rows;
        bool origin = false;
        juce::String empty;
        int hover = -1, insertion = -1;
        juce::String pressedPreset;
        bool dragged = false;
    };
}
