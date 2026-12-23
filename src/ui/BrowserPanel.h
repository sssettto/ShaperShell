#pragma once
#include "SectionView.h"
#include "PresetList.h"
#include "LookAndFeel.h"
#include "core/BankLibrary.h"
#include "core/ShaperBoxLibrary.h"
#include "core/UserLists.h"
#include "core/RandomPicker.h"
#include "core/ShellSettings.h"
#include "plugin/RandomChain.h"

namespace shapershell
{
class PluginProcessor;

namespace ui
{
    enum class SaveAction { InPlace, AskWhere };
    inline SaveAction saveActionFor (const CatalogEntry* entry)
    {
        return entry != nullptr && entry->inBank && entry->editable ? SaveAction::InPlace : SaveAction::AskWhere;
    }

    // ShaperShell's preset browser, beside ShaperBox's editor. Library work (refresh, import,
    // export, bank changes) runs on one background thread, so it is done in order and never
    // blocks the plugin window.
    class BrowserPanel : public juce::Component,
                         public juce::FileDragAndDropTarget,
                         public juce::DragAndDropContainer,
                         private juce::Timer
    {
    public:
        explicit BrowserPanel (PluginProcessor&, juce::File dataRoot = UserLists::defaultRoot(), bool scanShaperBox = true);
        ~BrowserPanel() override;

        std::function<void()> onCloseRequested;            // the close button (the drawer slides away)
        std::function<void()> onSettingsChanged;           // e.g. the drawer moved to the other side
        const ShellSettings& settings() const { return shellSettings; }
        void showSettings (bool);
        bool isBusy() const;                                // a menu, dialog or folder chooser is up
        bool isTyping() const { return search.hasKeyboardFocus (false); }

        void step (int delta);
        void revealCurrent();
        void setDrawerOpen (bool);
        juce::String currentDescription() const;
        void presetChanged();   // the processor loaded or restored a preset

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void focusOfChildComponentChanged (FocusChangeType) override;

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
        enum class LoadSource { Row, Step, Random, History };
        void load (int row, LoadSource, int historyIndex = -1);
        int historyTarget (int direction) const;
        void revisit (int direction);
        void pickRandom();
        void rememberAudition (const juce::String& previousId);
        std::vector<int> chainEntries() const;
        void makeChain();
        juce::String newChainName();
        void chainMenu();
        void updateChainTooltip();
        void toggleFavourite (const CatalogEntry*);
        void chooseImportFolder();
        void startImport (const juce::File& folder);
        void bankMenu (int bankIndex);
        void saveCurrentToBank();
        void saveCurrent();
        void revertCurrent();
        void undoLoad();
        void timerCallback() override;
        bool loadSound (const juce::MemoryBlock&, const juce::String& id, const juce::String& name);
        const CatalogEntry* currentEntry() const;
        const CatalogGroup* viewedBank() const;
        void restoreBaseline();
        void chooseBank (juce::Component&, bool includeNew, const juce::String& excluded,
                         std::function<void (juce::String)> chosen);
        void createBank();
        void prepareNewPreset();
        void presetMenu (int row);
        void copyPreset (CatalogEntry, const juce::String& bank, int index = -1, bool duplicate = false);
        void changeLibrary (std::function<bool (BankLibrary&)> action, juce::String failure,
                            juce::String selectBank = {});
        void saveCopyTo (const juce::String& bank);
        struct UnsavedSound
        {
            juce::MemoryBlock state, baseline;
            juce::String id, name;
            double expires = 0;
        };
        std::optional<UnsavedSound> undo;
        bool edited = false, saving = false, drawerOpen = false;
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
        // What the curved arrows step through. A chain isn't saved anywhere else, so its sound
        // is kept here; a preset is found again by its id.
        struct Audition
        {
            juce::String id, savedAs;
            juce::MemoryBlock chain;
            juce::String recipe, name;   // a chain's
            bool browsed = false;   // chosen from the list, kept so a chain isn't lost
            bool is (const juce::String& current) const { return id == current || (savedAs.isNotEmpty() && savedAs == current); }
        };
        std::vector<Audition> auditions;
        int auditionIndex = -1;
        ChainWorkshop workshop;
        juce::Random chainRandom;
        // Learned from the banks on the background thread after each catalog build.
        void learnHabits();
        std::shared_ptr<const ChainHabits> habits;
        ChainCache chainCache;                          // background thread only
        std::atomic<bool> closing { false };
        std::optional<unsigned> randomRevision;
        SbIndex sbIndex;                       // background thread only
        bool migrationChecked = false;         // background thread only
        juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1) };
        std::shared_ptr<const Catalog> catalog;

        Source source = Source::All;
        int sourceIndex = 0, subIndex = -1;
        bool choosing = false, dropHighlight = false, loading = true;

        juce::TextEditor search;
        IconButton refreshButton { "Refresh", IconButton::Icon::Refresh },
                   collapseButton { "Close the browser", IconButton::Icon::Close },
                   bankActions { "Bank actions", IconButton::Icon::More },
                   backRandom { "Previous random audition", IconButton::Icon::Back },
                   forwardRandom { "Next random audition", IconButton::Icon::Forward },
                   favouriteButton { "Favourite current preset", IconButton::Icon::Heart },
                   randomButton { "Random preset from this list", IconButton::Icon::Dice },
                   chainMenuButton { "Where random chains take modules from", IconButton::Icon::Menu },
                   gearButton { "Settings", IconButton::Icon::Gear },
                   prevButton { "Previous preset", IconButton::Icon::Previous },
                   nextButton { "Next preset", IconButton::Icon::Next };
        juce::TextButton saveButton { "Save" }, saveAsButton { juce::String::fromUTF8 ("Save as…") },
                         revertButton { "Revert" }, undoButton { "Undo" },
                         newPresetButton { "+ New preset" }, chainButton { "Random chain" };
        juce::Label undoLabel;
        juce::Viewport viewport;
        juce::Component settingsPage;
        SectionView sideChoice, pinChoice;
        juce::TextButton backButton { "Back to presets" };
        juce::Component content;
        // When pinned: the sections sit above the list, with their own scrolling if they're too tall.
        juce::Viewport pinnedView;
        juce::Component pinnedContent;
        juce::Rectangle<int> body;   // between the toolbar and the footer
        bool sectionsPinned = false;
        void applyPinning();
        SectionView quick, banks, shaperBox, subs;
        juce::TextButton importButton { "Import folder" }, newBankButton { "+ New bank" };
        struct CollectionHeading : juce::Component
        {
            void setHeading (juce::String, juce::String);
            void paint (juce::Graphics&) override;
            juce::String title, count;
        };
        CollectionHeading listTitle;
        struct CurrentPresetButton : juce::TextButton
        {
            void paintButton (juce::Graphics&, bool over, bool down) override;
        };
        CurrentPresetButton currentButton;
        PresetList list;
        std::unique_ptr<juce::FileChooser> chooser;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
    };
}
}
