#include "BrowserPanel.h"
#include "ImportDialog.h"
#include "plugin/PluginProcessor.h"
#include "plugin/DefaultState.h"
#include "core/Migration.h"
#include "core/Importer.h"
#include "core/FxpExport.h"
#include "core/StateInfo.h"
#include "core/Naming.h"
#include "host/StateWrap.h"

namespace shapershell::ui
{
namespace
{
    constexpr int kHeaderHeight = 44, kFooterHeight = 64, kListTitleHeight = 32, kScrollBar = 8;
    constexpr juce::uint32 kFallbackFxVersion = 0x030603;   // ShaperBox 3.6.3

    juce::String withCount (const juce::String& label, size_t n) { return label + "  " + juce::String ((int) n); }
}

BrowserPanel::BrowserPanel (PluginProcessor& p, juce::File dataRoot, bool scanShaperBox)
    : proc (p), lib (dataRoot.getChildFile ("Banks")), lists (dataRoot),
      shellSettings (dataRoot.getChildFile ("settings.json"))
{
    setLookAndFeel (&lookAndFeel);
    setWantsKeyboardFocus (true);

    search.setTextToShowWhenEmpty ("Search all presets", Palette::current().textDim);
    search.setFont (juce::FontOptions (13.0f));
    search.setIndents (8, 6);
    search.onTextChange = [this] { showList(); };
    search.onEscapeKey = [this] { search.clear(); showList(); };
    search.onReturnKey = [this] { list.grabKeyboardFocus(); };
    addAndMakeVisible (search);

    refreshButton.onClick = [this] { refresh (true); };
    importButton.onClick = [this] { chooseImportFolder(); };
    importButton.setColour (juce::TextButton::buttonColourId, Palette::current().accent);
    importButton.setColour (juce::TextButton::textColourOffId, Palette::current().bar);
    collapseButton.onClick = [this] { if (onCloseRequested) onCloseRequested(); };
    gearButton.onClick = [this] { showSettings (! settingsShown); };
    backButton.onClick = [this] { showSettings (false); };
    sideChoice.setTitle ("Drawer side");
    sideChoice.onClick = [this] (int i)
    {
        shellSettings.setDrawerSide (i == 0 ? DrawerSide::Left : DrawerSide::Right);
        updateSettingsPage();
        if (onSettingsChanged) onSettingsChanged();
    };
    for (juce::Component* c : { (juce::Component*) &sideChoice, (juce::Component*) &backButton })
        settingsPage.addAndMakeVisible (c);
    addChildComponent (settingsPage);
    addAndMakeVisible (gearButton);
    for (auto* button : { &saveAsButton, &revertButton }) addAndMakeVisible (*button);
    addChildComponent (undoButton);
    addChildComponent (undoLabel);
    content.addChildComponent (newPresetButton);
    content.addChildComponent (bankActions);
    undoLabel.setFont (juce::FontOptions (12.0f));
    bankActions.setTooltip ("Bank actions");
    updateSettingsPage();
    for (juce::Component* c : { (juce::Component*) &refreshButton, (juce::Component*) &importButton,
                                (juce::Component*) &collapseButton, (juce::Component*) &viewport,
                                (juce::Component*) &prevButton, (juce::Component*) &nextButton,
                                (juce::Component*) &currentLabel, (juce::Component*) &saveButton })
        addAndMakeVisible (c);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (kScrollBar);

    refreshButton.setTooltip ("Re-read banks and ShaperBox's presets");
    importButton.setTooltip ("Import a folder of presets as a bank");
    collapseButton.setTooltip ("Close the drawer");
    banks.setEmptyNote ("Your banks show up here. Drag a folder of presets onto this drawer, or click Import.");
    quick.setTitle ("Quick");
    banks.setTitle ("Banks");
    shaperBox.setTitle ("ShaperBox");
    for (juce::Component* c : { (juce::Component*) &quick, (juce::Component*) &banks, (juce::Component*) &shaperBox,
                                (juce::Component*) &listTitle, (juce::Component*) &randomButton, (juce::Component*) &list })
        content.addAndMakeVisible (c);
    content.addChildComponent (subs);

    quick.onClick = [this] (int i) { select (i == 0 ? Source::Favourites : i == 1 ? Source::Recent : Source::All); };
    banks.onClick = [this] (int i)
    {
        if (catalog == nullptr) return;
        const auto count = (int) catalog->banks.size();
        if (i == count) chooseImportFolder();
        else if (i == count + 1) createBank();
        else select (Source::Bank, i);
    };
    banks.onMenu = [this] (int i) { if (catalog != nullptr && i < (int) catalog->banks.size()) bankMenu (i); };
    shaperBox.onClick = [this] (int i)
    {
        const int cats = catalog != nullptr ? (int) catalog->categories.size() : 0;
        if (i < cats) select (Source::Category, i);
        else select (i == cats ? Source::Community : Source::Mine);
    };
    subs.onClick = [this] (int j)
    {
        if (source == Source::Sub && subIndex == j) select (Source::Category, sourceIndex);
        else select (Source::Sub, sourceIndex, j);
    };

    listTitle.setFont (juce::FontOptions (13.0f));
    randomButton.onClick = [this] { pickRandom(); };
    list.setWantsKeyboardFocus (true);
    list.onLoad = [this] (int row) { load (row); };
    list.onMenu = [this] (int row) { presetMenu (row); };
    banks.onPresetDrop = [this] (juce::String id, int bank)
    {
        if (catalog == nullptr || bank < 0 || bank >= (int) catalog->banks.size()) return;
        const int index = catalog->indexOfId (id);
        if (index >= 0) copyPreset (catalog->entries[(size_t) index], catalog->banks[(size_t) bank].bankId);
    };
    list.onDrop = [this] (juce::String id, int gap)
    {
        const auto* bank = viewedBank();
        if (bank == nullptr) return;
        const int index = catalog->indexOfId (id);
        if (index < 0) return;
        const auto& entry = catalog->entries[(size_t) index];
        if (entry.bankId != bank->bankId) { copyPreset (entry, bank->bankId, gap); return; }
        const int row = list.rowOfId (id);
        if (row < 0) return;
        const int target = gap > row ? gap - 1 : gap;
        if (row != target)
            changeLibrary ([entry, target] (BankLibrary& library)
            { return library.reorderPreset (entry.bankId, entry.presetId, target); }, "Couldn't reorder the preset.");
    };
    list.onToggleFavourite = [this] (int row) { toggleFavourite (row); };
    list.isFavourite = [this] (const juce::String& key) { return lists.isFavourite (key); };
    list.currentId = [this] { return proc.currentPresetId(); };

    prevButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (1); };
    saveButton.onClick = [this] { saveCurrent(); };
    saveAsButton.onClick = [this] { saveCurrentToBank(); };
    revertButton.onClick = [this] { revertCurrent(); };
    undoButton.onClick = [this] { undoLoad(); };
    newPresetButton.onClick = [this] { prepareNewPreset(); };
    bankActions.onClick = [this] { if (viewedBank()) bankMenu (sourceIndex); };
    currentLabel.setFont (juce::FontOptions (12.5f));
    currentLabel.setMinimumHorizontalScale (1.0f);

