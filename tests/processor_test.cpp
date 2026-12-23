#include <catch2/catch_test_macros.hpp>
#include "ui/BrowserPanel.h"
#include "plugin/PluginProcessor.h"
#include "plugin/PluginEditor.h"
#include "core/ShaperShellState.h"
#include "core/StateExtract.h"
#include "TestUtil.h"

using namespace shapershell;

namespace
{
    PluginProcessor::Options failingLoader (const juce::File& dataDir)
    {
        PluginProcessor::Options o;
        o.dataDir = dataDir;
        o.loader = [] (host::HostedShaperBox&, juce::String& error) { error = "not installed (test)"; return false; };
        return o;
    }

    PluginProcessor::Options realLoader (const juce::File& dataDir)
    {
        PluginProcessor::Options o;
        o.dataDir = dataDir;
        o.loader = [] (host::HostedShaperBox& sb, juce::String& error)
        { return sb.load (host::PluginFormat::VST3, 44100.0, 512, error); };
        o.formatName = "vst3";
        return o;
    }
}

TEST_CASE("without ShaperBox, state is kept byte for byte and audio passes through")
{
    testutil::TempDir t;
    PluginProcessor p (failingLoader (t.dir));
    REQUIRE (p.loadError().contains ("not installed"));

    juce::MemoryBlock x ("SPSH\x01\x00\x00\x00 some saved project state", 34);
    p.setStateInformation (x.getData(), (int) x.getSize());
    juce::MemoryBlock got;
    p.getStateInformation (got);
    REQUIRE (got == x);

    p.prepareToPlay (44100.0, 64);
    juce::AudioBuffer<float> buf (4, 64);
    juce::Random rng (1);
    for (int ch = 0; ch < 4; ++ch)
        for (int i = 0; i < 64; ++i) buf.setSample (ch, i, rng.nextFloat() - 0.5f);
    juce::AudioBuffer<float> in (buf);
    juce::MidiBuffer midi;
    p.processBlock (buf, midi);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 64; ++i) REQUIRE (buf.getSample (ch, i) == in.getSample (ch, i));
}

TEST_CASE("without ShaperBox, the window says what's needed and has no drawer")
{
    testutil::TempDir t;
    const auto broken = t.dir.getChildFile ("Broken.vst3");
    REQUIRE (broken.createDirectory());
    struct Case { host::PluginFormat format; juce::String where, title, version; };
    for (const auto& c : { Case { host::PluginFormat::VST3, t.dir.getChildFile ("None.vst3").getFullPathName(), "Unbox needs ShaperBox 3", "VST3 version" },
                           Case { host::PluginFormat::AU, "AudioUnit:Effects/aumf,None,None", "Unbox needs ShaperBox 3", "Audio Unit version" },
                           Case { host::PluginFormat::VST3, broken.getFullPathName(), "ShaperBox 3 didn't open", "VST3 version" } })
    {
        PluginProcessor::Options o;
        o.dataDir = t.dir;
        o.loader = [c] (host::HostedShaperBox& sb, juce::String& error)
        {
            sb.setSearchOverrideForTests (c.where);
            return sb.load (c.format, 44100.0, 512, error);
        };
        PluginProcessor p (o);
        REQUIRE_FALSE (p.shaperBox().isLoaded());
        const auto notice = PluginEditor::noticeWithout (p.shaperBox());
        REQUIRE (notice.title == c.title);
        REQUIRE (notice.body.contains (c.version));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* ours = dynamic_cast<PluginEditor*> (editor.get());
        REQUIRE (ours != nullptr);
        REQUIRE (ours->getDrawer() == nullptr);
        REQUIRE (ours->getWidth() == 520);
        p.setStateInformation ("SPSH", 4);   // opening a project behind the window is harmless
    }
}

