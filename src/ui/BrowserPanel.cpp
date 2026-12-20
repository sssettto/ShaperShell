#include "BrowserPanel.h"
#include "ImportDialog.h"
#include "plugin/PluginProcessor.h"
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
    constexpr int kHeaderHeight = 44, kFooterHeight = 40, kListTitleHeight = 32, kScrollBar = 8;
    constexpr juce::uint32 kFallbackFxVersion = 0x030603;   // ShaperBox 3.6.3

    juce::String withCount (const juce::String& label, size_t n) { return label + "  " + juce::String ((int) n); }
}

BrowserPanel::BrowserPanel (PluginProcessor& p) : proc (p)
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
    themeEditor.dialogParent = this;
    for (juce::Component* c : { (juce::Component*) &backButton, (juce::Component*) &sideChoice, (juce::Component*) &themeEditor })
        settingsPage.addAndMakeVisible (c);
    settingsViewport.setViewedComponent (&settingsPage, false);
    settingsViewport.setScrollBarsShown (true, false);
    settingsViewport.setScrollBarThickness (kScrollBar);
    addChildComponent (settingsViewport);
    addAndMakeVisible (gearButton);
    updateSettingsPage();
    for (juce::Component* c : { (juce::Component*) &refreshButton, (juce::Component*) &importButton,
                                (juce::Component*) &collapseButton, (juce::Component*) &viewport,
                                (juce::Component*) &prevButton, (juce::Component*) &nextButton,
                                (juce::Component*) &currentLabel, (juce::Component*) &saveButton })
        addAndMakeVisible (c);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (kScrollBar);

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
        if (catalog != nullptr && i >= (int) catalog->banks.size()) chooseImportFolder();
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
    list.onToggleFavourite = [this] (int row) { toggleFavourite (row); };
    list.isFavourite = [this] (const juce::String& key) { return lists.isFavourite (key); };
    list.currentId = [this] { return proc.currentPresetId(); };

    prevButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (1); };
    saveButton.onClick = [this] { saveCurrentToBank(); };
    currentLabel.setFont (juce::FontOptions (12.5f));
    currentLabel.setMinimumHorizontalScale (1.0f);

    updateFooter();
    refresh (true);
}