    updateFooter();
    refresh (scanShaperBox);
}

BrowserPanel::~BrowserPanel()
{
    stopTimer();
    pool.removeAllJobs (true, -1);
    chooser.reset();
    setLookAndFeel (nullptr);
}

//==============================================================================
void BrowserPanel::runInBackground (std::function<void (BankLibrary&)> work, juce::String selectBankId)
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    pool.addJob ([this, safe, work, selectBankId]
    {
        if (work) work (lib);   // the panel waits for jobs before it is destroyed
        lib.ensureIds();
        auto c = std::make_shared<const Catalog> (buildCatalog (lib, sbIndex));
        juce::MessageManager::callAsync ([safe, c, selectBankId] { if (safe) safe->catalogReady (c, selectBankId); });
    });
}

void BrowserPanel::refresh (bool reReadShaperBox, juce::String selectBankId)
{
    runInBackground ([this, reReadShaperBox] (BankLibrary& l)
    {
        if (! reReadShaperBox) return;
        sbIndex = sbLib.refresh();
        // First run: the BANKS section added to ShaperBox's own library becomes ShaperShell banks.
        if (! migrationChecked && ! sbIndex.fromCache)
        {
            migrateBanksPacks (sbIndex, l);
            migrationChecked = true;
        }
    }, selectBankId);
}

void BrowserPanel::catalogReady (std::shared_ptr<const Catalog> c, juce::String selectBankId)
{
    const bool first = catalog == nullptr;
    const auto keepBank = source == Source::Bank && catalog != nullptr && sourceIndex < (int) catalog->banks.size()
                              ? catalog->banks[(size_t) sourceIndex].bankId : juce::String();
    catalog = std::move (c);
    loading = false;
    lists.rekey (catalog->aliases);
    restoreBaseline();

    auto bankIndex = [this] (const juce::String& id)
    {
        for (size_t i = 0; i < catalog->banks.size(); ++i)
            if (catalog->banks[i].bankId == id) return (int) i;
        return -1;
    };
    if (selectBankId.isNotEmpty() && bankIndex (selectBankId) >= 0)
        select (Source::Bank, bankIndex (selectBankId));
    else if (first)
        restoreSection (proc.getShellSetting ("lastSection").toString());
    else if (keepBank.isNotEmpty())
        bankIndex (keepBank) >= 0 ? select (Source::Bank, bankIndex (keepBank)) : select (Source::All);
    else
    {
        if (source == Source::Category || source == Source::Sub)
            if (sourceIndex >= (int) catalog->categories.size()) source = Source::All;
        showList();
    }
    updateFooter();
}

//==============================================================================
void BrowserPanel::select (Source s, int index, int sub)
{
    source = s;
    sourceIndex = index;
    subIndex = sub;
    search.setText ({}, juce::dontSendNotification);
    proc.setShellSetting ("lastSection", sectionKey());
    showList();
    viewport.setViewPosition (0, juce::jmin (viewport.getViewPositionY(), list.getY()));
}

juce::String BrowserPanel::sectionKey() const
{
    if (catalog == nullptr) return {};
    switch (source)
    {
        case Source::Favourites: return "fav";
        case Source::Recent:     return "recent";
        case Source::All:        return "all";
        case Source::Community:  return "community";
        case Source::Mine:       return "mine";
        case Source::Bank:       return sourceIndex < (int) catalog->banks.size() ? "bank:" + catalog->banks[(size_t) sourceIndex].bankId : "all";
        case Source::Category:
        case Source::Sub:
        {
            if (sourceIndex >= (int) catalog->categories.size()) return "all";
            auto& cat = catalog->categories[(size_t) sourceIndex];
            if (source == Source::Sub && subIndex >= 0 && subIndex < (int) cat.subs.size())
                return "sub:" + cat.label + "/" + cat.subs[(size_t) subIndex].label;
            return "cat:" + cat.label;
        }
    }
    return "all";
}

