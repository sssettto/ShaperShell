#include "ImportDialog.h"

namespace shapershell::ui
{
namespace
{
    juce::String plural (int n, const char* one, const char* many) { return juce::String (n) + " " + (n == 1 ? one : many); }

    // Owns an AlertWindow shown modally over `parent`; deletes itself when dismissed.
    juce::AlertWindow* makeWindow (juce::Component& parent, const juce::String& title, const juce::String& message)
    {
        auto* w = new juce::AlertWindow (title, message, juce::MessageBoxIconType::NoIcon, &parent);
        w->setLookAndFeel (&parent.getLookAndFeel());
        return w;
    }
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
    auto* w = makeWindow (parent, title, message);
    w->addTextEditor ("text", initial);
    w->addButton (okLabel, 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    if (auto* ed = w->getTextEditor ("text")) ed->selectAll();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onOk] (int result)
    {
        auto text = w->getTextEditorContents ("text").trim();
        if (result == 1 && text.isNotEmpty() && onOk) onOk (text);
    }), true);
}

void confirm (juce::Component& parent, const juce::String& title, const juce::String& message,
              const juce::String& okLabel, std::function<void()> onOk)
{
    auto* w = makeWindow (parent, title, message);
    w->addButton (okLabel, 1);
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([onOk] (int result)
    {
        if (result == 1 && onOk) onOk();
    }), true);
}

void showMessage (juce::Component& parent, const juce::String& title, const juce::String& message)
{
    auto* w = makeWindow (parent, title, message);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->enterModalState (true, nullptr, true);
}
}
