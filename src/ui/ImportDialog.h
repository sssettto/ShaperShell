#pragma once
#include "core/Importer.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace shapershell::ui
{
    // The text shown after an import.
    juce::String importSummary (const juce::String& bankName, const ImportReport&);

    // Small modal dialogs inside the plugin window, styled by `parent`'s LookAndFeel.
    void askText (juce::Component& parent, const juce::String& title, const juce::String& message,
                  const juce::String& initial, const juce::String& okLabel, std::function<void (juce::String)> onOk);
    void confirm (juce::Component& parent, const juce::String& title, const juce::String& message,
                  const juce::String& okLabel, std::function<void()> onOk);
    void showMessage (juce::Component& parent, const juce::String& title, const juce::String& message);
}