void BrowserPanel::restoreSection (const juce::String& key)
{
    source = Source::All; sourceIndex = 0; subIndex = -1;
    if (key == "fav") source = Source::Favourites;
    else if (key == "recent") source = Source::Recent;
    else if (key == "community") source = Source::Community;
    else if (key == "mine") source = Source::Mine;
    else if (key.startsWith ("bank:"))
    {
        for (size_t i = 0; i < catalog->banks.size(); ++i)
            if (catalog->banks[i].bankId == key.substring (5)) { source = Source::Bank; sourceIndex = (int) i; }
    }
    else if (key.startsWith ("cat:") || key.startsWith ("sub:"))
    {
        auto rest = key.substring (4);
        auto catName = key.startsWith ("sub:") ? rest.upToFirstOccurrenceOf ("/", false, false) : rest;
        auto subName = key.startsWith ("sub:") ? rest.fromFirstOccurrenceOf ("/", false, false) : juce::String();
        for (size_t i = 0; i < catalog->categories.size(); ++i)
        {
            auto& cat = catalog->categories[i];
            if (cat.label != catName) continue;
            source = Source::Category; sourceIndex = (int) i;
            for (size_t j = 0; j < cat.subs.size(); ++j)
                if (cat.subs[j].label == subName) { source = Source::Sub; subIndex = (int) j; }
        }
    }
    showList();
}

void BrowserPanel::showList()
{
    if (catalog == nullptr)
    {
        list.setRows (nullptr, {}, false, "Loading presets…");
        layoutContent();
        return;
    }
    std::set<juce::String> known;
    for (auto& [k, i] : catalog->byKey) known.insert (k);
    auto byKeys = [this] (const juce::StringArray& keys)
    {
        std::vector<int> rows;
        for (auto& k : keys) if (auto i = catalog->indexOfKey (k); i >= 0) rows.push_back (i);
        return rows;
    };

    std::vector<int> rows;
    juce::String title, empty = "No presets here";
    bool origin = true;
    const auto text = search.getText().trim();
    if (text.isNotEmpty())
    {
        rows = catalog->search (text);
        title = "Results for \"" + text + "\"";
        empty = "No preset names match";
    }
    else switch (source)
    {
        case Source::Favourites:
            rows = byKeys (UserLists::existing (lists.favourites(), known));
            title = "Favourites"; empty = "Click a preset's heart to add it here";
            break;
        case Source::Recent:
            rows = byKeys (UserLists::existing (lists.recent(), known));
            title = "Recently used"; empty = "Presets you load show up here";
            break;
        case Source::All:
            rows = catalog->search ({});
            title = "All presets";
            break;
        case Source::Bank:
            if (sourceIndex < (int) catalog->banks.size())
            {
                rows = catalog->banks[(size_t) sourceIndex].entries;
                title = catalog->banks[(size_t) sourceIndex].label;
                origin = false;
            }
            break;
        case Source::Category:
        case Source::Sub:
            if (sourceIndex < (int) catalog->categories.size())
            {
                auto& cat = catalog->categories[(size_t) sourceIndex];
                if (source == Source::Sub && subIndex >= 0 && subIndex < (int) cat.subs.size())
                {
                    rows = cat.subs[(size_t) subIndex].entries;
                    title = cat.label + " / " + cat.subs[(size_t) subIndex].label;
                    origin = false;
                }
                else { rows = cat.all.entries; title = cat.label; }
            }
            break;
        case Source::Community: rows = catalog->community.entries; title = "Community"; origin = false; break;
        case Source::Mine:      rows = catalog->mine.entries; title = "Your presets"; origin = false; break;
    }
    listTitle.setText (title + "  ·  " + juce::String ((int) rows.size()) + ((rows.size() == 1) ? " preset" : " presets"),
                       juce::dontSendNotification);
    list.setRows (catalog, std::move (rows), origin, empty);
    updateSections();
    layoutContent();
}

void BrowserPanel::updateSections()
{
    if (catalog == nullptr) return;
    const bool searching = search.getText().trim().isNotEmpty();
    std::set<juce::String> known;
    for (auto& [k, i] : catalog->byKey) known.insert (k);

    quick.setChips ({ withCount ("Favourites", (size_t) UserLists::existing (lists.favourites(), known).size()),
                      withCount ("Recently used", (size_t) UserLists::existing (lists.recent(), known).size()),
                      withCount ("All", catalog->entries.size()) });
    quick.setSelected (searching ? -1 : source == Source::Favourites ? 0 : source == Source::Recent ? 1 : source == Source::All ? 2 : -1);

    juce::StringArray b;
    for (auto& g : catalog->banks) b.add (withCount (g.label, g.entries.size()));
    b.add ("+ Import a bank");
    b.add ("+ New bank");
    banks.dropChipCount = (int) catalog->banks.size();
    banks.setShowEmptyNote (catalog->banks.empty());
    banks.setChips (b);
    banks.setSelected (! searching && source == Source::Bank ? sourceIndex : -1);

    juce::StringArray s;
    for (auto& c : catalog->categories) s.add (c.label);
    s.add (withCount ("Community", catalog->community.entries.size()));
    s.add (withCount ("Your presets", catalog->mine.entries.size()));
    shaperBox.setChips (s, true);
    const int cats = (int) catalog->categories.size();
    shaperBox.setSelected (searching ? -1
                           : (source == Source::Category || source == Source::Sub) ? sourceIndex
                           : source == Source::Community ? cats : source == Source::Mine ? cats + 1 : -1);

    const bool showSubs = ! searching && (source == Source::Category || source == Source::Sub)
                          && sourceIndex < cats && ! catalog->categories[(size_t) sourceIndex].subs.empty();
    subs.setVisible (showSubs);
    if (showSubs)
    {
        auto& cat = catalog->categories[(size_t) sourceIndex];
        juce::StringArray l;
        for (auto& g : cat.subs) l.add (g.label);
        subs.setTitle (cat.label);
        subs.setChips (l);
        subs.setSelected (source == Source::Sub ? subIndex : -1);
    }
}

