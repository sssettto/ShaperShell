#include "Typography.h"
#include "BrowserPanel.h"
#include "ImportDialog.h"
#include "plugin/PluginProcessor.h"
#include "plugin/DefaultState.h"
#include "core/Migration.h"
#include "core/Importer.h"
#include "core/FxpExport.h"
#include "core/StateInfo.h"
#include "core/Naming.h"
#include "core/ChainName.h"
#include "host/StateWrap.h"

namespace shapershell::ui
{
namespace
{
    constexpr int kFooterHeight = 68, kToolsHeight = 50;
    constexpr juce::uint32 kFallbackFxVersion = 0x030603;   // ShaperBox 3.6.3
}

void BrowserPanel::CollectionHeading::setHeading (juce::String text, juce::String number)
{
    title = std::move (text);
    count = std::move (number);
    setTitle (title + " " + count);
    repaint();
}

void BrowserPanel::CollectionHeading::paint (juce::Graphics& g)
{
    const auto small = type::group();
    const float countWidth = juce::GlyphArrangement::getStringWidth (small, count);
    const int gap = 5;
    const float available = juce::jmax (0.0f, (float) getWidth() - countWidth - (float) gap - 4.0f);
    // Fit short names to the title band. Ellipsise long names without condensing glyphs.
    auto font = type::face (16.0f, juce::Font::bold);
    const float width = juce::GlyphArrangement::getStringWidth (font, title);
    if (width > available)
        font = type::face (juce::jmax (13.0f, 16.0f * available / width), juce::Font::bold);

    const auto used = juce::jmin (available, juce::GlyphArrangement::getStringWidth (font, title));
    const int baseline = juce::roundToInt (0.5f * ((float) getHeight() + font.getAscent() - font.getDescent()));
    g.setColour (Palette::current().text);
    g.setFont (font);
    g.drawText (title, 0, 0, (int) std::ceil (available), getHeight(), juce::Justification::centredLeft);
    g.setFont (small);
    g.drawSingleLineText (count, juce::roundToInt (used) + gap, baseline);
}

BrowserPanel::BrowserPanel (PluginProcessor& p, juce::File dataRoot, bool scanShaperBox)
    : proc (p), lib (dataRoot.getChildFile ("Banks")), lists (dataRoot),
      shellSettings (dataRoot.getChildFile ("settings.json")),
      auditions (p.history.auditions), auditionIndex (p.history.auditionIndex),
      chainCache (dataRoot.getChildFile ("chain-cache.json"))
{
    setLookAndFeel (&lookAndFeel);
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);

