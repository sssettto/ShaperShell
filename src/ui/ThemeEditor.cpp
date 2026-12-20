#include "ThemeEditor.h"
#include "ImportDialog.h"
#include "Palette.h"

namespace shapershell::ui
{
namespace
{
    juce::String displayName (const juce::String& id)
    {
        auto s = id.replaceCharacter ('-', ' ');
        return s.substring (0, 1).toUpperCase() + s.substring (1);
    }
}

// One colour: swatch (click to pick), name, where it shows, and a reset button when changed.
struct ThemeEditor::SlotRow : public juce::Component
{
    SlotRow (ThemeEditor& o, int i) : owner (o), index (i)
    {
        reset.setTooltip ("Back to ShaperBox's own colour");
        reset.onClick = [this] { owner.setSlot (index, std::nullopt); };
        addChildComponent (reset);
    }

    void set (const ThemeSlot& s)
    {
        slot = s;
        reset.setVisible (s.mapped.has_value());
        repaint();
    }

    juce::Rectangle<int> swatch() const { return { 10, 7, 34, 22 }; }

    void paint (juce::Graphics& g) override
    {
        auto& p = Palette::current();
        const auto sw = swatch().toFloat();
        g.setColour (slot.target());
        g.fillRoundedRectangle (sw, 4.0f);
        if (slot.mapped)   // the original, as a corner, so the change is visible
        {
            juce::Path corner;
            corner.addTriangle (sw.getRight() - 11, sw.getBottom(), sw.getRight(), sw.getBottom() - 11, sw.getRight(), sw.getBottom());
            g.setColour (slot.original);
            g.fillPath (corner);
        }
        g.setColour (isMouseOver() ? p.text : p.line);
        g.drawRoundedRectangle (sw, 4.0f, 1.0f);

        auto text = getLocalBounds().withTrimmedLeft (54).withTrimmedRight (reset.isVisible() ? 62 : 8);
        g.setColour (p.text);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (displayName (slot.id), text.removeFromTop (20).withTrimmedTop (3), juce::Justification::bottomLeft, true);
        g.setColour (p.textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (slotDescription (slot.id), text.withTrimmedBottom (3), juce::Justification::topLeft, true);
    }

    void resized() override { reset.setBounds (getWidth() - 60, 8, 52, 20); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mouseWasClicked() && e.x < getWidth() - 64) owner.editSlot (index);
    }