TEST_CASE("the drawer shows how far an import is, then the new banks")
{
    testutil::TempDir t;
    juce::StringArray folders;
    for (const auto* name : { "One", "Two" })
    {
        const auto folder = t.dir.getChildFile (name);
        REQUIRE (folder.createDirectory());
        REQUIRE (testutil::bankFixtures().getChildFile ("files/GOXAN-#DEEPINURMOM.fst").copyFileTo (folder.getChildFile ("a.fst")));
        folders.add (folder.getFullPathName());
    }
    const auto data = t.dir.getChildFile ("data");
    PluginProcessor proc (failingLoader (data));
    ui::BrowserPanel panel (proc, data, false);
    panel.setSize (300, 540);
    auto* loop = juce::MessageManager::getInstance();
    std::function<juce::Button* (juce::Component&, const juce::String&)> find = [&find] (juce::Component& in, const juce::String& text) -> juce::Button*
    {
        for (auto* child : in.getChildren())
        {
            if (auto* b = dynamic_cast<juce::Button*> (child); b != nullptr && b->getButtonText().startsWith (text)) return b;
            if (auto* b = find (*child, text)) return b;
        }
        return nullptr;
    };
    auto* button = find (panel, "Import folder");
    REQUIRE (button != nullptr);
    REQUIRE_FALSE (panel.isBusy());

    panel.filesDropped (folders, 0, 0);
    auto* dialog = juce::Component::getCurrentlyModalComponent();
    REQUIRE (dialog != nullptr);
    auto* ok = find (*dialog, "Import");
    REQUIRE (ok != nullptr);
    ok->onClick();
    for (int i = 0; i < 100 && ! button->getButtonText().startsWith ("Importing"); ++i) loop->runDispatchLoopUntil (1);
    REQUIRE (button->getButtonText().startsWith ("Importing"));
    REQUIRE (panel.isBusy());   // so the drawer stays open

    for (int i = 0; i < 200 && button->getButtonText() != "Import folder"; ++i) loop->runDispatchLoopUntil (10);
    REQUIRE (button->getButtonText() == "Import folder");
    REQUIRE (BankLibrary (data.getChildFile ("Banks")).banks().size() == 2);
    if (auto* done = juce::Component::getCurrentlyModalComponent()) done->exitModalState (0);
    loop->runDispatchLoopUntil (20);
}

TEST_CASE("without ShaperBox, cached parameters keep automation lanes")
{
    testutil::TempDir t;
    t.dir.getChildFile ("params-vst3.json").replaceWithText (
        R"([{"id":"a","name":"Mix","default":1.0},{"id":"b","name":"Rate","default":0.25}])");
    auto o = failingLoader (t.dir);
    o.formatName = "vst3";
    PluginProcessor p (o);
    auto& params = p.getParameters();
    REQUIRE (params.size() == 2);
    REQUIRE (params[0]->getName (100) == "Mix");
    REQUIRE (params[1]->getDefaultValue() == 0.25f);
    params[1]->setValue (0.75f);
    REQUIRE (params[1]->getValue() == 0.75f);
}

TEST_CASE("ShaperShell mirrors ShaperBox's parameters", "[shaperbox]")
{
    testutil::TempDir t;
    PluginProcessor p (realLoader (t.dir));
    REQUIRE (p.loadError().isEmpty());
    auto& hosted = p.shaperBox().instance()->getParameters();
    auto& mine = p.getParameters();
    REQUIRE (mine.size() == hosted.size());
    REQUIRE (mine.size() > 0);
    for (int i = 0; i < mine.size(); ++i)
    {
        REQUIRE (mine[i]->getName (100) == hosted[i]->getName (100));
        REQUIRE (mine[i]->getDefaultValue() == hosted[i]->getDefaultValue());
    }
    REQUIRE (t.dir.getChildFile ("params-vst3.json").existsAsFile());

    // host -> ShaperBox
    auto* target = hosted[0];
    auto v = target->getValue() > 0.5f ? 0.2f : 0.8f;
    mine[0]->setValue (v);
    REQUIRE (std::abs (target->getValue() - v) < 1e-4f);

    // ShaperBox -> host listeners
    struct L : juce::AudioProcessorParameter::Listener
    {
        int changes = 0, gestures = 0;
        void parameterValueChanged (int, float) override { ++changes; }
        void parameterGestureChanged (int, bool) override { ++gestures; }
    } l;
    mine[0]->addListener (&l);
    target->beginChangeGesture();
    target->setValueNotifyingHost (v > 0.5f ? 0.1f : 0.9f);
    target->endChangeGesture();
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    mine[0]->removeListener (&l);
    REQUIRE (l.changes >= 1);
    REQUIRE (l.gestures == 2);
}

