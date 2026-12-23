#include "LookAndFeel.h"
#include "BrowserGeometry.h"

namespace shapershell::ui
{
Palette& Palette::current()
{
    static Palette p;
    return p;
}

juce::Colour moduleColour (const juce::String& m)
{
    static const std::map<juce::String, juce::uint32> colours {
        { "time", 0xff79c944 }, { "pitch", 0xffdd3aef }, { "drive", 0xffff403f }, { "noise", 0xff6c6eff },
        { "filter", 0xff47acf5 }, { "liquid", 0xff3ed4bb }, { "crush", 0xffa552ff }, { "volume", 0xffffe12f },
        { "pan", 0xffe85c38 }, { "reverb", 0xff43e274 }, { "width", 0xffec49a1 }, { "compressor", 0xffec7811 } };
    auto it = colours.find (m);
    return it != colours.end() ? juce::Colour (it->second) : Palette::current().textDim;
}

ShellLookAndFeel::ShellLookAndFeel() { applyPalette(); }

void ShellLookAndFeel::applyPalette()
{
    auto& p = Palette::current();
    setColourScheme ({ p.panel, p.background, p.bar, p.line, p.text, p.chip, p.text, p.accent, p.text });
    setColour (juce::TextEditor::backgroundColourId, p.background);
    setColour (juce::TextEditor::outlineColourId, p.line);
    setColour (juce::TextEditor::focusedOutlineColourId, p.accent);
    setColour (juce::TextEditor::textColourId, p.text);
    setColour (juce::TextButton::buttonColourId, p.button);
    setColour (juce::TextButton::buttonOnColourId, p.accent);
    setColour (juce::TextButton::textColourOffId, p.chipText);
    setColour (juce::TextButton::textColourOnId, p.bar);
    setColour (juce::Label::textColourId, p.text);
    // Leave the native window transparent outside the rounded menu surface.
    setColour (juce::PopupMenu::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.chip);
    setColour (juce::PopupMenu::textColourId, p.groupText);
    setColour (juce::PopupMenu::highlightedTextColourId, p.text);
    setColour (juce::AlertWindow::backgroundColourId, p.bar);
    setColour (juce::AlertWindow::textColourId, p.text);
    setColour (juce::AlertWindow::outlineColourId, p.line);
    setColour (juce::ScrollBar::thumbColourId, p.thumb);
}

namespace
{
    constexpr int tipPadX = 9, tipPadY = 5;

    juce::TextLayout tooltipLayout (const juce::String& text, int width)
    {
        juce::AttributedString lines;
        lines.append (text, type::caption(), Palette::current().groupText);
        lines.setLineSpacing (2.0f);
        // Allow a break within a word when a single preset name exceeds the line.
        lines.setWordWrap (juce::AttributedString::byChar);
        juce::TextLayout layout;
        layout.createLayout (lines, (float) width);
        return layout;
    }
}

juce::Rectangle<int> ShellLookAndFeel::getTooltipBounds (const juce::String& text, juce::Point<int> pointer,
                                                         juce::Rectangle<int> parent)
{
    const auto area = parent.reduced (6);
    const int maxWidth = juce::jlimit (1, 238, area.getWidth() - 2 * tipPadX);
    const auto layout = tooltipLayout (text, maxWidth);
    const int width = (int) std::ceil (layout.getWidth()) + 2 * tipPadX;
    const int height = (int) std::ceil (layout.getHeight()) + 2 * tipPadY;
    const int y = pointer.y + 20 + height <= area.getBottom() ? pointer.y + 20 : pointer.y - height - 16;
    return juce::Rectangle<int> (pointer.x + 12, y, width, height).constrainedWithin (area);
}

void ShellLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    drawPopupMenuBackground (g, width, height);
    const auto inner = juce::Rectangle<int> (width, height).reduced (tipPadX, tipPadY);
    tooltipLayout (text, inner.getWidth()).draw (g, inner.toFloat());
}

void ShellLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool separator, int standardHeight,
                                                  int& width, int& height)
{
    const auto ink = juce::GlyphArrangement::getStringWidth (getPopupMenuFont(), text);
    width = juce::jmax (134, (int) std::ceil (ink) + 2 * kBrowserInset + 18);
    height = separator ? 9 : juce::jmax (kChipHeight, standardHeight);
}

void ShellLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    const auto& p = Palette::current();
    const juce::Rectangle<float> bounds ((float) width, (float) height);
    g.setColour (p.shelf);
    g.fillRoundedRectangle (bounds, kControlRadius);
    g.setColour (p.button);
    g.drawRoundedRectangle (bounds.reduced (0.5f), kControlRadius, 1.0f);
}