    search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black);
    search.setColour (juce::TextEditor::outlineColourId, Palette::current().button);
    search.setTextToShowWhenEmpty ("Search all presets", Palette::current().textFaint);
    search.setFont (type::control());
    search.setIndents (8, 6);
    search.setOpaque (false);
    search.onTextChange = [this] { showList(); viewport.setViewPosition (0, 0); };
    search.onEscapeKey = [this] { search.clear(); showList(); };
    search.onReturnKey = [this] { list.grabKeyboardFocus(); };
    addAndMakeVisible (search);

    refreshButton.onClick = [this] { refresh (true); };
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
    pinChoice.setTitle ("Banks and categories");
    pinChoice.setName ("Banks and categories");
    pinChoice.onClick = [this] (int i)
    {
        shellSettings.setSectionsPinned (i == 1);
        updateSettingsPage();
        applyPinning();
    };
    for (juce::Component* c : { (juce::Component*) &sideChoice, (juce::Component*) &pinChoice, (juce::Component*) &backButton })
        settingsPage.addAndMakeVisible (c);
    addChildComponent (settingsPage);
    addAndMakeVisible (gearButton);
    for (auto* button : { &saveAsButton, &revertButton }) addAndMakeVisible (*button);
    addChildComponent (undoButton);
    addChildComponent (undoLabel);
    content.addChildComponent (newPresetButton);
    content.addChildComponent (bankActions);
    undoLabel.setFont (type::control());
    updateSettingsPage();
    for (juce::Component* c : { (juce::Component*) &refreshButton,
                                (juce::Component*) &collapseButton, (juce::Component*) &viewport,
                                (juce::Component*) &prevButton, (juce::Component*) &nextButton,
                                (juce::Component*) &currentButton, (juce::Component*) &saveButton })
        addAndMakeVisible (c);

    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (kScrollBar);
    pinnedView.setViewedComponent (&pinnedContent, false);
    pinnedView.setScrollBarsShown (true, false);
    pinnedView.setScrollBarThickness (kScrollBar);
    addChildComponent (pinnedView);

    refreshButton.setTooltip ("Re-read banks and ShaperBox's presets");
    collapseButton.setTooltip ("Close the drawer");
    banks.setEmptyNote ("Your banks show up here. Drag a folder of presets onto this drawer, or click Import folder.");
    banks.setTitle ("Banks");
    shaperBox.setTitle ("ShaperBox");
    for (auto* section : { &quick, &banks, &shaperBox }) content.addAndMakeVisible (*section);
    content.addChildComponent (subs);
    content.addAndMakeVisible (listTitle);
    addAndMakeVisible (backRandom);
    addAndMakeVisible (randomButton);
    addAndMakeVisible (chainButton);
    addAndMakeVisible (chainMenuButton);
    chainButton.onClick = [this] { makeChain(); };
    chainMenuButton.onClick = [this] { chainMenu(); };
    addAndMakeVisible (forwardRandom);
    backRandom.onClick = [this] { revisit (-1); };
    forwardRandom.onClick = [this] { revisit (1); };
    content.addAndMakeVisible (list);
    banks.setMouseClickGrabsKeyboardFocus (false);
    banks.addAndMakeVisible (importButton);
    banks.addAndMakeVisible (newBankButton);
    for (auto* button : { &importButton, &newBankButton })
        // Between the panel and the bank chips, so these read as buttons but not as banks.
        button->setColour (juce::TextButton::buttonColourId,
                           Palette::current().shelf.interpolatedWith (Palette::current().chip, 0.5f));
    banks.titleHeight = 30;
    importButton.onClick = [this] { if (importing == 0) chooseImportFolder(); };
    newBankButton.onClick = [this] { createBank(); };
    quick.onClick = [this] (int i)
    {
        constexpr Source choices[] { Source::All, Source::Favourites, Source::Recent };
        select (choices[i]);
    };
    banks.onClick = [this] (int i) { select (Source::Bank, i); };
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

    banks.onMenu = [this] (int i, juce::Point<int> screenPosition)
    {
        if (catalog != nullptr && i >= 0 && i < (int) catalog->banks.size())
            bankMenu (i, juce::PopupMenu::Options().withTargetComponent (banks)
                                                   .withTargetScreenArea (juce::Rectangle<int>().withPosition (screenPosition)));
    };
    randomButton.onClick = [this] { pickRandom(); };
    list.setWantsKeyboardFocus (true);
    list.onLoad = [this] (int row) { load (row, LoadSource::Row); };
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
    list.onToggleFavourite = [this] (int row) { toggleFavourite (list.entry (row)); };
    list.isFavourite = [this] (const juce::String& key) { return lists.isFavourite (key); };
    list.currentId = [this] { return proc.currentPresetId(); };

    prevButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (1); };
    saveButton.onClick = [this] { saveCurrent(); };
    saveAsButton.onClick = [this] { saveCurrentToBank(); };
    revertButton.onClick = [this] { revertCurrent(); };
    undoButton.onClick = [this] { undoLoad(); };
    newPresetButton.onClick = [this] { prepareNewPreset(); };
    bankActions.onClick = [this]
    {
        if (viewedBank()) bankMenu (sourceIndex, juce::PopupMenu::Options().withTargetComponent (bankActions));
    };
    addAndMakeVisible (favouriteButton);
    favouriteButton.onClick = [this] { toggleFavourite (currentEntry()); };
    currentButton.onClick = [this] { revealCurrent(); };
    currentButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    newPresetButton.setColour (juce::TextButton::buttonColourId, Palette::current().shelf);

    syncHistory();
    applyPinning();
    updateFooter();
    refresh (scanShaperBox);
}

BrowserPanel::~BrowserPanel()
{
    removeMouseListener (this);
    stopTimer();
    closing = true;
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
    learnHabits();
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
    else if (keepBank.isNotEmpty() && bankIndex (keepBank) < 0)
        select (Source::All);
    else if (keepBank.isNotEmpty())
    {
        sourceIndex = bankIndex (keepBank);   // keeps the search and the place in the list
        showList();
    }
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
    viewport.setViewPosition (0, 0);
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
        list.setRows (nullptr, {}, false, juce::String::fromUTF8 ("Loading presets…"));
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
    listTitle.setHeading (title, juce::String ((int) rows.size()));
    juce::StringArray keys;
    for (int row : rows) keys.add (catalog->entries[(size_t) row].key);
    picker.setList (std::move (keys));
    list.setRows (catalog, std::move (rows), origin, empty);
    updateFooter();
    updateSections();
    layoutContent();
}