TEST_CASE("loading a preset sets ShaperBox and is remembered in the saved state", "[shaperbox]")
{
    testutil::TempDir t;
    PluginProcessor p (realLoader (t.dir));
    REQUIRE (p.loadError().isEmpty());
    auto blob = *extractState (testutil::bankFixtures().getChildFile ("files/BIOSPHERE-ASPEN (jasper).fxp"));
    REQUIRE (p.loadPreset (blob, "bio/ASPEN.sbstate", "ASPEN"));

    juce::MemoryBlock saved;
    p.getStateInformation (saved);
    juce::MemoryBlock sbState;
    juce::var shell;
    REQUIRE (ShaperShellState::unpack (saved, sbState, shell));
    REQUIRE (shell["presetId"].toString() == "bio/ASPEN.sbstate");
    REQUIRE (shell["presetName"].toString() == "ASPEN");
    auto inner = host::unwrapFromShaperBox (sbState, host::PluginFormat::VST3);
    REQUIRE (testutil::sameState (testutil::decodeBlob (inner), testutil::decodeBlob (blob)));

    // A second ShaperShell restored from that state is on the same preset.
    PluginProcessor q (realLoader (t.dir));
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    REQUIRE (q.currentPresetName() == "ASPEN");
    juce::MemoryBlock saved2;
    q.getStateInformation (saved2);
    juce::MemoryBlock sb2; juce::var shell2;
    REQUIRE (ShaperShellState::unpack (saved2, sb2, shell2));
    REQUIRE (testutil::sameState (testutil::decodeBlob (host::unwrapFromShaperBox (sb2, host::PluginFormat::VST3)),
                                  testutil::decodeBlob (blob)));
}

TEST_CASE ("loaded sounds, a changed master mix and new presets report edit state", "[shaperbox]")
{
    testutil::TempDir temp;
    PluginProcessor p (realLoader (temp.dir));
    REQUIRE (p.loadError().isEmpty());
    REQUIRE_FALSE (p.isEdited());
    juce::MemoryBlock state;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (state));
    REQUIRE (p.loadPreset (state, "sb:sample", "Sample"));
    REQUIRE_FALSE (p.isEdited());
    auto tree = testutil::decodeBlob (state);
    auto mix = tree.getChildWithProperty ("id", "masterMix");
    REQUIRE (mix.isValid());
    mix.setProperty ("value", 0.25, nullptr);
    juce::MemoryOutputStream out;
    out.write ("#zip#\0", 6);
    {
        juce::GZIPCompressorOutputStream compressed (out);
        tree.writeToStream (compressed);
    }
    REQUIRE (p.shaperBox().setPresetBlob (out.getMemoryBlock()));
    REQUIRE (p.isEdited());
    REQUIRE (p.loadPreset (state, "chain:test", "Test Chain"));
    REQUIRE (p.shaperBox().setPresetBlob (out.getMemoryBlock()));
    juce::MemoryBlock project;
    p.getStateInformation (project);
    p.setStateInformation (project.getData(), (int) project.getSize());
    REQUIRE (p.isEdited());
    REQUIRE (p.shaperBox().setPresetBlob (state));
    REQUIRE_FALSE (p.isEdited());
    REQUIRE (p.startNewPreset ("Demo", state));
    REQUIRE (p.isEdited());
    REQUIRE (p.currentPresetId() == "new:Demo");
}

