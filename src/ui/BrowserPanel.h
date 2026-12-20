#pragma once
#include "SectionView.h"
#include "PresetList.h"
#include "LookAndFeel.h"
#include "core/BankLibrary.h"
#include "core/ShaperBoxLibrary.h"
#include "core/UserLists.h"
#include "core/RandomPicker.h"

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
        static constexpr int kWidth = 300, kCollapsedWidth = 24;

        explicit BrowserPanel (PluginProcessor&);
        ~BrowserPanel() override;

        int currentWidth() const { return collapsed ? kCollapsedWidth : kWidth; }
        bool isCollapsed() const { return collapsed; }
        void setCollapsed (bool);
        std::function<void()> onWidthChanged;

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

        PluginProcessor& proc;
        ShellLookAndFeel lookAndFeel;
        BankLibrary lib;
        ShaperBoxLibrary sbLib;
        UserLists lists;
        RandomPicker picker;
        SbIndex sbIndex;                       // background thread only
        bool migrationChecked = false;         // background thread only
        juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
        std::shared_ptr<const Catalog> catalog;

        Source source = Source::All;
        int sourceIndex = 0, subIndex = -1;
        bool collapsed = false, dropHighlight = false, loading = true;

        juce::TextEditor search;
        IconButton refreshButton { "Refresh", IconButton::Icon::Refresh },
                   collapseButton { "Hide the browser", IconButton::Icon::Collapse },
                   expandButton { "Show the browser", IconButton::Icon::Expand },
                   randomButton { "Random preset from this list", IconButton::Icon::Dice },
                   prevButton { "Previous preset", IconButton::Icon::Previous },
                   nextButton { "Next preset", IconButton::Icon::Next };
        juce::TextButton importButton { "Import" }, saveButton { "Save to bank" };
        juce::Viewport viewport;
        juce::Component content;
        SectionView quick, banks, shaperBox, subs;
        juce::Label listTitle, currentLabel;
        PresetList list;
        std::unique_ptr<juce::FileChooser> chooser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
    };
}
}