void BrowserPanel::layoutContent()
{
    const int w = juce::jmax (100, viewport.getWidth() - kScrollBar);
    int y = 4;
    for (auto* s : { &quick, &banks, &shaperBox, &subs })
    {
        if (! s->isVisible()) continue;
        const int h = s->heightForWidth (w);
        s->setBounds (0, y, w, h);
        y += h;
    }
    const bool bankView = viewedBank() != nullptr;
    listTitle.setBounds (6, y, w - (bankView ? 158 : 46), kListTitleHeight);
    list.canDrop = bankView;
    newPresetButton.setVisible (bankView);
    bankActions.setVisible (bankView);
    newPresetButton.setBounds (w - 151, y + 4, 88, 24);
    bankActions.setBounds (w - 60, y + 4, 22, 24);
    randomButton.setBounds (w - 36, y + 4, 26, 24);
    y += kListTitleHeight;
    list.setBounds (0, y, w, list.preferredHeight());
    y += list.getHeight();
    content.setSize (w, y);
}

void BrowserPanel::scrollToRow (int row)
{
    if (row < 0) return;
    auto r = list.rowBounds (row).translated (0, list.getY());
    auto view = viewport.getViewArea();
    if (r.getY() < view.getY()) viewport.setViewPosition (0, r.getY());
    else if (r.getBottom() > view.getBottom()) viewport.setViewPosition (0, r.getBottom() - view.getHeight());
}

//==============================================================================
void BrowserPanel::load (int row, bool focusList)
{
    auto* e = list.entry (row);
    if (e == nullptr) return;
    juce::MemoryBlock blob;
    if (! e->file.loadFileAsData (blob))
    {
        showMessage (*this, "Couldn't load " + e->name, "Its preset file is missing:\n" + e->file.getFullPathName());
        return;
    }
    if (! loadSound (blob, e->id, e->name))
    {
        showMessage (*this, "Couldn't load " + e->name, "ShaperBox didn't accept this preset.");
        return;
    }
    lists.noteLoaded (e->key);
    updateSections();
    layoutContent();
    list.repaint();
    scrollToRow (row);
    updateFooter();
    if (focusList) list.grabKeyboardFocus();
}

void BrowserPanel::step (int delta)
{
    const int n = list.numRows();
    if (n == 0) return;
    const int row = list.rowOfId (proc.currentPresetId());
    const int next = row < 0 ? (delta > 0 ? 0 : n - 1) : juce::jlimit (0, n - 1, row + delta);
    if (next != row) load (next, false);
}

void BrowserPanel::pickRandom()
{
    juce::StringArray keys;
    for (int i = 0; i < list.numRows(); ++i) keys.add (list.entry (i)->key);
    if (auto i = picker.pick (keys); i >= 0) load (i);
}

void BrowserPanel::toggleFavourite (int row)
{
    auto* e = list.entry (row);
    if (e == nullptr) return;
    lists.setFavourite (e->key, ! lists.isFavourite (e->key));
    if (source == Source::Favourites && search.getText().trim().isEmpty()) showList();
    else { updateSections(); layoutContent(); list.repaint(); }
}

bool BrowserPanel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::upKey)   { step (-1); return true; }
    if (k == juce::KeyPress::downKey) { step (1); return true; }
    return false;
}

void BrowserPanel::presetChanged()
{
    restoreBaseline();
    edited = proc.isEdited();
    updateFooter();
    list.repaint();
    scrollToRow (list.rowOfId (proc.currentPresetId()));
}

void BrowserPanel::setDrawerOpen (bool open)
{
    drawerOpen = open;
    if (open)
    {
        if (undo && undo->expires == 0)
            undo->expires = juce::Time::getMillisecondCounterHiRes() + 6000;
        timerCallback();
        updateFooter();
        revealCurrent();
        startTimerHz (4);
    }
    else stopTimer();
}

void BrowserPanel::revealCurrent()
{
    list.repaint();
    scrollToRow (list.rowOfId (proc.currentPresetId()));
}

juce::String BrowserPanel::currentDescription() const
{
    const auto id = proc.currentPresetId();
    juce::String text = proc.currentPresetName();
    if (auto* entry = currentEntry()) text = entry->name + "  ·  " + entry->origin;
    else if (id.startsWith ("new:")) text = "New preset";
    return text.isEmpty() ? juce::String ("No preset loaded") : text;
}

void BrowserPanel::updateFooter()
{
    const auto text = currentDescription();
    currentLabel.setText (text + (edited ? juce::String::fromUTF8 ("  • edited") : juce::String()), juce::dontSendNotification);
    currentLabel.setColour (juce::Label::textColourId, edited ? Palette::current().accent : Palette::current().text);
    const bool hasUndo = undo && undo->expires > juce::Time::getMillisecondCounterHiRes();
    for (auto* button : { &saveButton, &saveAsButton, &revertButton }) button->setVisible (! hasUndo);
    undoLabel.setVisible (hasUndo);
    undoButton.setVisible (hasUndo);
    if (hasUndo) undoLabel.setText ("Unsaved changes to " + undo->name, juce::dontSendNotification);
    saveButton.setEnabled (edited && ! saving);
    saveAsButton.setEnabled (proc.shaperBox().isLoaded() && ! saving);
    revertButton.setEnabled (edited && currentEntry() != nullptr && ! saving);
}

//==============================================================================
void BrowserPanel::chooseImportFolder()
{
    auto start = juce::File ("/Volumes").isDirectory() ? juce::File ("/Volumes")
                                                       : juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Choose a bank folder to import", start);
    choosing = true;
    juce::Component::SafePointer<BrowserPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        safe->choosing = false;
        auto f = fc.getResult();
        if (f.isDirectory()) safe->startImport (f);
    });
}