TEST_CASE ("Random stays under the pointer across repeated auditions in a large library", "[shaperbox]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    testutil::TempDir temp;
    const auto bank = temp.dir.getChildFile ("Banks/Studio");
    REQUIRE (bank.createDirectory().wasOk());
    // Give each row its own identity but share one valid sound to keep the fixture small.
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").copyFileTo (bank.getChildFile ("sound.sbstate")));
    juce::String json ("{\"imported\":\"2025-01-01T12:00:00Z\",\"presets\":[");
    for (int i = 1; i <= 8192; ++i)
    {
        if (i > 1) json << ",";
        json << "{\"id\":\"" << i << "\",\"name\":\"Sound " << i << "\",\"file\":\"sound.sbstate\"}";
    }
    REQUIRE (bank.getChildFile ("bank.json").replaceWithText (json + "]}"));

    PluginProcessor proc (realLoader (temp.dir));
    REQUIRE (proc.loadError().isEmpty());
    ui::BrowserPanel panel (proc, temp.dir, false);
    panel.setSize (300, 540);
    panel.setVisible (true);
    proc.onPresetChanged = [&panel] { panel.presetChanged(); };
    auto* loop = juce::MessageManager::getInstance();
    auto* list = dynamic_cast<ui::PresetList*> (panel.getComponentAt (60, 420));
    for (int i = 0; i < 200 && (list == nullptr || list->numRows() == 0); ++i)
    {
        loop->runDispatchLoopUntil (25);
        list = dynamic_cast<ui::PresetList*> (panel.getComponentAt (60, 420));
    }
    REQUIRE (list != nullptr);
    REQUIRE (list->numRows() == 8192);
    auto* view = list->findParentComponentOfClass<juce::Viewport>();
    REQUIRE (view != nullptr);
    juce::Button* dice = nullptr;
    for (auto* child : panel.getChildren())
        if (child->getName() == "Random preset from this list") dice = dynamic_cast<juce::Button*> (child);
    REQUIRE (dice != nullptr);
    const auto pointer = panel.getLocalArea (dice, dice->getLocalBounds()).getCentre();
    panel.setDrawerOpen (true);
    auto* back = dynamic_cast<juce::Button*> (panel.getComponentAt (pointer.translated (-26, 0)));
    auto* forward = dynamic_cast<juce::Button*> (panel.getComponentAt (pointer.translated (26, 0)));
    REQUIRE (back != nullptr);
    REQUIRE (forward != nullptr);
    REQUIRE_FALSE (back->isEnabled());
    REQUIRE_FALSE (forward->isEnabled());
    juce::StringArray order;
    std::set<juce::String> heard;
    for (int i = 0; i < 5; ++i)
    {
        REQUIRE (panel.getComponentAt (pointer) == dice);
        const auto start = view->getViewPosition();
        dice->onClick();
        REQUIRE (view->getViewPosition() == start);
        loop->runDispatchLoopUntil (50);
        REQUIRE (view->getViewPosition() == start);
        order.add (proc.currentPresetId());
        REQUIRE (heard.insert (proc.currentPresetId()).second);
        REQUIRE (list->rowOfId (proc.currentPresetId()) >= 0);
        REQUIRE (panel.getComponentAt (pointer) == dice);
    }
    panel.setDrawerOpen (false);
    panel.setDrawerOpen (true);
    REQUIRE (view->getViewPositionY() == 0);
    view->setViewPosition (0, 120000);
    for (int i = 3; i >= 0; --i)
    {
        REQUIRE (back->isEnabled());
        back->onClick();
        REQUIRE (proc.currentPresetId() == order[i]);
    }
    REQUIRE_FALSE (back->isEnabled());
    REQUIRE (forward->isEnabled());
    forward->onClick();
    loop->runDispatchLoopUntil (50);
    REQUIRE (proc.currentPresetId() == order[1]);
    REQUIRE (view->getViewPositionY() == 120000);
    REQUIRE (panel.getComponentAt (pointer) == dice);
    dice->onClick();
    loop->runDispatchLoopUntil (50);
    REQUIRE (view->getViewPositionY() == 120000);
    REQUIRE_FALSE (forward->isEnabled());
    auto* heart = dynamic_cast<juce::Button*> (panel.getComponentAt (280, 490));
    REQUIRE (heart != nullptr);
    REQUIRE (heart->isEnabled());
    const auto picked = proc.currentPresetId();
    const auto row = list->rowOfId (picked);
    const auto key = list->entry (row)->key;
    heart->onClick();
    loop->runDispatchLoopUntil (50);
    REQUIRE (heart->getToggleState());
    REQUIRE (list->isFavourite (key));
    REQUIRE (proc.currentPresetId() == picked);
    REQUIRE (view->getViewPositionY() == 120000);
    REQUIRE (back->isEnabled());
    back->onClick();
    REQUIRE_FALSE (heart->getToggleState());
    REQUIRE (proc.currentPresetId() == order[1]);
    forward->onClick();
    REQUIRE (heart->getToggleState());
    list->onToggleFavourite (row);
    REQUIRE_FALSE (heart->getToggleState());
    REQUIRE_FALSE (list->isFavourite (key));
    REQUIRE (view->getViewPositionY() == 120000);
    auto* current = dynamic_cast<juce::Button*> (panel.getComponentAt (160, 490));
    REQUIRE (current != nullptr);
    REQUIRE (current->getButtonText().contains (proc.currentPresetName()));
    current->onClick();
    const auto visible = [&]
    {
        const auto row = list->rowOfId (proc.currentPresetId());
        return view->getViewArea().contains (list->rowBounds (row).translated (0, list->getY()));
    };
    REQUIRE (visible());
    view->setViewPosition (0, 0);
    panel.step (list->rowOfId (proc.currentPresetId()) == 8191 ? -1 : 1);
    REQUIRE (visible());
    REQUIRE_FALSE (back->isEnabled());
    proc.onPresetChanged = nullptr;
}

#include "core/StateInfo.h"

