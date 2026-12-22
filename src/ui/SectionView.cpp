#include "SectionView.h"
#include "Palette.h"

namespace shapershell::ui
{
juce::Font chipFont() { return juce::Font (juce::FontOptions (12.0f)); }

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
}

namespace shapershell::ui
{
void SectionView::setTitle (const juce::String& t) { title = t; repaint(); }

void SectionView::setChips (const juce::StringArray& labels, bool outlined)
{
    chips = labels;
    outline = outlined;
    if (selected >= chips.size()) selected = -1;
    resized();
    repaint();
}

void SectionView::setSelected (int i) { if (selected != i) { selected = i; repaint(); } }

int SectionView::heightForWidth (int width) const
{
    juce::Array<juce::Rectangle<int>> r;
    return chipsTop() + layoutChips (chips, width - 2 * kSidePad, r) + kBottomPad;
}

void SectionView::resized()
{
    layoutChips (chips, getWidth() - 2 * kSidePad, rects);
    for (auto& r : rects) r.translate (kSidePad, chipsTop());
}

void SectionView::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    g.setColour (p.textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (title, kSidePad, 4, getWidth() - 2 * kSidePad, kTitleHeight - 6, juce::Justification::centredLeft);
    if (showNote)
    {
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (emptyNote, { kSidePad, kTitleHeight, getWidth() - 2 * kSidePad, 34 },
                          juce::Justification::topLeft, 2);
    }
    g.setFont (chipFont());
    for (int i = 0; i < chips.size(); ++i)
    {
        auto r = rects[i].toFloat();
        const float rad = r.getHeight() * 0.5f;
        g.setColour (outline ? p.bar : p.chip);
        g.fillRoundedRectangle (r, rad);
        if (i == selected || i == dropChip || outline)
        {
            g.setColour (i == selected || i == dropChip ? p.accent : p.line);
            g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        }
        g.setColour (p.text);
        g.drawFittedText (chips[i], rects[i].reduced (kChipPadX, 0), juce::Justification::centred, 1, 1.0f);
    }
}

int SectionView::chipAt (juce::Point<int> pt) const
{
    for (int i = 0; i < rects.size(); ++i)
        if (rects[i].contains (pt)) return i;
    return -1;
}

void SectionView::mouseUp (const juce::MouseEvent& e)
{
    auto i = chipAt (e.getPosition());
    if (i < 0) return;
    if (e.mods.isPopupMenu()) { if (onMenu) onMenu (i); }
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