void BrowserPanel::updateSections()
{
    if (catalog == nullptr) return;
    const bool searching = search.getText().trim().isNotEmpty();
    quick.setChips ({ "All", "Favourites", "Recently used" });
    quick.setSelected (searching ? -1 : source == Source::All ? 0 : source == Source::Favourites ? 1 : source == Source::Recent ? 2 : -1);
    juce::StringArray b;
    for (const auto& bank : catalog->banks) b.add (bank.label);
    banks.dropChipCount = b.size();
    banks.setShowEmptyNote (b.isEmpty());
    banks.setChips (b);
    banks.setSelected (! searching && source == Source::Bank ? sourceIndex : -1);

    juce::StringArray s;
    for (auto& c : catalog->categories) s.add (c.label);
    s.add ("Community");
    s.add ("Your presets");
    shaperBox.setChips (s);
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

void BrowserPanel::applyPinning()
{
    sectionsPinned = shellSettings.sectionsPinned();
    auto& sectionsHome = sectionsPinned ? pinnedContent : content;
    for (auto* section : { &quick, &banks, &shaperBox, &subs }) sectionsHome.addChildComponent (*section);
    auto& headingHome = sectionsPinned ? (juce::Component&) *this : content;
    for (juce::Component* c : { (juce::Component*) &listTitle, (juce::Component*) &newPresetButton, (juce::Component*) &bankActions })
        headingHome.addChildComponent (c);
    layoutContent();
}

void BrowserPanel::layoutContent()
{
    const int w = juce::jmax (100, body.getWidth() - kScrollBar);
    int y = 11;
    for (auto* section : { &quick, &banks, &shaperBox, &subs })
    {
        if (! section->isVisible()) continue;
        section->setBounds (0, y, w, section->heightForWidth (w));
        y += section->getHeight() + 3;
    }
    int edge = w - kBrowserInset;
    for (auto* button : { &newBankButton, &importButton })
    {
        // While importing, room for 100%, so nothing shifts as the number grows.
        const auto text = button == &importButton && importing > 0 ? juce::String ("Importing 100%") : button->getButtonText();
        const int width = 18 + (int) std::ceil (juce::GlyphArrangement::getStringWidth (type::control(), text));
        button->setBounds (edge - width, 4, width, 22);
        edge -= width + kChipGap;
    }

    pinnedView.setVisible (sectionsPinned && ! settingsShown);
    if (sectionsPinned)
    {
        // Always leave room for a few presets, however many banks there are.
        const int room = juce::jmax (0, body.getHeight() - 52 - 4 * PresetList::kRowHeight);
        pinnedContent.setSize (w, y);
        pinnedView.setBounds (body.withHeight (juce::jmin (y, room)));
        y = pinnedView.getBottom();
        viewport.setBounds (body.withTop (juce::jmin (body.getBottom(), y + 52)));
    }
    else viewport.setBounds (body);

    const bool bankView = viewedBank() != nullptr;
    for (auto* button : { &prevButton, &nextButton, &randomButton })
        button->setEnabled (list.numRows() > 0);
    list.canDrop = bankView;
    const bool showHeading = ! (sectionsPinned && settingsShown);
    listTitle.setVisible (showHeading);
    newPresetButton.setVisible (bankView && showHeading);
    bankActions.setVisible (bankView && showHeading);

    const int right = w - 4;
    listTitle.setBounds (kBrowserInset, y, right - kBrowserInset - (bankView ? 119 : 0), 52);
    newPresetButton.setBounds (right - 115, y + 12, 83, 28);
    bankActions.setBounds (right - 28, y + 12, 28, 28);
    list.setBounds (0, sectionsPinned ? 0 : y + 52, w, list.preferredHeight());
    content.setSize (w, list.getBottom());
    repaint();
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
int BrowserPanel::historyTarget (int direction) const
{
    if (auditionIndex < 0 || ! auditions[(size_t) auditionIndex].is (proc.currentPresetId())) return -1;
    for (int i = auditionIndex + direction; i >= 0 && i < (int) auditions.size(); i += direction)
        if (const auto& a = auditions[(size_t) i]; ! a.chain.isEmpty() || list.rowOfId (a.id) >= 0) return i;
    return -1;
}

void BrowserPanel::revisit (int direction)
{
    const int target = historyTarget (direction);
    if (target < 0) return;
    const auto a = auditions[(size_t) target];
    if (a.chain.isEmpty()) { load (list.rowOfId (a.id), LoadSource::History, target); return; }
    if (! loadSound (a.chain, a.id, a.name)) return;
    proc.setShellSetting ("chainRecipe", a.recipe);
    randomRevision = proc.presetRevision();
    auditionIndex = target;
    list.repaint();
    updateFooter();
}

// Makes room for a new audition after the current one, starting from the sound it replaces.
void BrowserPanel::rememberAudition (const juce::String& previous)
{
    if (auditionIndex < 0 || ! auditions[(size_t) auditionIndex].is (previous))
    {
        // Keep chains even when the sound came from elsewhere; they exist only here.
        if (std::none_of (auditions.begin(), auditions.end(), [] (const auto& a) { return ! a.chain.isEmpty(); }))
            auditions.clear();
        if (list.rowOfId (previous) >= 0) auditions.push_back ({ previous, {}, {}, {}, {}, false });
    }
    else auditions.resize ((size_t) auditionIndex + 1);
    if (auditions.size() > 100) auditions.erase (auditions.begin());
}

std::vector<int> BrowserPanel::chainEntries() const
{
    std::vector<int> entries;
    if (catalog == nullptr) return entries;
    for (const auto& bank : catalog->banks)
        if (shellSettings.chainBanks().contains (bank.bankId))
            entries.insert (entries.end(), bank.entries.begin(), bank.entries.end());
    if (shellSettings.chainBanks().isEmpty())
        for (int row = 0; row < list.numRows(); ++row)
            entries.push_back ((int) (list.entry (row) - catalog->entries.data()));
    return entries;
}

struct BrowserPanel::Generation
{
    std::shared_ptr<const Catalog> catalog;
    std::shared_ptr<const ChainHabits> habits;
    std::vector<int> sources;
    Wildness wildness;
    unsigned revision;
    juce::Random rng;
    std::set<juce::String> used;
    juce::String name;
    ChainDraft draft;
};

void BrowserPanel::makeChain()
{
    if (generating || catalog == nullptr || habits == nullptr || ! proc.shaperBox().isLoaded()) return;
    const auto sources = chainEntries();
    if (sources.empty())
    {
        showMessage (*this, "No source presets", "Choose a non-empty list or bank from the arrow beside Random chain.");
        return;
    }
    auto job = std::make_shared<Generation>();
    job->catalog = catalog;
    job->habits = habits;
    job->sources = sources;
    job->wildness = shellSettings.chainWildness();
    job->revision = proc.presetRevision();
    job->rng.setSeed (chainRandom.nextInt64());
    for (const auto& a : auditions) job->used.insert (a.name.toLowerCase());
    job->used.insert (proc.currentPresetName().toLowerCase());
    generating = true;
    chainButton.setButtonText (juce::String::fromUTF8 ("Building…"));
    updateFooter();
    continueChain (job);
}

void BrowserPanel::continueChain (std::shared_ptr<Generation> job)
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    pool.addJob ([this, safe, job]
    {
        if (job->name.isEmpty())
        {
            for (const auto& e : job->catalog->entries) job->used.insert (e.name.toLowerCase());
            job->name = makeChainName (job->rng, [&] (const auto& n) { return job->used.count (n.toLowerCase()) != 0; });
            job->draft.plan = planChain (*job->catalog, job->sources, *job->habits, job->wildness, job->rng);
        }
        const bool more = job->draft.advance (*job->catalog, &chainCache);
        if (! more) job->draft.finish (*job->habits, job->wildness, job->rng, job->name);
        juce::MessageManager::callAsync ([safe, job, more]
        {
            if (! safe) return;
            // Never replace a sound the user chose while this request was running. The job keeps
            // its own catalogue, so a refresh or a bank change meanwhile doesn't matter.
            const bool valid = safe->proc.presetRevision() == job->revision;
            if (valid && more && safe->workshop.convert (job->draft, safe->proc.shaperBox().format()))
            {
                safe->continueChain (job);
                return;
            }
            safe->generating = false;
            safe->chainButton.setButtonText ("Random chain");
            safe->updateFooter();
            if (valid) safe->applyChain (job->draft.result, job->name);
        });
    });
}

void BrowserPanel::applyChain (const RandomChain& chain, const juce::String& name)
{
    const auto previous = proc.currentPresetId();
    const auto id = "chain:" + juce::Uuid().toDashedString();
    if (chain.state.isEmpty() || ! loadSound (chain.state, id, name))
    {
        showMessage (*this, "Couldn't make a random chain",
                     "It needs presets with at least two different Shapers switched on. Try a bigger list, or choose banks from the arrow beside Random chain.");
        return;
    }
    const auto recipe = chain.recipe.joinIntoString ("\n");
    proc.setShellSetting ("chainRecipe", recipe);
    randomRevision = proc.presetRevision();
    rememberAudition (previous);
    auditions.push_back ({ id, {}, chain.state, recipe, name, false });
    auditionIndex = (int) auditions.size() - 1;
    list.repaint();
    updateFooter();
}

void BrowserPanel::chainMenu()
{
    if (catalog == nullptr) return;
    juce::PopupMenu menu;
    menu.setLookAndFeel (&lookAndFeel);
    const auto chosen = shellSettings.chainBanks();
    juce::StringArray ids;
    constexpr int kWildness = 10000;
    menu.addSectionHeader ("Wildness");
    for (int i = 0; i < wildnessNames().size(); ++i)
        menu.addItem (kWildness + i, wildnessNames()[i], true, i == (int) shellSettings.chainWildness());
    menu.addSeparator();
    menu.addSectionHeader ("Take Shapers from");
    juce::PopupMenu banksMenu;
    for (const auto& bank : catalog->banks)
    {
        ids.add (bank.bankId);
        const bool ticked = chosen.contains (bank.bankId);
        banksMenu.addItem (ids.size() + 1, bank.label, true, ticked);
    }
    menu.addItem (1, "The list I'm viewing", true, chosen.isEmpty());
    if (! ids.isEmpty()) menu.addSeparator();
    for (juce::PopupMenu::MenuItemIterator it (banksMenu); it.next();) menu.addItem (it.getItem());
    juce::Component::SafePointer<BrowserPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chainMenuButton), [safe, ids] (int result)
    {
        if (! safe || result <= 0) return;
        if (result >= kWildness) safe->shellSettings.setChainWildness ((Wildness) (result - kWildness));
        else if (result == 1) safe->shellSettings.setChainBanks ({});
        else
        {
            auto picked = safe->shellSettings.chainBanks();
            const auto& id = ids[result - 2];
            if (picked.contains (id)) picked.removeString (id);
            else picked.add (id);
            safe->shellSettings.setChainBanks (picked);
            safe->chainMenu();   // stays up, so several banks can be ticked
        }
        safe->updateChainTooltip();
    });
}