    ThemeEditor& owner;
    const int index;
    ThemeSlot slot;
    juce::TextButton reset { "Reset" };
};

ThemeEditor::ThemeEditor()
{
    chips.setTitle ("Theme");
    chips.onClick = [this] (int i) { if (i >= 0 && i < names.size()) store->setActive (names[i]); };
    addAndMakeVisible (chips);

    duplicateButton.onClick = [this]
    {
        const auto copy = store->duplicate (theme.name);
        if (copy.isNotEmpty()) store->setActive (copy);
    };
    renameButton.onClick = [this]
    {
        const auto from = theme.name;
        juce::Component::SafePointer<ThemeEditor> safe (this);
        askText (dialogParentOrTop(), "Rename theme", "New name for " + from + ":", from, "Rename",
                 [safe, from] (juce::String to)
                 {
                     if (safe == nullptr || to.trim() == from) return;
                     if (! safe->store->rename (from, to))
                         showMessage (safe->dialogParentOrTop(), "Couldn't rename",
                                      "There is already a theme called " + to.trim() + ", or the name can't be used.");
                 });
    };
    trashButton.onClick = [this]
    {
        const auto name = theme.name;
        juce::Component::SafePointer<ThemeEditor> safe (this);
        confirm (dialogParentOrTop(), "Move " + name + " to the Trash?",
                 "The theme goes to the Trash. Windows using it switch to Original.", "Move to Trash",
                 [safe, name] { if (safe != nullptr) safe->store->trash (name); });
    };
    for (auto* b : { &duplicateButton, &renameButton, &trashButton })
        addAndMakeVisible (b);

    note.setFont (juce::FontOptions (11.5f));
    note.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (note);

    const auto slotCount = builtinThemes()[0].slots.size();
    for (int i = 0; i < slotCount; ++i)
        addAndMakeVisible (rows.add (new SlotRow (*this, i)));

    refresh();
}

ThemeEditor::~ThemeEditor()
{
    if (picker != nullptr) picker->removeChangeListener (this);
}

void ThemeEditor::refresh()
{
    theme = store->active();
    names.clear();
    for (auto& t : store->all()) names.add (t.name);
    chips.setChips (names);
    chips.setSelected (names.indexOf (theme.name));

    const bool builtin = isBuiltinTheme (theme.name);
    renameButton.setEnabled (! builtin);
    trashButton.setEnabled (! builtin);
    note.setText (builtin ? "Built-in themes stay as they are: changing a colour makes your own copy."
                          : "Click a colour to change it. Changes are saved at once.",
                  juce::dontSendNotification);
    note.setColour (juce::Label::textColourId, Palette::current().textDim);
    for (int i = 0; i < rows.size() && i < theme.slots.size(); ++i)
        rows[i]->set (theme.slots[i]);
    if (getWidth() > 0) resized();
    repaint();
}

juce::Component& ThemeEditor::dialogParentOrTop()
{
    return dialogParent != nullptr ? *dialogParent : *getTopLevelComponent();
}

int ThemeEditor::heightForWidth (int width) const
{
    return chips.heightForWidth (width) + kButtonsHeight + kNoteHeight + rows.size() * kRowHeight + 8;
}

void ThemeEditor::resized()
{
    const int w = getWidth();
    int y = 0;
    chips.setBounds (0, y, w, chips.heightForWidth (w));
    y += chips.getHeight();
    auto buttons = juce::Rectangle<int> (10, y, w - 20, 26);
    const int bw = (buttons.getWidth() - 10) / 3;
    duplicateButton.setBounds (buttons.removeFromLeft (bw));
    buttons.removeFromLeft (5);
    renameButton.setBounds (buttons.removeFromLeft (bw));
    buttons.removeFromLeft (5);
    trashButton.setBounds (buttons);
    y += kButtonsHeight;
    note.setBounds (6, y, w - 12, kNoteHeight);
    y += kNoteHeight;
    for (auto* r : rows)
    {
        r->setBounds (0, y, w, kRowHeight);
        y += kRowHeight;
    }
}

void ThemeEditor::paint (juce::Graphics& g)
{
    g.setColour (Palette::current().line);
    g.drawHorizontalLine (chips.getHeight() + kButtonsHeight + kNoteHeight - 2, 10.0f, (float) getWidth() - 10);
}

Theme& ThemeEditor::editable()
{
    if (isBuiltinTheme (theme.name))
    {
        const auto copy = store->duplicate (theme.name);
        if (copy.isNotEmpty())
        {
            store->setActive (copy);   // refreshes `theme` to the copy
            theme = *store->find (copy);
        }
    }
    return theme;
}

void ThemeEditor::setSlot (int index, std::optional<juce::Colour> c)
{
    auto& t = editable();
    if (isBuiltinTheme (t.name) || index >= t.slots.size()) return;
    t.slots.getReference (index).mapped = c;
    store->save (t);   // every window (this one too) follows
}

void ThemeEditor::editSlot (int index)
{
    if (index >= theme.slots.size()) return;
    pickerSlot = index;
    auto sel = std::make_unique<juce::ColourSelector> (juce::ColourSelector::showColourAtTop
                                                       | juce::ColourSelector::editableColour
                                                       | juce::ColourSelector::showSliders
                                                       | juce::ColourSelector::showColourspace);
    sel->setName (theme.slots[index].id);
    sel->setCurrentColour (theme.slots[index].target(), juce::dontSendNotification);
    sel->setSize (240, 280);
    sel->addChangeListener (this);
    picker = sel.get();
    auto& parent = dialogParentOrTop();
    const auto* row = rows[index];
    juce::CallOutBox::launchAsynchronously (std::move (sel), parent.getLocalArea (row, row->swatch()), &parent);
}

void ThemeEditor::changeListenerCallback (juce::ChangeBroadcaster* b)
{
    if (b != picker.getComponent() || pickerSlot < 0) return;
    setSlot (pickerSlot, picker->getCurrentColour().withAlpha (1.0f));
}
}