void ShellLookAndFeel::drawPopupMenuItemWithOptions (juce::Graphics& g, const juce::Rectangle<int>& area,
                                                     bool highlighted, const juce::PopupMenu::Item& item,
                                                     const juce::PopupMenu::Options& options)
{
    if (item.image != nullptr || item.shortcutKeyDescription.isNotEmpty())
    {
        LookAndFeel_V4::drawPopupMenuItemWithOptions (g, area, highlighted, item, options);
        return;
    }

    const auto& p = Palette::current();
    auto row = area.reduced (kBrowserInset, 0);
    if (item.isSeparator)
    {
        g.setColour (p.line);
        g.fillRect (row.withY (row.getCentreY()).withHeight (1));
        return;
    }

    const bool hot = item.isEnabled && highlighted;
    if (hot)
    {
        g.setColour (findColour (juce::PopupMenu::highlightedBackgroundColourId));
        g.fillRoundedRectangle (area.reduced (getPopupMenuBorderSize(), 0).toFloat(), kControlRadius);
    }
    const auto colour = findColour (hot ? juce::PopupMenu::highlightedTextColourId : juce::PopupMenu::textColourId);
    g.setColour (item.isEnabled ? colour : p.textFaint);
    g.setFont (getPopupMenuFont());
    const auto mark = row.removeFromRight (10).toFloat().getCentre();
    g.drawText (item.text, row.withTrimmedRight (8), juce::Justification::centredLeft);
    if (item.subMenu != nullptr)
        drawChevron (g, mark, 0.0f);
    else if (item.isTicked)
    {
        juce::Path tick;
        tick.startNewSubPath (-5, 0);
        tick.lineTo (-1.5f, 3.5f);
        tick.lineTo (5, -4);
        g.setColour (item.isEnabled ? p.accent : p.textFaint);
        g.strokePath (tick, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved),
                      juce::AffineTransform::translation (mark));
    }
}

void ShellLookAndFeel::drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& name)
{
    g.setColour (Palette::current().groupText);
    g.setFont (type::group());
    g.drawText (name.toUpperCase(), area.withTrimmedLeft (kBrowserInset - getPopupMenuBorderSize()), juce::Justification::centredLeft);
}

void ShellLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int, int, juce::TextEditor& editor)
{
    g.setColour (editor.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (editor.getLocalBounds().toFloat(), kControlRadius);
}

void ShellLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int, int, juce::TextEditor& editor)
{
    const bool focused = showsFocus (editor) && ! editor.isReadOnly();
    g.setColour (editor.findColour (focused ? juce::TextEditor::focusedOutlineColourId : juce::TextEditor::outlineColourId));
    const float stroke = focused ? 1.25f : 1.0f;
    g.drawRoundedRectangle (editor.getLocalBounds().toFloat().reduced (stroke / 2), kControlRadius, stroke);
}

void ShellLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    if (! b.isEnabled()) return;
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto& p = Palette::current();
    g.setColour (down ? p.selectedChip : over ? p.thumb : base);
    g.fillRoundedRectangle (r, kControlRadius);
    if (showsFocus (b))
    {
        g.setColour (p.accent);
        g.drawRoundedRectangle (r, kControlRadius, 1.0f);
    }
}

IconButton::IconButton (const juce::String& name, Icon i) : Button (name), icon (i) { setTooltip (name); }

void drawMore (juce::Graphics& g, juce::Point<float> centre, float diameter)
{
    for (int i = -1; i <= 1; ++i)
        g.fillEllipse (centre.x + (float) i * diameter * 2.4f - diameter / 2,
                       centre.y - diameter / 2, diameter, diameter);
}

