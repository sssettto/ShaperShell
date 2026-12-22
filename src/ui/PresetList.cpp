#include "Typography.h"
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
    hover = pressed = {};
    pressedPreset.clear();
    insertion = -1;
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
        g.setFont (type::control());
        g.drawText (empty, getLocalBounds().reduced (kBrowserInset, 0).removeFromTop (kRowHeight), juce::Justification::centredLeft);
    }
    if (! catalog || rows.empty()) return;
    const auto clip = g.getClipBounds();
    auto current = currentId ? currentId() : juce::String();
    if (auto index = catalog->indexOfId (current); index >= 0) current = catalog->entries[(size_t) index].id;
    const int first = juce::jmax (0, clip.getY() / kRowHeight);
    const int last = juce::jmin (numRows() - 1, clip.getBottom() / kRowHeight);
    for (int row = first; row <= last; ++row)
    {
        auto* e = entry (row);
        auto r = rowBounds (row);
        const bool isCurrent = current.isNotEmpty() && e->id == current;
        const bool hot = row == hover.row && (pressed.row < 0 || pressed == hover);
        const bool down = hot && pressed.row == row;
        if (isCurrent || hot)
        {
            g.setColour (down ? p.chip : isCurrent ? (hot ? p.line : p.selectedChip) : p.panel);
            g.fillRect (r);
            if (isCurrent) { g.setColour (p.accent); g.fillRect (r.withWidth (2)); }
        }
        const auto heart = heartArea (row);
        auto content = r.withTrimmedLeft (heart.getRight() + 3).withRight (menuArea (row).getX());

        // Keep each module in the same column, even when the chain order changes.
        static const juce::StringArray columns { "time", "pitch", "drive", "noise", "filter", "liquid",
                                                 "crush", "volume", "pan", "reverb", "width", "compressor" };
        const int strip = juce::jmin (84, content.getWidth() * 2 / 5);
        const float pitch = (float) strip / (float) columns.size();
        const float diameter = juce::jmin (5.0f, pitch * 0.72f);
        const float start = (float) content.removeFromRight (strip).getX();
        // Preserve the empty slots when the row surface approaches their resting colour.
        const auto emptySlot = down || (isCurrent && hot) ? p.bar : isCurrent || hot ? p.chip : p.emptyDot;
        for (int i = 0; i < columns.size(); ++i)
        {
            const auto& id = columns[i];
            const bool active = e->modules.contains (id) || (id == "compressor" && e->modules.contains ("oscilloscope"));
            g.setColour (active ? moduleColour (id) : emptySlot);
            g.fillEllipse (start + ((float) i + 0.5f) * pitch - diameter / 2,
                           (float) r.getCentreY() - diameter / 2, diameter, diameter);
        }

        content.removeFromRight (kChipGap);
        const auto font = type::result();
        g.setFont (font);
        g.setColour (isCurrent ? juce::Colours::white : hot ? p.text : p.resultText);
        g.drawText (e->name, content, juce::Justification::centredLeft, true);
        if (origin && e->origin.isNotEmpty())
        {
            const auto suffix = "[" + e->origin + "]";
            const auto caption = type::caption();
            const int offset = (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, e->name)) + kChipGap;
            if (offset + (int) std::ceil (juce::GlyphArrangement::getStringWidth (caption, suffix)) <= content.getWidth())
            {
                g.setColour (p.textFaint);
                g.setFont (caption);
                g.drawText (suffix, content.withTrimmedLeft (offset), juce::Justification::centredLeft);
            }
        }

        const bool fav = isFavourite && isFavourite (e->key);
        drawFavourite (g, heart.toFloat(), fav, hot && hover.part == Part::Heart, down, hot || isCurrent);
        g.setColour (hot && hover.part == Part::Menu ? p.text : hot || isCurrent ? p.textDim : p.textFaint);
        drawMore (g, menuArea (row).toFloat().getCentre(), 2.75f);
    }
    if (insertion >= 0)
    {
        g.setColour (p.accent);
        g.fillRect (4, insertion * kRowHeight, juce::jmax (0, getWidth() - 8), 2);
    }
}

PresetList::Target PresetList::targetAt (juce::Point<int> pt) const
{
    const int row = pt.y / kRowHeight;
    if (! getLocalBounds().contains (pt) || row >= numRows()) return {};
    return { row, heartArea (row).contains (pt) ? Part::Heart
                  : menuArea (row).contains (pt) ? Part::Menu : Part::Name };
}

void PresetList::mouseDown (const juce::MouseEvent& e)
{
    dragged = false;
    pressedPreset.clear();
    mouseMove (e);
    pressed = hover;
    if (pressed.row < 0) return;
    repaint (rowBounds (pressed.row));
    if (pressed.part == Part::Name && e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu())
        pressedPreset = entry (pressed.row)->id;
}

void PresetList::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragged) mouseMove (e);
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
    mouseExit (e);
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
    mouseMove (e);
    const bool activate = pressed.row >= 0 && pressed == hover && ! dragged && ! e.mouseWasDraggedSinceMouseDown();
    if (pressed.row >= 0) repaint (rowBounds (pressed.row));
    pressed = {};
    pressedPreset.clear();
    if (! activate) return;
    const int row = hover.row;
    if (e.mods.isPopupMenu() || hover.part == Part::Menu) { if (onMenu) onMenu (row); }
    else if (hover.part == Part::Heart) { if (onToggleFavourite) onToggleFavourite (row); }
    else if (onLoad) onLoad (row);
}

void PresetList::mouseMove (const juce::MouseEvent& e)
{
    const auto target = targetAt (e.getPosition());
    if (target == hover) return;
    if (hover.row >= 0) repaint (rowBounds (hover.row));
    hover = target;
    if (hover.row >= 0) repaint (rowBounds (hover.row));
}

void PresetList::mouseExit (const juce::MouseEvent&)
{
    if (hover.row >= 0) repaint (rowBounds (hover.row));
    hover = {};
}
}