void BrowserPanel::updateChainTooltip()
{
    juce::StringArray names;
    if (catalog != nullptr)
        for (const auto& bank : catalog->banks)
            if (shellSettings.chainBanks().contains (bank.bankId)) names.add (bank.label);
    if (names.isEmpty() && ! shellSettings.chainBanks().isEmpty())
    {
        chainButton.setTooltip ("Selected banks are unavailable. Choose another source with the arrow.");
        return;
    }
    if (habits == nullptr)
    {
        chainButton.setTooltip (juce::String::fromUTF8 ("Learning how your banks build their chains…"));
        return;
    }
    chainButton.setTooltip ("Build a new sound from random Shapers in "
                            + (names.isEmpty() ? juce::String ("the list you're viewing") : names.joinIntoString (", "))
                            + "\nWildness: " + wildnessNames()[(int) shellSettings.chainWildness()]);
}

void BrowserPanel::learnHabits()
{
    habits.reset();
    juce::Component::SafePointer<BrowserPanel> safe (this);
    pool.addJob ([this, safe, c = catalog]
    {
        auto result = std::make_shared<ChainHabits>();
        for (const auto& bank : c->banks)
            for (int i : bank.entries)
            {
                if (closing) { chainCache.save(); return; }   // carry on from here next time
                result->learn (chainCache.modulesOf (c->entries[(size_t) i].file));
            }
        chainCache.save();
        juce::MessageManager::callAsync ([safe, result, c]
        {
            if (! safe || safe->catalog != c) return;
            safe->habits = result;
            safe->updateFooter();
        });
    });
}