TEST_CASE("Generated chain preserves module order and settings in both ShaperBox formats")
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::MemoryBlock fixture;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (fixture));
    for (auto format : { host::PluginFormat::AU, host::PluginFormat::VST3 })
    {
        host::HostedShaperBox box;
        juce::String error;
        REQUIRE (box.load (format, 44100, 512, error));
        auto read = [&] { return host::unwrapFromShaperBox (box.getState(), format); };
        auto blank = read();
        REQUIRE (box.setPresetBlob (fixture));
        auto donor = read();
        ChainPart a { "volume", "A", donor }, b { "time", "B", donor }, c { "crush", "C", donor };
        REQUIRE (assembleChain (blank, { a, a }).isEmpty());
        REQUIRE (assembleChain (blank, { { "filter", "missing", donor } }).isEmpty());
        auto chain = assembleChain (blank, { a, b, c });
        REQUIRE_FALSE (chain.isEmpty());
        REQUIRE (chainOrder (chain).joinIntoString (",") == "volume,time,crush");
        REQUIRE (box.setPresetBlob (chain));
        auto restored = read();
        REQUIRE (chainOrder (restored) == chainOrder (chain));
        REQUIRE (sameSound (chain, restored));
    }
}

// The preset with these modules in its chain, switched on or off.
static juce::MemoryBlock withModules (const juce::MemoryBlock& state, const juce::StringArray& on, const juce::StringArray& off)
{
    auto tree = testutil::decodeBlob (state);
    auto set = [&tree] (const juce::String& id, bool active)
    {
        auto module = tree.getChildWithProperty ("id", id);
        module.getChildWithProperty ("id", "VISIBLE").setProperty ("value", true, nullptr);
        module.getChildWithProperty ("id", "on").setProperty ("value", active, nullptr);
    };
    for (const auto& id : on) set (id, true);
    for (const auto& id : off) set (id, false);
    juce::MemoryOutputStream out;
    out.write ("#zip#\0", 6);
    {
        juce::GZIPCompressorOutputStream compressed (out);
        tree.writeToStream (compressed);
    }
    return out.getMemoryBlock();
}

