#include "ImportDialog.h"
#include "LookAndFeel.h"
#include "BrowserGeometry.h"

namespace shapershell::ui
{
namespace
{
    juce::String plural (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); }

    // Keep JUCE's modal handling, accessibility description and shortcuts. Only
    // the text scrolls, so even a long import report leaves the actions in reach.
    class BrowserDialog final : public juce::AlertWindow
    {
        struct DialogText : juce::Component
        {
            juce::TextLayout heading, body;

            void layout (const juce::String& title, const juce::String& message, int width)
            {
                const auto& p = Palette::current();
                auto wrap = [width] (juce::TextLayout& layout, const juce::String& text,
                                     juce::Font font, juce::Colour colour)
                {
                    juce::AttributedString lines;
                    lines.append (text, font, colour);
                    lines.setLineSpacing (3.0f);
                    layout.createLayout (lines, (float) width);
                    if (layout.getWidth() > (float) width)
                    {
                        lines.setWordWrap (juce::AttributedString::byChar);
                        layout.createLayout (lines, (float) width);
                    }
                };
                wrap (heading, title, type::face (15, juce::Font::bold), p.text);
                if (message.isNotEmpty()) wrap (body, message, type::chip(), p.chipText);
                setSize (width, (int) std::ceil (heading.getHeight() + (message.isEmpty() ? 0 : 8 + body.getHeight())));
            }

            void paint (juce::Graphics& g) override
            {
                auto bounds = getLocalBounds().toFloat();
                heading.draw (g, bounds);
                body.draw (g, bounds.withTrimmedTop (heading.getHeight() + 8));
            }
        };

    public:
        BrowserDialog (juce::Component& parent, const juce::String& title, const juce::String& message,
                       const juce::String& action, const juce::String* initial = nullptr, bool info = false)
            : AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, &parent)
        {
            setOpaque (false);
            setLookAndFeel (&theme);
            addMouseListener (this, true);
            const auto& p = Palette::current();
            if (initial != nullptr) addTextEditor ("text", *initial);
            addButton (action, 1, initial != nullptr || info ? juce::KeyPress (juce::KeyPress::returnKey) : juce::KeyPress());
            if (! info) addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

            constexpr int width = 280, inset = 14, inner = width - 2 * inset;
            const int limit = juce::jlimit (80, 300, parent.getHeight() - 160);
            copy.layout (title, message, inner);
            if (copy.getHeight() > limit) copy.layout (title, message, inner - kScrollBar - 4);
            scroll.setScrollBarsShown (true, false);
            scroll.setScrollBarThickness (kScrollBar);
            scroll.setViewedComponent (&copy, false);
            addAndMakeVisible (scroll);
            scroll.setBounds (inset, inset, inner, juce::jmin (limit, copy.getHeight()));
            int y = scroll.getBottom() + 12;
            if (auto* ed = getTextEditor ("text"))
            {
                ed->setExplicitFocusOrder (1);
                ed->setFont (type::result());
                ed->applyFontToAllText (type::result());
                ed->setIndents (8, 6);
                ed->setOpaque (false);
                ed->setColour (juce::TextEditor::backgroundColourId, juce::Colours::black);
                ed->setColour (juce::TextEditor::outlineColourId, p.button);
                ed->setColour (juce::TextEditor::highlightColourId, p.button);
                ed->setColour (juce::TextEditor::highlightedTextColourId, juce::Colours::white);
                ed->setBounds (inset, y, inner, 31);
                ed->selectAll();
                y = ed->getBottom() + inset;
            }

            int right = width - inset;
            for (int i = 0; i < getNumButtons(); ++i)
            {
                auto* button = getButton (i);
                const int w = juce::jmax (74, 24 + (int) std::ceil (juce::GlyphArrangement::getStringWidth (type::control(), button->getButtonText())));
                button->setExplicitFocusOrder (i == 0 ? 3 : 2);
                button->setBounds (right - w, y, w, 28);
                button->setColour (juce::TextButton::buttonColourId, i == 0 ? p.button : p.chip);
                button->setColour (juce::TextButton::textColourOffId, i == 0 ? p.text : p.chipText);
                right -= w + kChipGap;
            }
            centreAroundComponent (&parent, width, y + 28 + inset);
        }

        ~BrowserDialog() override
        {
            removeMouseListener (this);
            setLookAndFeel (nullptr);
        }

    private:
        void paint (juce::Graphics& g) override
        {
            const auto& p = Palette::current();
            const auto bounds = getLocalBounds().toFloat();
            g.setColour (p.shelf);
            g.fillRoundedRectangle (bounds, kControlRadius);
            g.setColour (p.button);
            g.drawRoundedRectangle (bounds.reduced (0.5f), kControlRadius, 1.0f);
        }

        bool keyPressed (const juce::KeyPress& key) override
        {
            if (key.isKeyCode (juce::KeyPress::tabKey)) theme.setKeyboardNavigation (true);
            return AlertWindow::keyPressed (key);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            theme.setKeyboardNavigation (false);
            repaint();
            if (e.eventComponent == this) AlertWindow::mouseDown (e);
        }

        ShellLookAndFeel theme;
        DialogText copy;
        juce::Viewport scroll;
    };
}

juce::String importSummary (const juce::String& bankName, const ImportReport& r)
{
    juce::StringArray lines;
    if (r.imported == 0) lines.add ("No ShaperBox presets were found in that folder.");
    else lines.add (plural (r.imported, "preset", "presets") + " imported into " + bankName + ".");
    if (! r.duplicates.isEmpty())
        lines.add (plural (r.duplicates.size(), "exact copy", "exact copies") + " skipped.");
    if (! r.notImported.isEmpty())
    {
        lines.add (plural (r.notImported.size(), "file isn't a ShaperBox preset", "files aren't ShaperBox presets")
                   + " and stayed out:");
        for (int i = 0; i < juce::jmin (10, r.notImported.size()); ++i) lines.add ("  " + r.notImported[i]);
        if (r.notImported.size() > 10) lines.add ("  and " + juce::String (r.notImported.size() - 10) + " more");
    }
    return lines.joinIntoString ("\n");
}

void askText (juce::Component& parent, const juce::String& title, const juce::String& message,
              const juce::String& initial, const juce::String& okLabel, std::function<void (juce::String)> onOk)
{
    auto* w = new BrowserDialog (parent, title, message, okLabel, &initial);
    juce::Component::SafePointer<juce::Component> owner (&parent);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, owner, onOk] (int result)
    {
        auto text = w->getTextEditorContents ("text").trim();
        if (owner && result == 1 && text.isNotEmpty() && onOk) onOk (text);
    }), true);
    w->getTextEditor ("text")->grabKeyboardFocus();
}

void confirm (juce::Component& parent, const juce::String& title, const juce::String& message,
              const juce::String& okLabel, std::function<void()> onOk)
{
    auto* w = new BrowserDialog (parent, title, message, okLabel);
    juce::Component::SafePointer<juce::Component> owner (&parent);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([owner, onOk] (int result)
    {
        if (owner && result == 1 && onOk) onOk();
    }), true);
}

void showMessage (juce::Component& parent, const juce::String& title, const juce::String& message)
{
    auto* w = new BrowserDialog (parent, title, message, "OK", nullptr, true);
    w->enterModalState (true, nullptr, true);
}
}