void BrowserPanel::load (int row, LoadSource sourceOfLoad, int historyIndex)
{
    auto* e = list.entry (row);
    if (e == nullptr) return;
    juce::MemoryBlock blob;
    if (! e->file.loadFileAsData (blob))
    {
        showMessage (*this, "Couldn't load " + e->name, "Its preset file is missing:\n" + e->file.getFullPathName());
        return;
    }
    const auto previous = proc.currentPresetId();
    if (! loadSound (blob, e->id, e->name))
    {
        showMessage (*this, "Couldn't load " + e->name, "ShaperBox didn't accept this preset.");
        return;
    }
    // The processor also posts a deferred change notification. Associate the
    // scroll exception with this exact load, never with the next notification.
    const bool audition = sourceOfLoad == LoadSource::Random || sourceOfLoad == LoadSource::History;
    if (audition) randomRevision = proc.presetRevision();
    if (sourceOfLoad == LoadSource::History)
        auditionIndex = historyIndex;
    else
    {
        if (sourceOfLoad == LoadSource::Random) picker.accept (row);
        rememberAudition (previous);
        const bool haveChain = std::any_of (auditions.begin(), auditions.end(), [] (const auto& a) { return ! a.chain.isEmpty(); });
        if (audition || haveChain)
        {
            // Clicking through the list takes one place, so Back still reaches the chain quickly.
            if (! auditions.empty() && (auditions.back().id == e->id || (! audition && auditions.back().browsed)))
                auditions.pop_back();
            auditions.push_back ({ e->id, {}, {}, {}, {}, ! audition });
            auditionIndex = (int) auditions.size() - 1;
        }
        else
        {
            auditions.clear();
            auditionIndex = -1;
        }
    }
    lists.noteLoaded (e->key);
    updateSections();
    layoutContent();
    list.repaint();
    if (! audition) scrollToRow (row);
    updateFooter();
    if (sourceOfLoad == LoadSource::Row) list.grabKeyboardFocus();
}

void BrowserPanel::step (int delta)
{
    const int n = list.numRows();
    if (n == 0) return;
    const int row = list.rowOfId (proc.currentPresetId());
    const int next = row < 0 ? (delta > 0 ? 0 : n - 1) : juce::jlimit (0, n - 1, row + delta);
    if (next != row) load (next, LoadSource::Step);
}

void BrowserPanel::pickRandom()
{
    const auto* current = currentEntry();
    const int row = picker.choose (current ? current->key : juce::String());
    if (row >= 0) load (row, LoadSource::Random);
}

void BrowserPanel::toggleFavourite (const CatalogEntry* e)
{
    if (e == nullptr) return;
    lists.setFavourite (e->key, ! lists.isFavourite (e->key));
    if (source == Source::Favourites && search.getText().trim().isEmpty()) showList();
    else { updateSections(); layoutContent(); list.repaint(); updateFooter(); }
}

void BrowserPanel::mouseDown (const juce::MouseEvent& e)
{
    // A click can leave the same button focused, so focusLost alone is insufficient.
    lookAndFeel.setKeyboardNavigation (false);
    if (auto* focused = getCurrentlyFocusedComponent(); focused != nullptr && isParentOf (focused))
        focused->repaint();

    // Painted chips have no individual focus target. Keep keyboard commands on
    // the browser instead of letting JUCE pick the section's first child button.
    if (dynamic_cast<SectionView*> (e.eventComponent) != nullptr)
        grabKeyboardFocus();
}