TEST_CASE ("Random chain builds from the list or ticked banks, and the arrows keep every chain", "[shaperbox]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    testutil::TempDir temp;
    auto addBank = [&] (const juce::String& id, const juce::String& modules)
    {
        const auto bank = temp.dir.getChildFile ("Banks/" + id);
        REQUIRE (bank.createDirectory().wasOk());
        juce::MemoryBlock fixture;
        REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (fixture));
        const auto state = withModules (fixture, { "time", "volume", "crush" }, {});
        REQUIRE (bank.getChildFile ("sound.sbstate").replaceWithData (state.getData(), state.getSize()));
        REQUIRE (bank.getChildFile ("bank.json").replaceWithText (
            "{\"imported\":\"2025-01-01T12:00:00Z\",\"presets\":[{\"id\":\"" + id + "1\",\"name\":\"" + id
            + " sound\",\"file\":\"sound.sbstate\",\"modules\":[" + modules + "]}]}"));
    };
    addBank ("Alpha", "\"time\",\"volume\"");
    addBank ("Beta", "\"volume\",\"crush\"");
    ShellSettings (temp.dir.getChildFile ("settings.json")).setChainBanks ({ "Beta" });

    PluginProcessor proc (realLoader (temp.dir));
    REQUIRE (proc.loadError().isEmpty());
    ui::BrowserPanel panel (proc, temp.dir, false);
    panel.setSize (300, 540);
    panel.setVisible (true);
    proc.onPresetChanged = [&panel] { panel.presetChanged(); };
    panel.setDrawerOpen (true);
    auto button = [&panel] (const juce::String& name)
    {
        for (auto* child : panel.getChildren())
            if (child->getName() == name) return dynamic_cast<juce::Button*> (child);
        return (juce::Button*) nullptr;
    };
    auto* chain = button ("Random chain");
    auto* back = button ("Previous random audition");
    auto* forward = button ("Next random audition");
    REQUIRE ((chain && back && forward));
    auto settle = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (50); };
    for (int i = 0; i < 100 && ! chain->isEnabled(); ++i) settle();
    REQUIRE (chain->isEnabled());
    REQUIRE (chain->getTooltip().contains ("Beta"));

    juce::StringArray ids, names;
    std::vector<juce::MemoryBlock> sounds;
    for (int i = 0; i < 3; ++i)
    {
        chain->onClick();
        REQUIRE_FALSE (chain->isEnabled());
        for (int wait = 0; wait < 150 && ! chain->isEnabled(); ++wait) settle();
        REQUIRE (chain->isEnabled());
        settle();
        ids.add (proc.currentPresetId());
        sounds.push_back (proc.currentState());
        REQUIRE_FALSE (names.contains (proc.currentPresetName()));
        names.add (proc.currentPresetName());
        REQUIRE (juce::StringArray::fromTokens (names[i], false).size() == 2);
        REQUIRE (testutil::decodeBlob (sounds.back())["ProgramName"].toString() == names[i]);
        REQUIRE_FALSE (proc.isEdited());
        auto order = chainOrder (sounds.back());
        order.sort (false);
        REQUIRE (order.joinIntoString (",") == "crush,volume");   // Beta's modules only
        const auto recipe = proc.getShellSetting ("chainRecipe").toString();
        REQUIRE (recipe.contains ("Crush"));
        REQUIRE (recipe.contains ("Beta sound"));
        REQUIRE_FALSE (recipe.contains ("Alpha"));
    }
    REQUIRE_FALSE (forward->isEnabled());

    panel.step (1);   // browsing on doesn't lose the chains
    panel.step (1);
    settle();
    REQUIRE_FALSE (proc.currentPresetId().startsWith ("chain:"));
    for (int i = 2; i >= 0; --i)
    {
        REQUIRE (back->isEnabled());
        back->onClick();
        settle();
        REQUIRE (proc.currentPresetId() == ids[i]);
        REQUIRE (proc.currentPresetName() == names[i]);
        REQUIRE (sameSound (proc.currentState(), sounds[(size_t) i]));
    }
    REQUIRE (forward->isEnabled());
    proc.setShellSetting ("chainRecipe", "Original recipe");
    REQUIRE (proc.shaperBox().setPresetBlob (sounds[1]));
    REQUIRE (proc.isEdited());
    chain->onClick();
    for (int i = 0; i < 150 && ! chain->isEnabled(); ++i) settle();
    auto* undo = button ("Undo");
    REQUIRE (undo != nullptr);
    REQUIRE (undo->isVisible());
    undo->onClick();
    settle();
    REQUIRE (proc.currentPresetId() == ids[0]);
    REQUIRE (proc.getShellSetting ("chainRecipe").toString() == "Original recipe");
    REQUIRE (forward->isEnabled());
    REQUIRE (proc.isEdited());
    // Changing a bank while a chain is building doesn't lose the chain.
    ui::SectionView* bankChips = nullptr;
    std::function<void (juce::Component&)> findChips = [&] (juce::Component& c)
    {
        if (auto* v = dynamic_cast<ui::SectionView*> (&c); v != nullptr && v->onPresetDrop) bankChips = v;
        for (auto* child : c.getChildren()) findChips (*child);
    };
    findChips (panel);
    REQUIRE (bankChips != nullptr);
    const auto beforeDrop = proc.currentPresetId();
    ui::PresetList* rows = nullptr;
    std::function<void (juce::Component&)> findRows = [&] (juce::Component& c)
    {
        if (auto* l = dynamic_cast<ui::PresetList*> (&c)) rows = l;
        for (auto* child : c.getChildren()) findRows (*child);
    };
    findRows (panel);
    REQUIRE (rows != nullptr);
    chain->onClick();
    bankChips->onPresetDrop (rows->entry (0)->id, 0);
    for (int i = 0; i < 150 && ! chain->isEnabled(); ++i) settle();
    REQUIRE (chain->isEnabled());
    REQUIRE (proc.currentPresetId() != beforeDrop);
    REQUIRE (proc.currentPresetId().startsWith ("chain:"));
    chain->onClick();
    panel.step (1);
    auto chosen = proc.currentPresetId();
    for (int i = 0; i < 150 && ! chain->isEnabled(); ++i) settle();
    REQUIRE (chain->isEnabled());
    REQUIRE (proc.currentPresetId() == chosen);
    proc.onPresetChanged = nullptr;
}