void BrowserPanel::startImport (const juce::File& folder)
{
    askText (*this, "Import bank", "Name for the bank from \"" + folder.getFileName() + "\":",
             cleanBankName (folder.getFileName()), "Import", [this, folder] (juce::String name)
    {
        juce::Component::SafePointer<BrowserPanel> safe (this);
        listTitle.setText ("Importing " + name + "…", juce::dontSendNotification);
        auto bankId = std::make_shared<juce::String>();
        pool.addJob ([this, safe, folder, name]
        {
            auto report = importFolder (folder, name, lib);
            lib.ensureIds();
        auto c = std::make_shared<const Catalog> (buildCatalog (lib, sbIndex));
            juce::MessageManager::callAsync ([safe, c, report, name]
            {
                if (safe == nullptr) return;
                safe->catalogReady (c, report.bankId);
                showMessage (*safe, report.imported > 0 ? "Bank imported" : "Nothing imported", importSummary (name, report));
            });
        });
    });
}

bool BrowserPanel::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (juce::File (f).isDirectory()) return true;
    return false;
}

void BrowserPanel::filesDropped (const juce::StringArray& files, int, int)
{
    dropHighlight = false;
    repaint();
    juce::Array<juce::File> folders;
    for (auto& f : files) if (juce::File (f).isDirectory()) folders.add (juce::File (f));
    if (folders.size() == 1) { startImport (folders[0]); return; }
    if (folders.isEmpty()) return;
    confirm (*this, "Import " + juce::String (folders.size()) + " banks?",
             "Each folder becomes its own bank, named after the folder.", "Import", [this, folders]
    {
        juce::Component::SafePointer<BrowserPanel> safe (this);
        pool.addJob ([this, safe, folders]
        {
            juce::StringArray lines;
            juce::String lastId;
            for (auto& f : folders)
            {
                auto name = cleanBankName (f.getFileName());
                auto r = importFolder (f, name, lib);
                lines.add (importSummary (name, r));
                lastId = r.bankId;
            }
            lib.ensureIds();
        auto c = std::make_shared<const Catalog> (buildCatalog (lib, sbIndex));
            juce::MessageManager::callAsync ([safe, c, lines, lastId]
            {
                if (safe == nullptr) return;
                safe->catalogReady (c, lastId);
                showMessage (*safe, "Banks imported", lines.joinIntoString ("\n\n"));
            });
        });
    });
}

void BrowserPanel::bankMenu (int i)
{
    auto bank = catalog->banks[(size_t) i];
    const int n = (int) catalog->banks.size();
    juce::PopupMenu m;
    m.addItem (1, juce::String::fromUTF8 ("Rename…"));
    m.addItem (2, "Move up", i > 0);
    m.addItem (3, "Move down", i < n - 1);
    m.addSeparator();
    m.addItem (4, "Export as .fxp…");
    m.addSeparator();
    m.addItem (5, juce::String::fromUTF8 ("Move to Trash…"));
    juce::Component::SafePointer<BrowserPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (bankActions.isShowing() ? (juce::Component*) &bankActions : &banks), [safe, bank, i] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        const auto id = bank.bankId;
        switch (r)
        {
            case 1:
                askText (self, "Rename bank", {}, bank.label, "Rename", [safe, id] (juce::String name)
                { if (safe) safe->runInBackground ([id, name] (BankLibrary& l) { l.renameBank (id, name); }); });
                break;
            case 2:
            case 3:
                self.runInBackground ([id, i, r] (BankLibrary& l) { l.moveBank (id, r == 2 ? i - 1 : i + 1); });
                break;
            case 4:
            {
                self.chooser = std::make_unique<juce::FileChooser> ("Choose where to put the exported " + bank.label + " folder",
                                                                    juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
                self.chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                           [safe, id, label = bank.label] (const juce::FileChooser& fc)
                {
                    auto dest = fc.getResult();
                    if (safe == nullptr || ! dest.isDirectory()) return;
                    const bool au = safe->proc.shaperBox().format() == host::PluginFormat::AU;
                    auto bundle = au ? juce::File ("/Library/Audio/Plug-Ins/Components/ShaperBox 3.component")
                                     : juce::File (host::kShaperBoxVst3);
                    safe->runInBackground ([safe, id, label, dest, bundle] (BankLibrary& l)
                    {
                        auto v = shaperBoxFxVersion (bundle);
                        auto folder = exportBank (l, id, dest, v != 0 ? v : kFallbackFxVersion);
                        juce::MessageManager::callAsync ([safe, folder, label]
                        {
                            if (safe == nullptr) return;
                            if (folder == juce::File()) { showMessage (*safe, "Export failed", "Couldn't write the " + label + " folder there."); return; }
                            folder.revealToUser();
                            showMessage (*safe, "Bank exported", label + " was exported as .fxp files to\n" + folder.getFullPathName());
                        });
                    });
                });
                break;
            }
            case 5:
                confirm (self, "Move " + bank.label + " to the Trash?",
                         "Its " + juce::String ((int) bank.entries.size()) + " presets go to the macOS Trash, so you can put them back from there. "
                         "Projects that use them keep working.",
                         "Move to Trash", [safe, id]
                { if (safe) safe->runInBackground ([id] (BankLibrary& l) { l.trashBank (id); }); });
                break;
            default: break;
        }
    });
}

const CatalogEntry* BrowserPanel::currentEntry() const
{
    if (catalog == nullptr) return nullptr;
    const int index = catalog->indexOfId (proc.currentPresetId());
    return index >= 0 ? &catalog->entries[(size_t) index] : nullptr;
}

const CatalogGroup* BrowserPanel::viewedBank() const
{
    if (catalog == nullptr || source != Source::Bank || search.getText().trim().isNotEmpty()
        || sourceIndex < 0 || sourceIndex >= (int) catalog->banks.size()) return nullptr;
    return &catalog->banks[(size_t) sourceIndex];
}