void BrowserPanel::focusOfChildComponentChanged (FocusChangeType)
{
    if (! hasKeyboardFocus (true)) lookAndFeel.setKeyboardNavigation (false);
}

bool BrowserPanel::keyPressed (const juce::KeyPress& k)
{
    // JUCE performs forward and reverse traversal after this event bubbles up.
    if (k.isKeyCode (juce::KeyPress::tabKey)) lookAndFeel.setKeyboardNavigation (true);
    if (k == juce::KeyPress::upKey)   { step (-1); return true; }
    if (k == juce::KeyPress::downKey) { step (1); return true; }
    return false;
}

void BrowserPanel::syncHistory()
{
    if (proc.history.restored == proc.restoreRevision()) return;
    proc.history.restored = proc.restoreRevision();
    undo.reset();
    auditions.clear();
    auditionIndex = -1;
    const auto id = proc.currentPresetId();
    if (id.startsWith ("chain:"))
    {
        auditions.push_back ({ id, {}, proc.currentState(), proc.getShellSetting ("chainRecipe").toString(),
                               proc.currentPresetName(), false });
        auditionIndex = 0;
    }
}

void BrowserPanel::presetChanged()
{
    syncHistory();
    restoreBaseline();
    edited = proc.isEdited();
    updateFooter();
    list.repaint();
    if (randomRevision != proc.presetRevision()) scrollToRow (list.rowOfId (proc.currentPresetId()));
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
        if (randomRevision != proc.presetRevision()) revealCurrent();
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
    if (auto* entry = currentEntry()) text = entry->name + " [" + entry->origin + "]";
    else if (id.startsWith ("new:")) text = "New preset";
    return text.isEmpty() ? juce::String ("No preset loaded") : text;
}

void BrowserPanel::CurrentPresetButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    getLookAndFeel().drawButtonBackground (g, *this, juce::Colours::transparentBlack, over, down);
    g.setFont (type::control());
    g.setColour (findColour (juce::TextButton::textColourOffId));
    g.drawFittedText (getButtonText(), getLocalBounds().reduced (3, 0), juce::Justification::centredLeft, 1, 0.95f);
}

void BrowserPanel::updateFooter()
{
    backRandom.setEnabled (historyTarget (-1) >= 0);
    forwardRandom.setEnabled (historyTarget (1) >= 0);
    const auto text = currentDescription();
    const bool canReveal = ! settingsShown && list.rowOfId (proc.currentPresetId()) >= 0;
    const auto* entry = currentEntry();
    const bool favourite = entry != nullptr && lists.isFavourite (entry->key);
    favouriteButton.setEnabled (entry != nullptr);
    favouriteButton.setToggleState (favourite, juce::dontSendNotification);
    favouriteButton.setTooltip (entry == nullptr ? "No saved preset selected"
                                                : favourite ? "Remove from favourites" : "Add to favourites");
    currentButton.setEnabled (canReveal);
    currentButton.setButtonText (text + (edited ? juce::String::fromUTF8 ("  • edited") : juce::String()));
    const bool chain = proc.currentPresetId().startsWith ("chain:");
    currentButton.setTooltip (currentButton.getButtonText() + (canReveal ? "\nShow in preset list" : "")
                              + (chain ? "\nRandom chain\n" + proc.getShellSetting ("chainRecipe").toString() : juce::String()));
    chainButton.setEnabled (! generating && proc.shaperBox().isLoaded() && habits != nullptr);
    chainMenuButton.setEnabled (! generating && catalog != nullptr);
    updateChainTooltip();
    currentButton.setColour (juce::TextButton::textColourOffId, edited ? Palette::current().accent : Palette::current().chipText);
    const bool hasUndo = undo && undo->expires > juce::Time::getMillisecondCounterHiRes();
    for (auto* button : { &saveButton, &saveAsButton, &revertButton }) button->setVisible (! hasUndo);
    undoLabel.setVisible (hasUndo);
    undoButton.setVisible (hasUndo);
    if (hasUndo)
    {
        undoLabel.setText ("Unsaved: " + undo->name, juce::dontSendNotification);
        undoLabel.setTooltip ("Unsaved changes to " + undo->name);
    }
    saveButton.setEnabled (edited && ! saving);
    saveAsButton.setEnabled (proc.shaperBox().isLoaded() && ! saving);
    revertButton.setEnabled (edited && currentEntry() != nullptr && ! saving);
}

//==============================================================================
void BrowserPanel::chooseImportFolder()
{
    auto start = juce::File ("/Volumes").isDirectory() ? juce::File ("/Volumes")
                                                       : juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Choose one or more bank folders to import", start);
    choosing = true;
    juce::Component::SafePointer<BrowserPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        safe->choosing = false;
        safe->startImports (fc.getResults());
    });
}