TEST_CASE ("Pinned sections stay put while the list scrolls, and the setting applies at once")
{
    juce::ScopedJuceInitialiser_GUI gui;
    testutil::TempDir temp;
    for (int b = 0; b < 30; ++b)   // enough banks to need more height than the drawer has
    {
        const auto bank = temp.dir.getChildFile ("Banks/A long bank name " + juce::String (b));
        REQUIRE (bank.createDirectory().wasOk());
        juce::String json ("{\"imported\":\"2025-01-01T12:00:00Z\",\"presets\":[");
        for (int i = 0; i < 20; ++i)
            json << (i ? "," : "") << "{\"id\":\"" << b << "-" << i << "\",\"name\":\"Sound\",\"file\":\"sound.sbstate\"}";
        REQUIRE (bank.getChildFile ("bank.json").replaceWithText (json + "]}"));
    }
    PluginProcessor::Options options;
    options.loader = [] (host::HostedShaperBox&, juce::String& e) { e = "not needed"; return false; };
    options.dataDir = temp.dir;
    options.formatName = "au";
    PluginProcessor proc (options);
    ui::BrowserPanel panel (proc, temp.dir, false);
    panel.setSize (300, 540);
    panel.setVisible (true);

    std::function<void (juce::Component&, std::function<void (juce::Component&)>)> each =
        [&each] (juce::Component& c, std::function<void (juce::Component&)> visit)
    {
        visit (c);
        for (auto* child : c.getChildren()) each (*child, visit);
    };
    ui::PresetList* list = nullptr;
    ui::SectionView *pin = nullptr, *quick = nullptr;
    each (panel, [&] (juce::Component& c)
    {
        if (auto* l = dynamic_cast<ui::PresetList*> (&c)) list = l;
        if (auto* s = dynamic_cast<ui::SectionView*> (&c); s != nullptr && s->getName() == "Banks and categories") pin = s;
    });
    REQUIRE ((list && pin));
    for (int i = 0; i < 200 && list->numRows() == 0; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (25);
    REQUIRE (list->numRows() == 600);
    quick = dynamic_cast<ui::SectionView*> (panel.getComponentAt (35, 72));
    REQUIRE (quick != nullptr);
    auto top = [&] (juce::Component& c) { return panel.getLocalPoint (&c, juce::Point<int>()).y; };
    auto* view = list->findParentComponentOfClass<juce::Viewport>();
    const int start = top (*quick);
    REQUIRE (start < 100);

    view->setViewPosition (0, 200);
    REQUIRE (top (*quick) == start - 200);   // the default: everything scrolls

    panel.showSettings (true);
    pin->onClick (1);
    panel.showSettings (false);
    REQUIRE (ShellSettings (temp.dir.getChildFile ("settings.json")).sectionsPinned());
    view->setViewPosition (0, 0);
    REQUIRE (view->getHeight() >= 4 * ui::PresetList::kRowHeight);   // presets still have room
    const int firstRow = top (*list);
    view->setViewPosition (0, 200);
    REQUIRE (top (*quick) == start);
    REQUIRE (top (*list) == firstRow - 200);

    panel.showSettings (true);
    REQUIRE_FALSE (quick->findParentComponentOfClass<juce::Viewport>()->isVisible());
    pin->onClick (0);
    panel.showSettings (false);
    view->setViewPosition (0, 0);
    REQUIRE (top (*quick) == start);
    view->setViewPosition (0, 200);
    REQUIRE (top (*quick) == start - 200);
}

#include "plugin/RandomChain.h"

TEST_CASE ("random chains skip modules that are switched off", "[shaperbox]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    testutil::TempDir temp;
    juce::MemoryBlock fixture;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (fixture));
    Catalog catalog;
    std::vector<int> all;
    auto addPreset = [&] (const juce::String& name, const juce::StringArray& on, const juce::StringArray& off)
    {
        auto listed = on;
        listed.addArray (off);
        CatalogEntry e;
        e.name = name;
        e.origin = "Test";
        e.modules = listed;
        e.file = temp.dir.getChildFile (name + ".sbstate");
        const auto state = withModules (fixture, on, off);
        REQUIRE (e.file.replaceWithData (state.getData(), state.getSize()));
        all.push_back ((int) catalog.entries.size());
        catalog.entries.push_back (e);
    };
    addPreset ("Good", { "volume", "crush" }, {});
    addPreset ("Off", {}, { "volume", "crush", "pan", "width", "drive" });

    ChainWorkshop workshop;
    juce::Random rng (11);
    for (int i = 0; i < 25; ++i)
    {
        const auto chain = workshop.build (catalog, all, host::PluginFormat::AU, {}, Wildness::Chaotic, rng);
        auto modules = chainOrder (chain.state);   // empty if no chain could be built
        modules.sort (false);
        REQUIRE (modules.joinIntoString (",") == "crush,volume");
        REQUIRE (chain.recipe.size() == 2);
        for (const auto& line : chain.recipe) REQUIRE (line.endsWith ("Good"));
    }
    // Nothing usable: no chain, rather than one with dead modules.
    REQUIRE (workshop.build (catalog, { 1 }, host::PluginFormat::AU, {}, Wildness::Chaotic, rng).state.isEmpty());
}