void BrowserPanel::restoreBaseline()
{
    if (! proc.awaitingBaseline()) return;
    if (auto* entry = currentEntry())
    {
        juce::MemoryBlock state;
        if (entry->file.loadFileAsData (state)) proc.restoreBaseline (state);
    }
}

void BrowserPanel::timerCallback()
{
    const bool wasEdited = edited;
    const bool expired = undo && undo->expires > 0 && undo->expires <= juce::Time::getMillisecondCounterHiRes();
    if (expired) undo.reset();
    edited = proc.isEdited();
    if (edited != wasEdited || expired) updateFooter();
}

bool BrowserPanel::loadSound (const juce::MemoryBlock& state, const juce::String& id, const juce::String& name)
{
    std::optional<UnsavedSound> before;
    if (proc.isEdited())
        before = UnsavedSound { proc.currentState(), proc.presetBaseline(), proc.currentPresetId(),
                                proc.currentPresetName(), drawerOpen ? juce::Time::getMillisecondCounterHiRes() + 6000 : 0 };
    const bool loaded = id.startsWith ("new:") ? proc.startNewPreset (id.substring (4), state)
                                               : proc.loadPreset (state, id, name);
    if (! loaded) return false;
    if (before && ! before->state.isEmpty()) undo = std::move (before);
    edited = proc.isEdited();
    updateFooter();
    return true;
}

void BrowserPanel::undoLoad()
{
    if (! undo || undo->expires <= juce::Time::getMillisecondCounterHiRes()) return;
    auto before = std::move (*undo);
    undo.reset();
    if (! proc.loadPreset (before.state, before.id, before.name, &before.baseline))
        showMessage (*this, "Couldn't restore preset", "ShaperBox couldn't load the previous sound.");
    presetChanged();
}

void BrowserPanel::revertCurrent()
{
    const auto* entry = currentEntry();
    if (entry == nullptr) return;
    juce::MemoryBlock state;
    if (! entry->file.loadFileAsData (state) || ! loadSound (state, entry->id, entry->name))
        showMessage (*this, "Couldn't revert preset", "The saved sound couldn't be loaded.");
}

void BrowserPanel::chooseBank (juce::Component& anchor, bool includeNew, const juce::String& excluded,
                               std::function<void (juce::String)> chosen)
{
    juce::PopupMenu menu;
    const auto* viewed = viewedBank();
    const auto preferred = viewed != nullptr ? viewed->bankId : juce::String();
    juce::StringArray ids;
    auto add = [&] (const CatalogGroup& bank)
    {
        if (bank.bankId == excluded) return;
        ids.add (bank.bankId);
        menu.addItem (ids.size(), bank.label, true, bank.bankId == preferred);
    };
    if (viewed != nullptr) add (*viewed);
    if (catalog != nullptr)
        for (const auto& bank : catalog->banks)
            if (bank.bankId != preferred) add (bank);
    if (includeNew) menu.addItem (ids.size() + 1, juce::String::fromUTF8 ("New bank…"));
    if (ids.isEmpty() && ! includeNew) return;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
                        [ids, includeNew, chosen = std::move (chosen)] (int result)
    {
        if (result > 0 && result <= ids.size()) chosen (ids[result - 1]);
        else if (includeNew && result == ids.size() + 1) chosen ({});
    });
}

void BrowserPanel::saveCurrentToBank()
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    chooseBank (saveAsButton, true, {}, [safe] (juce::String bank) { if (safe) safe->saveCopyTo (bank); });
}

void BrowserPanel::saveCopyTo (const juce::String& bank)
{
    const auto state = proc.currentState();
    if (state.isEmpty())
    {
        showMessage (*this, "Couldn't save preset", "ShaperBox's current settings couldn't be read.");
        return;
    }
    const auto revision = proc.presetRevision();
    const auto initial = proc.currentPresetName().isNotEmpty() ? proc.currentPresetName() : juce::String ("New preset");
    juce::Component::SafePointer<BrowserPanel> safe (this);
    auto askPreset = [safe, revision, state, initial, bank] (juce::String newBank)
    {
        if (! safe) return;
        askText (*safe, "Save preset", "Preset name", initial, "Save",
                 [safe, revision, state, bank, newBank] (juce::String name)
        {
            if (! safe || safe->saving) return;
            safe->saving = true;
            safe->updateFooter();
            safe->pool.addJob ([self = safe.getComponent(), safe, revision, state, bank, newBank, name]
            {
                auto dest = bank.isEmpty() ? self->lib.createBank (newBank, {}, true) : bank;
                auto id = self->lib.addPreset (dest, name, state, visibleModules (state));
                auto updated = std::make_shared<const Catalog> (buildCatalog (self->lib, self->sbIndex));
                juce::MessageManager::callAsync ([safe, revision, state, dest, id, updated]
                {
                    if (! safe) return;
                    safe->saving = false;
                    if (id.isEmpty())
                        showMessage (*safe, "Couldn't save preset", "The bank could not be written.");
                    else if (safe->proc.presetRevision() == revision)
                    {
                        const auto index = updated->indexOfId ("bank:" + id);
                        if (index >= 0)
                        {
                            const auto& entry = updated->entries[(size_t) index];
                            safe->proc.adoptSavedPreset (entry.id, entry.name, state);
                            safe->lists.noteLoaded (entry.key);
                        }
                    }
                    safe->catalogReady (updated, id.isNotEmpty() ? dest : juce::String());
                });
            });
        });
    };
    if (bank.isNotEmpty()) askPreset ({});
    else askText (*this, "New bank", "Name for the new bank", "My bank", "Next", std::move (askPreset));
}

