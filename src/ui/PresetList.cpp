#include "PresetList.h"
#include "LookAndFeel.h"

namespace shapershell::ui
{
void PresetList::setRows (std::shared_ptr<const Catalog> c, std::vector<int> r, bool showOrigin, const juce::String& emptyMessage)
{
    catalog = std::move (c);
    rows = std::move (r);
    origin = showOrigin;
    empty = emptyMessage;
    hover = -1;
    repaint();
}

const CatalogEntry* PresetList::entry (int row) const
{
    if (catalog == nullptr || row < 0 || row >= numRows()) return nullptr;
    return &catalog->entries[(size_t) rows[(size_t) row]];
}

int PresetList::rowOfId (const juce::String& id) const
{
    if (catalog == nullptr) return -1;
    const auto index = catalog->indexOfId (id);
    const auto canonical = index >= 0 ? catalog->entries[(size_t) index].id : id;
    for (int i = 0; i < numRows(); ++i)
        if (entry (i)->id == canonical) return i;
    return -1;
}

void PresetList::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    if (rows.empty())
    {
        g.setColour (p.textFaint);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (empty, getLocalBounds().reduced (10, 0).removeFromTop (kRowHeight), juce::Justification::centredLeft);
    }
    const auto clip = g.getClipBounds();
    auto current = currentId ? currentId() : juce::String();
    if (auto index = catalog->indexOfId (current); index >= 0) current = catalog->entries[(size_t) index].id;
    const int first = juce::jmax (0, clip.getY() / kRowHeight);
    const int last = juce::jmin (numRows() - 1, clip.getBottom() / kRowHeight);
    for (int row = first; row <= last; ++row)
    {
        auto* e = entry (row);
        auto r = rowBounds (row);
        const bool isCurrent = e->id == current;
        if (isCurrent || row == hover)
        {
            g.setColour (isCurrent ? p.chip : p.chip.withAlpha (0.5f));
            g.fillRect (r);
            if (isCurrent) { g.setColour (p.accent); g.fillRect (r.withWidth (2)); }
        }
        auto content = r.reduced (10, 0);
        auto heart = heartArea (row);
        content.setRight (menuArea (row).getX());

        // module dots
        auto dots = content.removeFromLeft (juce::jmin (6, e->modules.size()) * 9 + 4);
        int x = dots.getX();
        for (int m = 0; m < juce::jmin (6, e->modules.size()); ++m, x += 9)
        {
            g.setColour (moduleColour (e->modules[m]));
            g.fillEllipse ((float) x, (float) r.getCentreY() - 3.0f, 6.0f, 6.0f);
        }

        g.setFont (juce::FontOptions (12.5f));
        if (origin)
        {
            auto o = content.removeFromRight (juce::jmin (110, content.getWidth() / 2));
            g.setColour (p.textFaint);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (e->origin, o, juce::Justification::centredRight, true);
            g.setFont (juce::FontOptions (12.5f));
        }
        g.setColour (p.text);
        g.drawText (e->name, content, juce::Justification::centredLeft, true);

        const bool fav = isFavourite && isFavourite (e->key);
        auto hp = heartPath (heart.toFloat().withSizeKeepingCentre (12.0f, 11.0f));
        if (fav) { g.setColour (p.accent); g.fillPath (hp); }
        else if (row == hover || isCurrent) { g.setColour (p.textDim); g.strokePath (hp, juce::PathStrokeType (1.2f)); }
        if (row == hover || isCurrent)
        {
            g.setColour (p.textDim);
            g.drawText (juce::String::fromUTF8 ("⋯"), menuArea (row), juce::Justification::centred);
        }
    }
    if (insertion >= 0)
    {
        g.setColour (p.accent);
        g.fillRect (4, insertion * kRowHeight, juce::jmax (0, getWidth() - 8), 2);
    }
}

void PresetList::mouseDown (const juce::MouseEvent& e)
{
    dragged = false;
    pressedPreset.clear();
    const int row = e.y / kRowHeight;
    if (e.y >= 0 && row < numRows() && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu()
        && ! heartArea (row).contains (e.getPosition()) && ! menuArea (row).contains (e.getPosition()))
        pressedPreset = entry (row)->id;
}

void PresetList::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged)
    {
        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
        {
            const auto point = viewport->getLocalPoint (this, e.getPosition());
            viewport->autoScroll (point.x, point.y, 28, 12);
        }
        return;
    }
    if (pressedPreset.isEmpty() || e.getDistanceFromDragStart() < 6) return;
    const int row = rowOfId (pressedPreset);
    auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this);
    if (row < 0 || container == nullptr) return;
    dragged = true;
    container->startDragging ("preset:" + pressedPreset, this, juce::ScaledImage (createComponentSnapshot (rowBounds (row))),
                              false, nullptr, &e.source);
}

bool PresetList::isInterestedInDragSource (const SourceDetails& d)
{
    return canDrop && d.sourceComponent == this && d.description.toString().startsWith ("preset:");
}

void PresetList::itemDragMove (const SourceDetails& d)
{
    insertion = insertIndexAt (d.localPosition.y);
    repaint();
}

void PresetList::itemDragExit (const SourceDetails&)
{
    insertion = -1;
    repaint();
}

void PresetList::itemDropped (const SourceDetails& d)
{
    itemDragExit (d);
    if (isInterestedInDragSource (d) && onDrop)
        onDrop (d.description.toString().substring (7), insertIndexAt (d.localPosition.y));
}

void PresetList::mouseUp (const juce::MouseEvent& e)
{
    const int row = e.y / kRowHeight;
    if (dragged || e.mouseWasDraggedSinceMouseDown() || e.y < 0 || row >= numRows()) return;
    if (e.mods.isPopupMenu() || menuArea (row).contains (e.getPosition()))
    {
        if (onMenu) onMenu (row);
    }
    else if (heartArea (row).contains (e.getPosition())) { if (onToggleFavourite) onToggleFavourite (row); }
    else if (onLoad) onLoad (row);
    repaint (rowBounds (row));
}

void PresetList::mouseMove (const juce::MouseEvent& e)
{
    const int row = e.y / kRowHeight;
    if (row == hover) return;
    if (hover >= 0) repaint (rowBounds (hover));
    hover = row < numRows() ? row : -1;
    if (hover >= 0) repaint (rowBounds (hover));
}

void PresetList::mouseExit (const juce::MouseEvent&)
{
    if (hover >= 0) repaint (rowBounds (hover));
    hover = -1;
}
}
