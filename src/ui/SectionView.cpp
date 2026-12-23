#include "Typography.h"
#include "SectionView.h"
#include "Palette.h"

namespace shapershell::ui
{
juce::Font chipFont() { return type::chip(); }

int layoutChips (const juce::StringArray& labels, int width, juce::Array<juce::Rectangle<int>>& out)
{
    out.clearQuick();
    if (labels.isEmpty() || width <= 0) return 0;
    const auto font = chipFont();
    int x = 0, y = 0;
    for (auto& l : labels)
    {
        auto w = juce::jmin (width, (int) std::ceil (juce::GlyphArrangement::getStringWidth (font, l)) + 2 * kChipPadX);
        if (x > 0 && x + w > width) { x = 0; y += kChipHeight + kChipGap; }
        out.add ({ x, y, w, kChipHeight });
        x += w + kChipGap;
    }
    return y + kChipHeight;
}

void SectionView::setTitle (const juce::String& t) { title = t; repaint(); }

void SectionView::setChips (const juce::StringArray& labels)
{
    if (chips != labels) hover = pressed = dropChip = -1;
    chips = labels;
    if (selected >= chips.size()) selected = -1;
    resized();
    repaint();
}

void SectionView::setSelected (int i) { if (selected != i) { selected = i; repaint(); } }

int SectionView::heightForWidth (int width) const
{
    juce::Array<juce::Rectangle<int>> r;
    return chipsTop() + layoutChips (chips, width - kSidePad - kSidePad, r) + kBottomPad;
}

void SectionView::resized()
{
    const int left = kSidePad;
    layoutChips (chips, getWidth() - left - kSidePad, rects);
    for (auto& r : rects) r.translate (left, chipsTop());
}

void SectionView::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    const int left = kSidePad;
    g.setColour (p.groupText);
    g.setFont (type::group());
    if (title.isNotEmpty())
        g.drawText (title.toUpperCase(), left, 4, getWidth() - left - kSidePad, titleHeight - 6, juce::Justification::centredLeft);
    if (showNote)
    {
        g.setFont (type::control());
        g.drawFittedText (emptyNote, { left, titleHeight, getWidth() - left - kSidePad, 34 },
                          juce::Justification::topLeft, 2);
    }
    g.setFont (chipFont());
    for (int i = 0; i < chips.size(); ++i)
    {
        auto r = rects[i].toFloat();
        const float rad = kControlRadius;
        const bool hot = i == hover && (pressed < 0 || pressed == i);
        const bool down = hot && pressed == i;
        const bool marked = i == selected || i == dropChip;
        const auto fill = down ? p.action : i == dropChip ? p.button
                          : marked ? (hot ? p.chip : p.selectedChip) : hot ? p.button : p.chip;
        g.setColour (fill);
        g.fillRoundedRectangle (r, rad);
        if (marked)
        {
            g.setColour (p.accent);
            g.drawRoundedRectangle (r.reduced (0.625f), rad, 1.25f);
        }
        g.setColour (marked || hot ? juce::Colours::white : p.chipText);
        g.drawFittedText (chips[i], rects[i].reduced (kChipPadX, 0), juce::Justification::centred, 1, 1.0f);
    }
}

juce::String SectionView::getTooltip()
{
    const int i = chipAt (getMouseXYRelative());
    if (i >= 0 && juce::GlyphArrangement::getStringWidth (chipFont(), chips[i]) > (float) (rects[i].getWidth() - 2 * kChipPadX))
        return chips[i];
    return {};
}

int SectionView::chipAt (juce::Point<int> pt) const
{
    for (int i = 0; i < rects.size(); ++i)
        if (rects[i].contains (pt)) return i;
    return -1;
}

void SectionView::mouseMove (const juce::MouseEvent& e)
{
    const int i = chipAt (e.getPosition());
    if (hover != i) { hover = i; repaint(); }
}

void SectionView::mouseExit (const juce::MouseEvent&)
{
    hover = -1;
    repaint();
}

void SectionView::mouseDown (const juce::MouseEvent& e)
{
    pressed = hover = chipAt (e.getPosition());
    repaint();
}

void SectionView::mouseDrag (const juce::MouseEvent& e) { mouseMove (e); }

void SectionView::mouseUp (const juce::MouseEvent& e)
{
    const int i = chipAt (e.getPosition());
    const bool activate = i >= 0 && i == pressed && ! e.mouseWasDraggedSinceMouseDown();
    pressed = -1;
    hover = i;
    repaint();
    if (! activate) return;
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu (i, e.getScreenPosition()); }
    else if (onClick) onClick (i);
}

bool SectionView::isInterestedInDragSource (const SourceDetails& d)
{
    return dropChipCount > 0 && onPresetDrop && d.description.toString().startsWith ("preset:");
}

void SectionView::itemDragMove (const SourceDetails& d)
{
    const int index = chipAt (d.localPosition);
    dropChip = index < dropChipCount ? index : -1;
    repaint();
}

void SectionView::itemDragExit (const SourceDetails&)
{
    dropChip = -1;
    repaint();
}

void SectionView::itemDropped (const SourceDetails& d)
{
    const int index = chipAt (d.localPosition);
    itemDragExit (d);
    if (index >= 0 && index < dropChipCount && onPresetDrop)
        onPresetDrop (d.description.toString().substring (7), index);
}
}