void BrowserPanel::saveCurrent()
{
    if (saving || ! proc.isEdited()) return;
    auto id = proc.currentPresetId();
    if (id.startsWith ("new:"))
    {
        const auto bank = id.substring (4);
        if (catalog != nullptr && std::any_of (catalog->banks.begin(), catalog->banks.end(),
                                             [&] (const auto& g) { return g.bankId == bank; }))
            saveCopyTo (bank);
        else saveCurrentToBank();
        return;
    }
    const auto* current = currentEntry();
    if (saveActionFor (current) == SaveAction::AskWhere) { saveCurrentToBank(); return; }
    const auto entry = *current;
    const auto state = proc.currentState();
    if (state.isEmpty()) return;
    const auto revision = proc.presetRevision();
    juce::Component::SafePointer<BrowserPanel> safe (this);
    saving = true;
    updateFooter();
    runInBackground ([safe, entry, state, revision] (BankLibrary& library)
    {
        const bool saved = library.replacePreset (entry.bankId, entry.presetId, state, visibleModules (state));
        juce::MessageManager::callAsync ([safe, entry, state, revision, saved]
        {
            if (! safe) return;
            safe->saving = false;
            if (! saved) showMessage (*safe, "Couldn't save preset", "The saved sound could not be updated.");
            else if (safe->proc.presetRevision() == revision)
                safe->proc.adoptSavedPreset (entry.id, entry.name, state);
            safe->edited = safe->proc.isEdited();
            safe->updateFooter();
        });
    });
}

void BrowserPanel::changeLibrary (std::function<bool (BankLibrary&)> action, juce::String failure,
                                  juce::String selectBank)
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    runInBackground ([safe, action = std::move (action), failure = std::move (failure)] (BankLibrary& library)
    {
        if (action (library)) return;
        juce::MessageManager::callAsync ([safe, failure]
        {
            if (safe) showMessage (*safe, "Bank change failed", failure);
        });
    }, std::move (selectBank));
}

void BrowserPanel::createBank()
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    askText (*this, "New bank", "Name for the new bank", "My bank", "Create", [safe] (juce::String name)
    {
        if (! safe) return;
        safe->pool.addJob ([self = safe.getComponent(), safe, name]
        {
            const auto id = self->lib.createBank (name, {}, true);
            auto updated = std::make_shared<const Catalog> (buildCatalog (self->lib, self->sbIndex));
            juce::MessageManager::callAsync ([safe, updated, id]
            {
                if (! safe) return;
                if (id.isEmpty()) showMessage (*safe, "Couldn't create bank", "The bank could not be written.");
                safe->catalogReady (updated, id);
            });
        });
    });
}

void BrowserPanel::prepareNewPreset()
{
    const auto* bank = viewedBank();
    if (bank == nullptr || ! proc.shaperBox().isLoaded()) return;
    juce::Component::SafePointer<BrowserPanel> safe (this);
    const auto bankId = bank->bankId;
    const auto format = proc.shaperBox().format();
    const auto revision = proc.presetRevision();
    newPresetButton.setButtonText (juce::String::fromUTF8 ("Preparing…"));
    newPresetButton.setEnabled (false);
    juce::Timer::callAfterDelay (30, [safe, format, bankId, revision]
    {
        if (! safe) return;
        safe->newPresetButton.setButtonText ("+ New preset");
        safe->newPresetButton.setEnabled (true);
        if (safe->proc.presetRevision() != revision) return;
        const auto cache = UserLists::defaultRoot().getChildFile ("default-state.sbstate");
        const auto state = defaultShaperBoxState (cache, [format]
        {
            host::HostedShaperBox fresh;
            juce::String error;
            if (! fresh.load (format, 44100, 512, error)) return juce::MemoryBlock();
            return host::unwrapFromShaperBox (fresh.getState(), format);
        });
        if (state.isEmpty() || ! safe->loadSound (state, "new:" + bankId, "New preset"))
            showMessage (*safe, "Couldn't start preset", "ShaperBox's default sound couldn't be loaded.");
        else if (safe->onCloseRequested && ! safe->undo) safe->onCloseRequested();
    });
}

void BrowserPanel::copyPreset (CatalogEntry entry, const juce::String& bank, int index, bool duplicate)
{
    if (bank.isEmpty())
    {
        juce::Component::SafePointer<BrowserPanel> safe (this);
        askText (*this, "New bank", "Name for the new bank", "My bank", "Copy",
                 [safe, entry] (juce::String name)
        {
            if (! safe) return;
            safe->changeLibrary ([entry, name] (BankLibrary& library)
            {
                juce::MemoryBlock state;
                if (! entry.file.loadFileAsData (state)) return false;
                const auto created = library.createBank (name, {}, true);
                return library.addPreset (created, entry.name, state, entry.modules).isNotEmpty();
            }, "Couldn't copy the preset to the new bank.");
        });
        return;
    }
    changeLibrary ([entry, bank, index, duplicate] (BankLibrary& library)
    {
        juce::MemoryBlock state;
        if (! entry.file.loadFileAsData (state)) return false;
        return library.addPreset (bank, entry.name + (duplicate ? " copy" : ""), state,
                                  entry.modules, index).isNotEmpty();
    }, "Couldn't copy the preset.");
}