BrowserPanel::~BrowserPanel()
{
    pool.removeAllJobs (true, 15000);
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
    listTitle.setBounds (6, y, w - 46, kListTitleHeight);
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
void BrowserPanel::load (int row)
{
    auto* e = list.entry (row);
    if (e == nullptr) return;
    juce::MemoryBlock blob;
    if (! e->file.loadFileAsData (blob))
    {
        showMessage (*this, "Couldn't load " + e->name, "Its preset file is missing:\n" + e->file.getFullPathName());
        return;
    }
    if (! proc.loadPreset (blob, e->id, e->name))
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
    list.grabKeyboardFocus();
}

void BrowserPanel::step (int delta)
{
    const int n = list.numRows();
    if (n == 0) return;
    const int row = list.rowOfId (proc.currentPresetId());
    load (row < 0 ? (delta > 0 ? 0 : n - 1) : juce::jlimit (0, n - 1, row + delta));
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
    updateFooter();
    list.repaint();
    scrollToRow (list.rowOfId (proc.currentPresetId()));
}

void BrowserPanel::updateFooter()
{
    const auto id = proc.currentPresetId();
    juce::String text = proc.currentPresetName();
    if (catalog != nullptr)
        for (auto& e : catalog->entries)
            if (e.id == id) { text << "  ·  " << e.origin; break; }
    currentLabel.setText (text.isEmpty() ? "No preset loaded" : text, juce::dontSendNotification);
    currentLabel.setColour (juce::Label::textColourId, text.isEmpty() ? Palette::current().textFaint : Palette::current().text);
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
    m.addItem (1, "Rename…");
    m.addItem (2, "Move up", i > 0);
    m.addItem (3, "Move down", i < n - 1);
    m.addSeparator();
    m.addItem (4, "Export as .fxp…");
    m.addSeparator();
    m.addItem (5, "Move to Trash…");
    juce::Component::SafePointer<BrowserPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, bank, i] (int r)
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

void BrowserPanel::saveCurrentToBank()
{
    auto& sb = proc.shaperBox();
    if (! sb.isLoaded()) return;
    auto blob = host::unwrapFromShaperBox (sb.getState(), sb.format());
    if (blob.getSize() < 7 || std::memcmp (blob.getData(), "#zip#", 5) != 0)
    {
        showMessage (*this, "Couldn't save", "ShaperBox's current settings couldn't be read.");
        return;
    }
    juce::PopupMenu m;
    m.addSectionHeader ("Save the current sound to");
    if (catalog != nullptr)
        for (size_t i = 0; i < catalog->banks.size(); ++i) m.addItem ((int) i + 1, catalog->banks[i].label);
    m.addSeparator();
    m.addItem (100000, "New bank…");
    juce::Component::SafePointer<BrowserPanel> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveButton), [safe, blob] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto initial = safe->proc.currentPresetName().isNotEmpty() ? safe->proc.currentPresetName() : juce::String ("New preset");
        auto save = [safe, blob, initial] (std::function<juce::String (BankLibrary&)> bankFor)
        {
            askText (*safe, "Save preset", "Preset name:", initial, "Save", [safe, blob, bankFor] (juce::String name)
            {
                if (safe == nullptr) return;
                juce::Component::SafePointer<BrowserPanel> s2 (safe.getComponent());
                safe->pool.addJob ([s2, blob, bankFor, name, self = safe.getComponent()]
                {
                    auto id = bankFor (self->lib);
                    self->lib.addPreset (id, name, blob, visibleModules (blob));
                    auto c = std::make_shared<const Catalog> (buildCatalog (self->lib, self->sbIndex));
                    juce::MessageManager::callAsync ([s2, c, id] { if (s2) s2->catalogReady (c, id); });
                });
            });
        };
        if (r == 100000)
            askText (*safe, "New bank", "Name for the new bank:", "My bank", "Next", [save] (juce::String bankName)
            { save ([bankName] (BankLibrary& l) { return l.createBank (bankName, {}); }); });
        else
        {
            auto id = safe->catalog->banks[(size_t) r - 1].bankId;
            save ([id] (BankLibrary&) { return id; });
        }
    });
}

//==============================================================================
void BrowserPanel::showSettings (bool show)
{
    settingsShown = show;
    viewport.setVisible (! show);
    settingsViewport.setVisible (show);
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
    const int w = juce::jmax (100, settingsViewport.getWidth() - kScrollBar);
    int y = 8;
    backButton.setBounds (10, y, 130, 26);
    y += 34;
    sideChoice.setBounds (0, y, w, sideChoice.heightForWidth (w));
    y += sideChoice.getHeight();
    themeEditor.setBounds (0, y, w, themeEditor.heightForWidth (w));
    y += themeEditor.getHeight();
    settingsPage.setSize (w, y);
}

void BrowserPanel::themeChanged()
{
    auto& p = Palette::current();
    lookAndFeel.applyPalette();
    search.setTextToShowWhenEmpty ("Search all presets", p.textDim);
    importButton.setColour (juce::TextButton::buttonColourId, p.accent);
    importButton.setColour (juce::TextButton::textColourOffId, p.bar);
    updateFooter();
    themeEditor.refresh();
    updateSettingsPage();
    sendLookAndFeelChange();
    repaint();
}

bool BrowserPanel::isBusy() const
{
    return choosing || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0;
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

    auto footer = r.removeFromBottom (kFooterHeight).reduced (6, 8);
    prevButton.setBounds (footer.removeFromLeft (22));
    nextButton.setBounds (footer.removeFromLeft (22));
    saveButton.setBounds (footer.removeFromRight (88));
    footer.removeFromRight (4);
    currentLabel.setBounds (footer);

    viewport.setBounds (r);
    settingsViewport.setBounds (r);
    updateSettingsPage();
    layoutContent();
}
}
