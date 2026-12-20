#include "LookAndFeel.h"

namespace shapershell::ui
{
Palette& Palette::current()
{
    static Palette p;
    return p;
}

void Palette::applyTheme (const Theme& t)
{
    auto mapper = std::make_shared<const ThemeMapper> (t);
    Palette p;
    for (auto* c : { &p.background, &p.panel, &p.bar, &p.chip, &p.line, &p.text, &p.textDim, &p.textFaint, &p.accent })
        *c = mapper->map (*c);
    p.mapper = std::move (mapper);
    current() = p;
}

juce::Colour moduleColour (const juce::String& m)
{
    static const std::map<juce::String, juce::uint32> colours {
        { "time", 0xff7ac943 }, { "pitch", 0xffc64ae0 }, { "drive", 0xfff0453a }, { "noise", 0xff4a6cf2 },
        { "filter", 0xff47acf5 }, { "liquid", 0xff3ec98a }, { "crush", 0xff7a5cff }, { "volume", 0xffffe12e },
        { "pan", 0xffe85c38 }, { "reverb", 0xff44e274 }, { "width", 0xffe03d7a }, { "compressor", 0xffec7a12 } };
    auto it = colours.find (m);
    if (it == colours.end()) return Palette::current().textDim;
    auto& mapper = Palette::current().mapper;
    return mapper != nullptr ? mapper->map (juce::Colour (it->second)) : juce::Colour (it->second);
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
    setColour (juce::TextButton::buttonColourId, p.chip);
    setColour (juce::TextButton::buttonOnColourId, p.accent);
    setColour (juce::TextButton::textColourOffId, p.text);
    setColour (juce::TextButton::textColourOnId, p.bar);
    setColour (juce::Label::textColourId, p.text);
    setColour (juce::PopupMenu::backgroundColourId, p.bar);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, p.chip);
    setColour (juce::PopupMenu::textColourId, p.text);
    setColour (juce::PopupMenu::highlightedTextColourId, p.text);
    setColour (juce::AlertWindow::backgroundColourId, p.bar);
    setColour (juce::AlertWindow::textColourId, p.text);
    setColour (juce::AlertWindow::outlineColourId, p.line);
    setColour (juce::ScrollBar::thumbColourId, p.line);
}

void ShellLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = base;
    if (down) c = c.brighter (0.15f); else if (over) c = c.brighter (0.08f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Palette::current().line);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
}

IconButton::IconButton (const juce::String& name, Icon i) : Button (name), icon (i) { setTooltip (name); }

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto& p = Palette::current();
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    if (over || down)
    {
        g.setColour (p.chip.brighter (down ? 0.15f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
    }
    g.setColour (over ? p.text : p.textDim);
    auto c = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.28f;
    juce::Path path;
    const juce::PathStrokeType stroke (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    switch (icon)
    {
        case Icon::Refresh:
        {
            path.addCentredArc (c.x, c.y, s, s, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.2f, true);
            g.strokePath (path, stroke);
            juce::Path head;
            auto tip = c + juce::Point<float> (s * std::sin (0.6f), -s * std::cos (0.6f));
            head.addTriangle (tip.x - 3.5f, tip.y - 3.0f, tip.x + 2.5f, tip.y - 1.0f, tip.x - 1.0f, tip.y + 3.0f);
            g.fillPath (head);
            return;
        }
        case Icon::Collapse:
        case Icon::Expand:
        {
            const float d = icon == Icon::Collapse ? 1.0f : -1.0f;
            for (float off : { -s * 0.55f, s * 0.55f })
            {
                path.startNewSubPath (c.x + off + d * s * 0.45f, c.y - s);
                path.lineTo (c.x + off - d * s * 0.45f, c.y);
                path.lineTo (c.x + off + d * s * 0.45f, c.y + s);
            }
            g.strokePath (path, stroke);
            return;
        }
        case Icon::Previous:
        case Icon::Next:
        {
            const float d = icon == Icon::Next ? 1.0f : -1.0f;
            path.startNewSubPath (c.x - d * s * 0.5f, c.y - s);
            path.lineTo (c.x + d * s * 0.5f, c.y);
            path.lineTo (c.x - d * s * 0.5f, c.y + s);
            g.strokePath (path, stroke);
            return;
        }
        case Icon::Gear:
        {
            const float r = s * 0.62f;
            g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), 1.4f);
            g.drawEllipse (juce::Rectangle<float> (r * 0.7f, r * 0.7f).withCentre (c), 1.2f);
            for (int i = 0; i < 8; ++i)
            {
                const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
                const juce::Point<float> dir (std::sin (a), -std::cos (a));
                path.startNewSubPath (c + dir * r);
                path.lineTo (c + dir * (r + s * 0.35f));
            }
            g.strokePath (path, juce::PathStrokeType (2.0f));
            return;
        }
        case Icon::Dice:
        {
            auto box = juce::Rectangle<float> (s * 2.4f, s * 2.4f).withCentre (c);
            path.addRoundedRectangle (box, 2.5f);
            g.strokePath (path, juce::PathStrokeType (1.4f));
            const float q = box.getWidth() * 0.27f;
            for (auto pt : { c, c + juce::Point<float> (-q, -q), c + juce::Point<float> (q, q),
                             c + juce::Point<float> (q, -q), c + juce::Point<float> (-q, q) })
                g.fillEllipse (pt.x - 1.4f, pt.y - 1.4f, 2.8f, 2.8f);
            return;
        }
    }
}

juce::Path heartPath (juce::Rectangle<float> a)
{
    juce::Path p;
    const float w = a.getWidth(), h = a.getHeight(), x = a.getX(), y = a.getY();
    p.startNewSubPath (x + w * 0.5f, y + h * 0.95f);
    p.cubicTo (x - w * 0.15f, y + h * 0.45f, x + w * 0.15f, y - h * 0.15f, x + w * 0.5f, y + h * 0.25f);
    p.cubicTo (x + w * 0.85f, y - h * 0.15f, x + w * 1.15f, y + h * 0.45f, x + w * 0.5f, y + h * 0.95f);
    p.closeSubPath();
    return p;
}
}