void BrowserPanel::presetMenu (int row)
{
    const auto* item = list.entry (row);
    if (item == nullptr) return;
    const auto entry = *item;
    auto* bank = viewedBank();
    const bool ordered = bank != nullptr && entry.bankId == bank->bankId;
    juce::PopupMenu menu, copies, moves;
    juce::StringArray destinations;
    if (catalog != nullptr)
        for (const auto& group : catalog->banks)
        {
            destinations.add (group.bankId);
            const int index = destinations.size() - 1;
            copies.addItem (100 + index * 2, group.label);
            if (group.bankId != entry.bankId) moves.addItem (101 + index * 2, group.label);
        }
    copies.addItem (8, juce::String::fromUTF8 ("New bank…"));
    if (entry.inBank)
    {
        menu.addItem (1, juce::String::fromUTF8 ("Rename…"));
        menu.addItem (2, "Duplicate");
    }
    menu.addSubMenu ("Copy to bank", copies);
    if (entry.inBank)
    {
        menu.addSubMenu ("Move to bank", moves, moves.getNumItems() > 0);
        if (ordered)
        {
            menu.addItem (3, "Move up", row > 0);
            menu.addItem (4, "Move down", row + 1 < list.numRows());
        }
        menu.addSeparator();
        menu.addItem (5, juce::String::fromUTF8 ("Move to Trash…"));
    }
    juce::Component::SafePointer<BrowserPanel> safe (this);
    const auto target = list.localAreaToGlobal (list.menuArea (row));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&list).withTargetScreenArea (target),
                        [safe, entry, row, ordered, destinations] (int result)
    {
        if (! safe || result <= 0) return;
        if (result >= 100)
        {
            const auto dest = destinations[(result - 100) / 2];
            if (dest.isEmpty()) return;
            if (result % 2 == 0) safe->copyPreset (entry, dest);
            else safe->changeLibrary ([entry, dest] (BankLibrary& library)
            { return library.movePreset (entry.bankId, entry.presetId, dest); }, "Couldn't move the preset.");
            return;
        }
        if (result == 8) { safe->copyPreset (entry, {}); return; }
        if (result == 1)
        {
            askText (*safe, "Rename preset", "Preset name", entry.name, "Rename",
                     [safe, entry] (juce::String name)
            {
                if (safe) safe->changeLibrary ([entry, name] (BankLibrary& library)
                    { return library.renamePreset (entry.bankId, entry.presetId, name); }, "Couldn't rename the preset.");
            });
        }
        else if (result == 2) safe->copyPreset (entry, entry.bankId, ordered ? row + 1 : -1, true);
        else if (result == 3 || result == 4)
            safe->changeLibrary ([entry, targetRow = row + (result == 3 ? -1 : 1)] (BankLibrary& library)
                { return library.reorderPreset (entry.bankId, entry.presetId, targetRow); }, "Couldn't reorder the preset.");
        else if (result == 5)
            confirm (*safe, "Move " + entry.name + " to the Trash?", "The saved preset goes to the macOS Trash.",
                     "Move to Trash", [safe, entry]
            {
                if (safe) safe->changeLibrary ([entry] (BankLibrary& library)
                    { return library.trashPreset (entry.bankId, entry.presetId); }, "Couldn't move the preset to the Trash.");
            });
    });
}

//==============================================================================
void BrowserPanel::showSettings (bool show)
{
    settingsShown = show;
    viewport.setVisible (! show);
    settingsPage.setVisible (show);
    gearButton.setToggleState (show, juce::dontSendNotification);
    updateSettingsPage();
    resized();
}

void BrowserPanel::updateSettingsPage()
{
    const bool left = shellSettings.drawerSide() == DrawerSide::Left;
    sideChoice.setChips ({ "Left", "Right" });
    sideChoice.setSelected (left ? 0 : 1);
    collapseButton.setIcon (left ? IconButton::Icon::Collapse : IconButton::Icon::Expand);
    const int w = juce::jmax (100, settingsPage.getWidth());
    int y = 6;
    sideChoice.setBounds (0, y, w, sideChoice.heightForWidth (w));
    y += sideChoice.getHeight() + 12;
    backButton.setBounds (10, y, 130, 26);
}

bool BrowserPanel::isBusy() const
{
    return choosing || isDragAndDropActive() || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0;
}

void BrowserPanel::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    g.fillAll (p.panel);
    g.setColour (p.line);
    g.drawVerticalLine (getWidth() - 1, 0.0f, (float) getHeight());
    g.drawHorizontalLine (kHeaderHeight - 1, 0.0f, (float) getWidth() - 1);
    g.setColour (p.bar);
    g.fillRect (0, getHeight() - kFooterHeight, getWidth() - 1, kFooterHeight);
    g.setColour (p.line);
    g.drawHorizontalLine (getHeight() - kFooterHeight, 0.0f, (float) getWidth() - 1);
}

void BrowserPanel::resized()
{
    auto r = getLocalBounds().withTrimmedRight (1);
    auto header = r.removeFromTop (kHeaderHeight).reduced (8, 8);
    collapseButton.setBounds (header.removeFromRight (22));
    header.removeFromRight (4);
    gearButton.setBounds (header.removeFromRight (24));
    header.removeFromRight (4);
    importButton.setBounds (header.removeFromRight (60));
    header.removeFromRight (4);
    refreshButton.setBounds (header.removeFromRight (28));
    header.removeFromRight (6);
    search.setBounds (header);

    auto footer = r.removeFromBottom (kFooterHeight).reduced (6, 4);
    auto headerRow = footer.removeFromTop (26);
    prevButton.setBounds (headerRow.removeFromLeft (22));
    nextButton.setBounds (headerRow.removeFromLeft (22));
    currentLabel.setBounds (headerRow);
    const int buttonWidth = footer.getWidth() / 3;
    auto actionRow = footer;
    revertButton.setBounds (actionRow.removeFromLeft (buttonWidth).reduced (2));
    saveButton.setBounds (actionRow.removeFromLeft (buttonWidth).reduced (2));
    saveAsButton.setBounds (actionRow.reduced (2));
    undoButton.setBounds (footer.removeFromRight (54).reduced (2));
    undoLabel.setBounds (footer);

    viewport.setBounds (r);
    settingsPage.setBounds (r);
    updateSettingsPage();
    layoutContent();
}
}