// Copies the folders in on the background thread, one bank each, showing how far it is.
void BrowserPanel::runImports (juce::Array<juce::File> folders, juce::StringArray names)
{
    juce::Component::SafePointer<BrowserPanel> safe (this);
    ++importing;
    showImportProgress (0);
    pool.addJob ([this, safe, folders, names]
    {
        juce::StringArray lines;
        juce::String lastId;
        int shown = 0, imported = 0;
        for (int i = 0; i < folders.size(); ++i)
        {
            auto r = importFolder (folders[i], names[i], lib, [&] (float done)
            {
                const int percent = (int) (100.0f * ((float) i + done) / (float) folders.size());
                if (percent == shown) return;
                shown = percent;
                juce::MessageManager::callAsync ([safe, percent] { if (safe) safe->showImportProgress (percent); });
            });
            lines.add (importSummary (names[i], r));
            imported += r.imported;
            if (r.bankId.isNotEmpty()) lastId = r.bankId;
        }
        lib.ensureIds();
        auto c = std::make_shared<const Catalog> (buildCatalog (lib, sbIndex));
        const juce::String title = imported == 0 ? "Nothing imported" : folders.size() == 1 ? "Bank imported" : "Banks imported";
        juce::MessageManager::callAsync ([safe, c, lines, lastId, title]
        {
            if (safe == nullptr) return;
            --safe->importing;
            safe->showImportProgress (0);
            safe->catalogReady (c, lastId);
            showMessage (*safe, title, lines.joinIntoString ("\n\n"));
        });
    });
}

void BrowserPanel::showImportProgress (int percent)
{
    importPercent = percent;
    importButton.setInterceptsMouseClicks (importing == 0, false);   // not disabled: that would dim the number
    importButton.setButtonText (importing == 0 ? "Import folder" : "Importing " + juce::String (percent) + "%");
    layoutContent();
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
    juce::Array<juce::File> dropped;
    for (auto& f : files) dropped.add (juce::File (f));
    startImports (std::move (dropped));
}

// One folder asks for the bank's name; several are named after their folders.
void BrowserPanel::startImports (juce::Array<juce::File> folders)
{
    folders.removeIf ([] (const juce::File& f) { return ! f.isDirectory(); });
    if (folders.isEmpty()) return;
    juce::StringArray names;
    for (auto& f : folders) names.add (cleanBankName (f.getFileName()));
    if (folders.size() == 1)
        askText (*this, "Import bank", "Name for the bank from \"" + folders[0].getFileName() + "\":", names[0], "Import",
                 [this, folders] (juce::String name) { runImports (folders, { name }); });
    else
        confirm (*this, "Import " + juce::String (folders.size()) + " banks?",
                 "Each folder becomes its own bank, named after the folder.", "Import",
                 [this, folders, names] { runImports (folders, names); });
}