void drawChevron (juce::Graphics& g, juce::Point<float> centre, float angle)
{
    juce::Path arrow;
    arrow.startNewSubPath (-2.25f, -4.75f);
    arrow.lineTo (2.25f, 0);
    arrow.lineTo (-2.25f, 4.75f);
    g.strokePath (arrow, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved),
                  juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void drawFavourite (juce::Graphics& g, juce::Rectangle<float> heart, bool fav, bool overHeart, bool down, bool outlined)
{
    const auto& p = Palette::current();
    auto hp = heartPath (heart.withSizeKeepingCentre (14.0f, 12.0f));
    if (fav || (down && overHeart))
    {
        g.setColour (overHeart && fav ? p.favourite.withAlpha (0.65f) : p.favourite);
        g.fillPath (hp);
    }
    else if (outlined)
    {
        g.setColour (overHeart ? p.favourite : p.textDim);
        g.strokePath (hp, juce::PathStrokeType (1.2f));
    }
    else
    {
        g.setColour (p.chip);
        g.fillPath (hp);
    }
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& p = Palette::current();
    const auto bounds = getLocalBounds().toFloat();
    if (icon == Icon::Heart)
    {
        getLookAndFeel().drawButtonBackground (g, *this, juce::Colours::transparentBlack, over, down);
        if (! isEnabled()) g.beginTransparencyLayer (0.35f);
        drawFavourite (g, bounds, getToggleState(), over && isEnabled(), down, true);
        if (! isEnabled()) g.endTransparencyLayer();
        return;
    }
    const bool navigation = icon == Icon::Previous || icon == Icon::Next;
    const bool action = icon == Icon::Back || icon == Icon::Forward || icon == Icon::Dice || icon == Icon::More || icon == Icon::Menu;
    const auto base = action ? p.shelf : p.button;
    const bool active = getToggleState();
    const auto* theme = dynamic_cast<ShellLookAndFeel*> (&getLookAndFeel());
    const bool focused = theme != nullptr && theme->showsFocus (*this);
    const auto surface = down ? p.background : active ? p.selectedChip
                         : over ? (action ? p.chip : p.thumb) : base;
    if (! navigation || over || down)
    {
        g.setColour (surface);
        g.fillRoundedRectangle (bounds, kControlRadius);
    }

    if (active || focused)
    {
        g.setColour (p.accent);
        g.drawRoundedRectangle (bounds.reduced (0.625f), kControlRadius, 1.25f);
    }

    // Work in logical units centred on the glyph, independent of the hit area.
    juce::Graphics::ScopedSaveState state (g);
    const auto scale = navigation || icon == Icon::Gear ? 1.0f : 0.84f;
    g.addTransform (juce::AffineTransform::scale (scale).translated (bounds.getCentreX(), bounds.getCentreY()));
    g.setColour (! isEnabled() ? p.thumb : active || down ? juce::Colours::white
                 : over ? p.text : icon == Icon::Close ? p.chipText : p.textDim);
    constexpr float pi = juce::MathConstants<float>::pi;
    const juce::PathStrokeType stroke (1.25f, juce::PathStrokeType::curved);
    juce::Path path;
    switch (icon)
    {
        case Icon::Heart: break; // Painted at full size above.
        case Icon::Close:
            path.startNewSubPath (-8, -8);
            path.lineTo (8, 8);
            path.startNewSubPath (8, -8);
            path.lineTo (-8, 8);
            g.strokePath (path, stroke);
            break;

        case Icon::Back:
        case Icon::Forward:
            path.startNewSubPath (-2, -8);
            path.lineTo (-7, -3);
            path.lineTo (-2, 2);
            path.startNewSubPath (-7, -3);
            path.lineTo (1, -3);
            path.cubicTo (9, -3, 9, 7, 1, 7);
            path.lineTo (-2, 7);
            g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved),
                          juce::AffineTransform::scale (icon == Icon::Back ? 1.0f : -1.0f, 1.0f));
            break;

        case Icon::Previous:
        case Icon::Next:
            drawChevron (g, {}, icon == Icon::Next ? 0.0f : pi);
            break;

        case Icon::Refresh:
        {
            // Two opposing arcs, each ending in a solid tangent arrowhead.
            path.addCentredArc (0, 0, 8.25f, 8.25f, 0, -0.44f, 2.11f, true);
            juce::Path head;
            head.addTriangle (4.6f, 3.2f, 8.9f, 5.2f, 5.1f, 6.9f);
            for (float angle : { 0.0f, pi })
            {
                auto turn = juce::AffineTransform::rotation (angle);
                g.strokePath (path, stroke, turn);
                g.fillPath (head, turn);
            }
            break;
        }

        case Icon::Gear:
            path.addEllipse (-5, -5, 10, 10);
            for (int i = 0; i < 8; ++i)
            {
                juce::Path tooth;
                tooth.addRoundedRectangle (-1, -7, 2, 3.5f, 0.65f);
                path.addPath (tooth, juce::AffineTransform::rotation ((float) i * pi / 4));
            }
            g.fillPath (path);
            g.setColour (surface);
            g.fillEllipse (-3.1f, -3.1f, 6.2f, 6.2f);
            break;

        case Icon::Dice:
            g.addTransform (juce::AffineTransform::rotation (-pi / 8));
            g.drawRoundedRectangle (-6.25f, -6.25f, 12.5f, 12.5f, 1.5f, 1.25f);
            g.fillEllipse (-1.2f, -1.2f, 2.4f, 2.4f);
            for (float x : { -3.2f, 3.2f })
                for (float y : { -3.2f, 3.2f })
                    g.fillEllipse (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
            break;

        case Icon::Menu:
            drawChevron (g, {}, pi / 2);
            break;

        case Icon::More:
            drawMore (g, {}, 3.6f);
            break;
    }
}

juce::Path heartPath (juce::Rectangle<float> a)
{
    juce::Path p;
    p.startNewSubPath (8.5f, 15);
    p.lineTo (1.4f, 8);
    p.cubicTo (0.5f, 7.1f, 0, 6, 0, 4.6f);
    p.cubicTo (0, 2, 2, 0, 4.6f, 0);
    p.cubicTo (6.2f, 0, 7.5f, 0.7f, 8.5f, 2);
    p.cubicTo (9.5f, 0.7f, 10.8f, 0, 12.4f, 0);
    p.cubicTo (15, 0, 17, 2, 17, 4.6f);
    p.cubicTo (17, 6, 16.5f, 7.1f, 15.6f, 8);
    p.closeSubPath();
    p.scaleToFit (a.getX(), a.getY(), a.getWidth(), a.getHeight(), false);
    return p;
}
}
