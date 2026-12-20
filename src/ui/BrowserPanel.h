#pragma once
#include "SectionView.h"
#include "ThemeEditor.h"
#include "PresetList.h"
#include "LookAndFeel.h"
#include "core/BankLibrary.h"
#include "core/ShaperBoxLibrary.h"
#include "core/UserLists.h"
#include "core/RandomPicker.h"
#include "core/ShellSettings.h"

namespace shapershell
{
class PluginProcessor;

namespace ui
{
    // ShaperShell's preset browser, beside ShaperBox's editor. Library work (refresh, import,
    // export, bank changes) runs on one background thread, so it is done in order and never
    // blocks the plugin window.
    class BrowserPanel : public juce::Component,
                         public juce::FileDragAndDropTarget
    {
    public:
        explicit BrowserPanel (PluginProcessor&);
        ~BrowserPanel() override;

        std::function<void()> onCloseRequested;            // the close button (the drawer slides away)
        std::function<void()> onSettingsChanged;           // e.g. the drawer moved to the other side
        const ShellSettings& settings() const { return shellSettings; }
        void showSettings (bool);
        void themeChanged();                                // the active theme or one of its colours changed
        bool isBusy() const;                                // a menu, dialog or folder chooser is up
        bool isTyping() const { return search.hasKeyboardFocus (false); }

        void presetChanged();   // the processor loaded or restored a preset

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void filesDropped (const juce::StringArray&, int, int) override;
        void fileDragEnter (const juce::StringArray&, int, int) override { dropHighlight = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { dropHighlight = false; repaint(); }

    private:
        enum class Source { Favourites, Recent, All, Bank, Category, Sub, Community, Mine };

        // background work
        void refresh (bool reReadShaperBox, juce::String selectBankId = {});
        void runInBackground (std::function<void (BankLibrary&)> work, juce::String selectBankId = {});
        void catalogReady (std::shared_ptr<const Catalog>, juce::String selectBankId);

        // list selection
        void select (Source, int index = 0, int sub = -1);
        void showList();
        void updateSections();
        void layoutContent();
        void scrollToRow (int row);
        juce::String sectionKey() const;
        void restoreSection (const juce::String&);

        // actions
        void load (int row);
        void step (int delta);
        void pickRandom();
        void toggleFavourite (int row);
        void chooseImportFolder();
        void startImport (const juce::File& folder);
        void bankMenu (int bankIndex);
        void saveCurrentToBank();
        void updateFooter();
        void updateSettingsPage();

        PluginProcessor& proc;
        ShellLookAndFeel lookAndFeel;
        BankLibrary lib;
        ShaperBoxLibrary sbLib;
        UserLists lists;
        ShellSettings shellSettings;
        bool settingsShown = false;
        RandomPicker picker;
        SbIndex sbIndex;                       // background thread only
        bool migrationChecked = false;         // background thread only
        juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
        std::shared_ptr<const Catalog> catalog;

        Source source = Source::All;
        int sourceIndex = 0, subIndex = -1;
        bool choosing = false, dropHighlight = false, loading = true;

        juce::TextEditor search;
        IconButton refreshButton { "Refresh", IconButton::Icon::Refresh },
                   collapseButton { "Close the browser", IconButton::Icon::Collapse },
                   randomButton { "Random preset from this list", IconButton::Icon::Dice },
                   gearButton { "Settings", IconButton::Icon::Gear },
                   prevButton { "Previous preset", IconButton::Icon::Previous },
                   nextButton { "Next preset", IconButton::Icon::Next };
        juce::TextButton importButton { "Import" }, saveButton { "Save to bank" };
        juce::Viewport viewport;
        juce::Viewport settingsViewport;
        juce::Component settingsPage;
        SectionView sideChoice;
        ThemeEditor themeEditor;
        juce::TextButton backButton { "Back to presets" };
        juce::Component content;
        SectionView quick, banks, shaperBox, subs;
        juce::Label listTitle, currentLabel;
        PresetList list;
        std::unique_ptr<juce::FileChooser> chooser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
    };
}
}