void BrowserPanel::bankMenu (int i, juce::PopupMenu::Options placement)
{
    auto bank = catalog->banks[(size_t) i];
    const int n = (int) catalog->banks.size();
    juce::PopupMenu m;
    m.setLookAndFeel (&lookAndFeel);
    m.addItem (1, juce::String::fromUTF8 ("Rename…"));
    m.addItem (2, "Move up", i > 0);
    m.addItem (3, "Move down", i < n - 1);
    m.addSeparator();
    m.addItem (4, juce::String::fromUTF8 ("Export as .fxp…"));
    m.addSeparator();
    m.addItem (5, juce::String::fromUTF8 ("Move to Trash…"));
    juce::Component::SafePointer<BrowserPanel> safe (this);
    m.showMenuAsync (placement, [safe, bank, i] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        const auto id = bank.bankId;
        switch (r)
        {
            case 1:
                askText (self, "Rename bank", {}, bank.label, "Rename", [safe, id] (juce::String name)
                { if (safe) safe->changeLibrary ([id, name] (BankLibrary& l) { return l.renameBank (id, name); }, "Couldn't rename the bank."); });
                break;
            case 2:
            case 3:
                self.changeLibrary ([id, i, r] (BankLibrary& l) { return l.moveBank (id, r == 2 ? i - 1 : i + 1); }, "Couldn't move the bank.");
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
                        juce::StringArray failed;
                        auto folder = exportBank (l, id, dest, v != 0 ? v : kFallbackFxVersion, &failed);
                        juce::MessageManager::callAsync ([safe, folder, label, failed]
                        {
                            if (safe == nullptr) return;
                            if (folder == juce::File()) { showMessage (*safe, "Export failed", "Couldn't write the " + label + " folder there."); return; }
                            folder.revealToUser();
                            if (failed.isEmpty())
                                showMessage (*safe, "Bank exported", label + " was exported as .fxp files to\n" + folder.getFullPathName());
                            else
                                showMessage (*safe, "Some presets weren't exported", "These presets of " + label + " couldn't be written to\n"
                                             + folder.getFullPathName() + "\n\n" + failed.joinIntoString ("\n"));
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
                { if (safe) safe->changeLibrary ([id] (BankLibrary& l) { return l.trashBank (id); }, "Couldn't move the bank to the Trash."); });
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
                                proc.currentPresetName(), proc.getShellSetting ("chainRecipe").toString(),
                                proc.restoreRevision(), drawerOpen ? juce::Time::getMillisecondCounterHiRes() + 6000 : 0 };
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
    if (before.restored != proc.restoreRevision()) return;
    if (! proc.loadPreset (before.state, before.id, before.name, &before.baseline))
        showMessage (*this, "Couldn't restore preset", "ShaperBox couldn't load the previous sound.");
    else
    {
        proc.setShellSetting ("chainRecipe", before.recipe);
        auditionIndex = -1;
        for (int i = (int) auditions.size(); --i >= 0;)
            if (auditions[(size_t) i].is (before.id)) { auditionIndex = i; break; }
        if (before.id.startsWith ("chain:"))
        {
            randomRevision = proc.presetRevision();
            if (auditionIndex < 0)
            {
                auditions.push_back ({ before.id, {}, before.state, before.recipe, before.name, false });
                auditionIndex = (int) auditions.size() - 1;
            }
        }
    }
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
    menu.setLookAndFeel (&lookAndFeel);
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
                            for (auto& a : safe->auditions)
                                if (a.is (safe->proc.currentPresetId())) a.savedAs = entry.id;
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
    menu.setLookAndFeel (&lookAndFeel);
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
    updateFooter();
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
    const int w = juce::jmax (100, settingsPage.getWidth());
    int y = 6;
    sideChoice.setBounds (0, y, w, sideChoice.heightForWidth (w));
    y += sideChoice.getHeight() + 3;
    pinChoice.setChips ({ "Scroll with presets", "Stay in place" });
    pinChoice.setSelected (shellSettings.sectionsPinned() ? 1 : 0);
    pinChoice.setBounds (0, y, w, pinChoice.heightForWidth (w));
    y += pinChoice.getHeight() + 12;
    backButton.setBounds (10, y, 130, 26);
}

bool BrowserPanel::isBusy() const
{
    return dropHighlight || choosing || importing > 0 || isDragAndDropActive() || juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0;
}

void BrowserPanel::paint (juce::Graphics& g)
{
    const auto& p = Palette::current();
    g.fillAll (p.background);
    const int top = settingsShown ? getHeight() : (sectionsPinned ? 0 : viewport.getY() + content.getY()) + listTitle.getY();
    g.setColour (p.panel);
    g.fillRect (0, 0, getWidth(), juce::jmax (0, top));
    g.setGradientFill (juce::ColourGradient (p.headingTop, 0, (float) top, p.background, 0, (float) top + 52, false));
    g.fillRect (0, top, getWidth(), 52);
    g.setColour (p.line);
    g.fillRect (0, 0, getWidth(), kToolsHeight);
    g.fillRect (0, getHeight() - kFooterHeight, getWidth(), kFooterHeight);
}

void BrowserPanel::paintOverChildren (juce::Graphics& g)
{
    g.setColour (Palette::current().accent);
    if (importing > 0)
        g.fillRect (0, kToolsHeight - 2, juce::roundToInt ((float) getWidth() * (float) importPercent / 100.0f), 2);
    if (! dropHighlight) return;
    g.drawRect (getLocalBounds().toFloat(), 1.25f);
}

void BrowserPanel::resized()
{
    auto r = getLocalBounds();
    auto tools = r.removeFromTop (kToolsHeight).reduced (10);
    for (auto* button : { &collapseButton, &gearButton, &refreshButton })
    {
        button->setBounds (tools.removeFromRight (30));
        tools.removeFromRight (5);
    }
    search.setBounds (tools);

    auto footer = r.removeFromBottom (kFooterHeight).reduced (kBrowserInset - 2, 4);
    auto headerRow = footer.removeFromTop (30);
    prevButton.setBounds (headerRow.removeFromLeft (22));
    nextButton.setBounds (headerRow.removeFromLeft (22));
    headerRow.removeFromLeft (3);
    backRandom.setBounds (headerRow.removeFromLeft (24).reduced (0, 1));
    headerRow.removeFromLeft (1);
    randomButton.setBounds (headerRow.removeFromLeft (28).reduced (0, 1));
    headerRow.removeFromLeft (1);
    forwardRandom.setBounds (headerRow.removeFromLeft (24).reduced (0, 1));
    headerRow.removeFromLeft (3);
    favouriteButton.setBounds (headerRow.removeFromRight (26));
    currentButton.setBounds (headerRow);
    chainButton.setBounds (footer.removeFromLeft (98).reduced (2));
    chainMenuButton.setBounds (footer.removeFromLeft (20).reduced (0, 2));
    footer.removeFromLeft (3);
    auto actionRow = footer;
    saveAsButton.setBounds (actionRow.removeFromRight (70).reduced (2));
    revertButton.setBounds (actionRow.removeFromLeft (actionRow.getWidth() * 54 / 100).reduced (2));
    saveButton.setBounds (actionRow.reduced (2));
    undoButton.setBounds (footer.removeFromRight (54).reduced (2));
    undoLabel.setBounds (footer);

    body = r;
    settingsPage.setBounds (r);
    updateSettingsPage();
    layoutContent();
}
}