TEST_CASE ("ShaperBox's delay is reported to the host, and bypassed audio is delayed to match", "[shaperbox]")
{
    juce::MemoryBlock state;
    REQUIRE (testutil::fixtures().getChildFile ("state.dat").loadFileAsData (state));
    for (auto format : { host::PluginFormat::VST3, host::PluginFormat::AU })
    {
        testutil::TempDir t;
        auto options = realLoader (t.dir);
        options.loader = [format] (host::HostedShaperBox& sb, juce::String& error) { return sb.load (format, 44100.0, 512, error); };
        PluginProcessor p (options);
        REQUIRE (p.loadError().isEmpty());
        p.prepareToPlay (44100.0, 512);
        REQUIRE (p.loadPreset (state, "x", "x"));
        juce::AudioBuffer<float> buffer (4, 512);
        juce::MidiBuffer midi;
        for (int i = 0; i < 10; ++i)
        {
            buffer.clear();
            p.processBlock (buffer, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        }
        const int latency = p.shaperBox().instance()->getLatencySamples();
        INFO ("latency " << latency);
        REQUIRE (latency > 0);
        REQUIRE (p.getLatencySamples() == latency);

        buffer.clear();
        buffer.setSample (0, 0, 1.0f);
        buffer.setSample (1, 3, 0.5f);
        p.processBlockBypassed (buffer, midi);
        REQUIRE (buffer.getSample (0, latency) == 1.0f);
        REQUIRE (buffer.getSample (1, latency + 3) == 0.5f);
        REQUIRE (buffer.getSample (0, 0) == 0.0f);

        p.setNonRealtime (true);
        REQUIRE (p.shaperBox().instance()->isNonRealtime());
        p.setNonRealtime (false);
        REQUIRE_FALSE (p.shaperBox().instance()->isNonRealtime());
    }
}

TEST_CASE ("changing a bank keeps the search and the place in the list")
{
    juce::ScopedJuceInitialiser_GUI gui;
    testutil::TempDir temp;
    const auto bank = temp.dir.getChildFile ("Banks/One");
    REQUIRE (bank.createDirectory().wasOk());
    REQUIRE (bank.getChildFile ("sound.sbstate").replaceWithText ("sound"));
    juce::String json ("{\"imported\":\"2025-01-01T12:00:00Z\",\"presets\":[");
    for (int i = 0; i < 60; ++i)
        json << (i ? "," : "") << "{\"id\":\"" << i << "\",\"name\":\"Sound " << i << "\",\"file\":\"sound.sbstate\"}";
    REQUIRE (bank.getChildFile ("bank.json").replaceWithText (json + "]}"));
    PluginProcessor proc (failingLoader (temp.dir));
    proc.setShellSetting ("lastSection", "bank:One");
    ui::BrowserPanel panel (proc, temp.dir, false);
    panel.setSize (300, 540);
    panel.setVisible (true);

    ui::PresetList* list = nullptr;
    juce::TextEditor* search = nullptr;
    std::function<void (juce::Component&)> visit = [&] (juce::Component& c)
    {
        if (auto* l = dynamic_cast<ui::PresetList*> (&c)) list = l;
        if (auto* e = dynamic_cast<juce::TextEditor*> (&c)) search = e;
        for (auto* child : c.getChildren()) visit (*child);
    };
    visit (panel);
    REQUIRE ((list && search));
    auto wait = [&] (auto done) { for (int i = 0; i < 200 && ! done(); ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (10); };
    wait ([&] { return list->numRows() == 60; });
    REQUIRE (list->numRows() == 60);

    auto* view = list->findParentComponentOfClass<juce::Viewport>();
    view->setViewPosition (0, 700);
    const auto place = view->getViewPositionY();
    REQUIRE (place > 0);
    list->onDrop (list->entry (40)->id, 39);   // move one preset up a row
    wait ([&] { return list->entry (39)->name == "Sound 40"; });
    REQUIRE (list->entry (39)->name == "Sound 40");
    REQUIRE (view->getViewPositionY() == place);

    search->setText ("Sound 1", juce::sendNotificationSync);
    wait ([&] { return list->numRows() == 11; });
    REQUIRE (list->numRows() == 11);
    search->setText ("Sound", juce::sendNotificationSync);
    wait ([&] { return list->numRows() == 60; });
    ui::SectionView* banks = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    {
        if (auto* v = dynamic_cast<ui::SectionView*> (&c); v != nullptr && v->onPresetDrop) banks = v;
        for (auto* child : c.getChildren()) find (*child);
    };
    find (panel);
    REQUIRE (banks != nullptr);
    banks->onPresetDrop (list->entry (5)->id, 0);   // drag a result onto the bank
    wait ([&] { return list->numRows() != 60; });
    REQUIRE (list->numRows() == 61);
    REQUIRE (search->getText() == "Sound");
}
