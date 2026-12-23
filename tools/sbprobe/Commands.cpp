#include "core/ChainPlan.h"
#include "plugin/RandomChain.h"
#include "core/StateInfo.h"
#include "Commands.h"
#include "Probe.h"
#include "host/StateWrap.h"
#include "plugin/PluginProcessor.h"
#include "ui/BrowserPanel.h"
#include "ui/ImportDialog.h"
#include "plugin/PluginEditor.h"
#include "ui/Drawer.h"
#include "host/NativeOverlay.h"
#include "core/ShaperShellState.h"
#include "core/StateExtract.h"
#include <CoreFoundation/CoreFoundation.h>

static juce::File fileArg (const juce::String& p)
{
    return juce::File::getCurrentWorkingDirectory().getChildFile (p);
}

namespace sbprobe
{
bool findShaperBox (Format f, juce::PluginDescription& out)
{
    juce::OwnedArray<juce::PluginDescription> found;
    if (f == Format::AU)
    {
        juce::AudioUnitPluginFormat au;
        for (auto& id : au.searchPathsForPlugins ({}, false, false))
        {
            juce::OwnedArray<juce::PluginDescription> one;
            if (id.containsIgnoreCase ("Cabl"))
                au.findAllTypesForFile (one, id);
            for (auto* d : one)
                if (d->name.containsIgnoreCase (kAuName) && d->manufacturerName.containsIgnoreCase ("Cableguys"))
                    found.add (new juce::PluginDescription (*d));
        }
    }
    else
    {
        juce::VST3PluginFormat vst3;
        vst3.findAllTypesForFile (found, kVst3Path);
    }
    if (found.isEmpty()) return false;
    out = *found[0];
    return true;
}

static int list()
{
    int n = 0;
    for (auto f : { Format::AU, Format::VST3 })
    {
        juce::PluginDescription d;
        if (findShaperBox (f, d))
        {
            std::cout << d.pluginFormatName << "\t" << d.manufacturerName << ": " << d.name
                      << "\t" << d.version << "\t" << d.fileOrIdentifier << "\n";
            ++n;
        }
    }
    return n == 2 ? 0 : 1;
}

static bool parseFormat (const juce::String& s, Format& f)
{
    if (s == "au") { f = Format::AU; return true; }
    if (s == "vst3") { f = Format::VST3; return true; }
    std::cerr << "format must be au or vst3\n";
    return false;
}

static void dumpHead (const char* label, const juce::MemoryBlock& m)
{
    std::cout << label << " size " << m.getSize() << " #zip# at " << zipOffset (m) << " head ";
    auto* p = static_cast<const unsigned char*> (m.getData());
    for (size_t i = 0; i < juce::jmin<size_t> (16, m.getSize()); ++i)
        std::cout << juce::String::toHexString ((int) p[i]).paddedLeft ('0', 2) << ' ';
    std::cout << "\n";
}

// sbprobe getstate <au|vst3> <out>
static int getState (const juce::StringArray& a)
{
    Format f; if (a.size() < 2 || ! parseFormat (a[0], f)) return 2;
    juce::String err; auto sb = loadShaperBox (f, err);
    if (sb == nullptr) { std::cerr << "load failed: " << err << "\n"; return 1; }
    juce::MemoryBlock m; sb->getStateInformation (m);
    fileArg (a[1]).replaceWithData (m.getData(), m.getSize());
    dumpHead ("state", m);
    // Volatile properties: differ between two reads with no change in between.
    juce::MemoryBlock m2; sb->getStateInformation (m2);
    auto d = firstDifference (decodeState (m), decodeState (m2), {});
    std::cout << "two reads differ at: " << (d.isEmpty() ? juce::String ("(none)") : d) << "\n";
    return 0;
}

// sbprobe roundtrip <au|vst3> <blobfile>
static int roundTrip (const juce::StringArray& a)
{
    Format f; if (a.size() < 2 || ! parseFormat (a[0], f)) return 2;
    juce::MemoryBlock blob; fileArg (a[1]).loadFileAsData (blob);
    juce::String err; auto sb = loadShaperBox (f, err);
    if (sb == nullptr) { std::cerr << "load failed: " << err << "\n"; return 1; }
    auto hf = f == Format::AU ? shapershell::host::PluginFormat::AU : shapershell::host::PluginFormat::VST3;
    juce::MemoryBlock current; sb->getStateInformation (current);
    auto toSet = shapershell::host::wrapForShaperBox (blob, hf, current);
    if (toSet.isEmpty()) { std::cout << "WRAP FAILED\n"; return 1; }
    sb->setStateInformation (toSet.getData(), (int) toSet.getSize());
    juce::MemoryBlock back; sb->getStateInformation (back);
    auto src = decodeState (blob), got = decodeState (shapershell::host::unwrapFromShaperBox (back, hf));
    if (auto save = juce::SystemStats::getEnvironmentVariable ("SBPROBE_SAVE", {}); save.isNotEmpty())
    {
        auto raw = shapershell::host::unwrapFromShaperBox (back, hf);
        fileArg (save).replaceWithData (raw.getData(), raw.getSize());
    }
    if (! src.isValid() || ! got.isValid()) { std::cout << "DECODE FAILED\n"; return 1; }
    auto ignore = juce::StringArray { "timestamp" };
    if (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE", {}).isNotEmpty())
        ignore.addTokens (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE", {}), ",", {});
    juce::String d;
    if (juce::SystemStats::getEnvironmentVariable ("SBPROBE_SUBSET", {}).isNotEmpty())
    {
        juce::StringArray ignoreTypes { "PluginStateMetaData" };
        ignoreTypes.addTokens (juce::SystemStats::getEnvironmentVariable ("SBPROBE_IGNORE_TYPES", {}), ",", {});
        ignoreTypes.removeEmptyStrings();
        d = firstMissing (src, got, ignore, ignoreTypes);
    }
    else
        d = firstDifference (src, got, ignore);
    std::cout << (d.isEmpty() ? juce::String ("IDENTICAL") : "DIFFERENT at " + d) << "\n";
    return d.isEmpty() ? 0 : 1;
}

// Compare a preset with the state ShaperBox returns after loading it.
static int stateDiff (const juce::StringArray& args)
{
    if (args.size() != 1) return 2;
    const auto file = fileArg (args[0]);
    auto preset = shapershell::extractState (file);
    if (! preset) return 1;
    shapershell::host::HostedShaperBox box;
    juce::String error;
    if (! box.load (shapershell::host::PluginFormat::VST3, 44100, 512, error)
        || ! box.setPresetBlob (*preset))
    {
        std::cerr << "Couldn't load the preset: " << error << "\n";
        return 1;
    }
    const auto before = decodeState (*preset);
    const auto after = decodeState (shapershell::host::unwrapFromShaperBox (box.getState(), box.format()));
    if (! before.isValid() || ! after.isValid()) return 1;

    std::function<void (juce::ValueTree, juce::ValueTree, juce::String)> report;
    report = [&] (juce::ValueTree a, juce::ValueTree b, juce::String path)
    {
        if (a.getType() != b.getType())
            std::cout << path << ": " << a.getType().toString() << " -> " << b.getType().toString() << "\n";
        juce::StringArray properties;
        for (const auto& node : { a, b })
            for (int i = 0; i < node.getNumProperties(); ++i)
                properties.addIfNotAlreadyThere (node.getPropertyName (i).toString());
        for (const auto& name : properties)
        {
            const juce::Identifier key (name);
            if (a.getProperty (key) != b.getProperty (key) || a.hasProperty (key) != b.hasProperty (key))
                std::cout << path << "/" << name << "\n";
        }
        for (int i = 0; i < juce::jmax (a.getNumChildren(), b.getNumChildren()); ++i)
        {
            auto oldChild = a.getChild (i), newChild = b.getChild (i);
            auto child = oldChild.isValid() ? oldChild : newChild;
            auto childPath = path + "/" + child.getType().toString() + "[" + juce::String (i) + "]";
            if (! oldChild.isValid() || ! newChild.isValid())
                std::cout << childPath << (oldChild.isValid() ? " removed" : " added") << "\n";
            else report (oldChild, newChild, childPath);
        }
    };
    if (before.isEquivalentTo (after)) std::cout << "IDENTICAL\n";
    else report (before, after, before.getType().toString());
    return 0;
}

namespace
{
    // Steady 120 BPM, 4/4, playing from bar 1.
    struct FixedPlayHead : juce::AudioPlayHead
    {
        double sampleRate = 44100.0;
        juce::int64 samplePos = 0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i;
            i.setBpm (120.0);
            i.setTimeSignature (TimeSignature { 4, 4 });
            i.setTimeInSamples (samplePos);
            i.setTimeInSeconds ((double) samplePos / sampleRate);
            i.setPpqPosition ((double) samplePos / sampleRate * 2.0);
            i.setPpqPositionOfLastBarStart (std::floor ((double) samplePos / sampleRate * 2.0 / 4.0) * 4.0);
            i.setIsPlaying (true);
            return i;
        }
    };

    std::unique_ptr<juce::AudioPluginInstance> loadShaperShell (Format f, juce::String& error)
    {
        juce::OwnedArray<juce::PluginDescription> found;
        std::unique_ptr<juce::AudioPluginFormat> fmt;
        juce::String id;
        if (f == Format::AU) { fmt = std::make_unique<juce::AudioUnitPluginFormat>(); id = "AudioUnit:Effects/aumf,SpSh,Seto"; }
        else { fmt = std::make_unique<juce::VST3PluginFormat>();
               id = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins/VST3/Unbox.vst3").getFullPathName(); }
        fmt->findAllTypesForFile (found, id);
        if (found.isEmpty()) { error = "Unbox not found at " + id; return {}; }
        juce::AudioPluginFormatManager fm;
        fm.addFormat (std::move (fmt));
        auto inst = fm.createPluginInstance (*found[0], 44100.0, 512, error);
        if (inst != nullptr) { inst->enableAllBuses(); inst->prepareToPlay (44100.0, 512); }
        return inst;
    }

    // Renders `seconds` of seeded noise (main input) plus an optional click track on the
    // sidechain and optional MIDI note-ons every beat. Returns the output (2 channels).
    juce::AudioBuffer<float> render (juce::AudioProcessor& p, double seconds, bool sidechainClicks, bool midiBeats)
    {
        const int block = 512, total = (int) (seconds * 44100.0);
        juce::AudioBuffer<float> out (2, total);
        FixedPlayHead ph;
        p.setPlayHead (&ph);
        juce::Random rng (1234);
        const int chans = juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
        juce::AudioBuffer<float> buf (chans, block);
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            buf.setSize (chans, n, false, false, true);
            buf.clear();
            for (int i = 0; i < n; ++i)
            {
                buf.setSample (0, i, rng.nextFloat() * 0.5f - 0.25f);
                buf.setSample (1, i, rng.nextFloat() * 0.5f - 0.25f);
                if (sidechainClicks && chans >= 4 && (pos + i) % 22050 < 64)
                    { buf.setSample (2, i, 0.9f); buf.setSample (3, i, 0.9f); }
            }
            juce::MidiBuffer midi;
            if (midiBeats)
                for (int i = 0; i < n; ++i)
                    if ((pos + i) % 22050 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), i);
            ph.samplePos = pos;
            p.processBlock (buf, midi);
            for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, buf, ch, 0, n);
        }
        p.setPlayHead (nullptr);
        return out;
    }
}

// sbprobe nulltest <au|vst3> <blobfile> <seconds> [sidechain] [midi] [nonoise] [self|viapreset]
//   viapreset: ShaperShell's processor, built in, loads the preset with loadPreset()
static int nullTest (const juce::StringArray& a)
{
    Format f; if (a.size() < 3 || ! parseFormat (a[0], f)) return 2;
    juce::MemoryBlock blob; fileArg (a[1]).loadFileAsData (blob);
    const double seconds = a[2].getDoubleValue();
    const bool sc = a.contains ("sidechain"), midi = a.contains ("midi");
    if (a.contains ("nonoise"))
    {
        // Switch the (random) Noise module off, re-encode the preset.
        auto tree = decodeState (blob);
        for (auto child : tree)
            if (child.getType().toString() == "NoiseState")
                for (auto prop : child)
                    if (prop.getProperty ("id").toString() == "on") prop.setProperty ("value", false, nullptr);
        juce::MemoryOutputStream raw;
        tree.writeToStream (raw);
        juce::MemoryOutputStream out;
        out.write ("#zip#", 6);   // includes the NUL
        {
            juce::GZIPCompressorOutputStream z (out, 9);   // default window bits = zlib format
            z.write (raw.getData(), raw.getDataSize());
        }
        blob = out.getMemoryBlock();
    }
    auto hf = f == Format::AU ? shapershell::host::PluginFormat::AU : shapershell::host::PluginFormat::VST3;

    juce::String err;
    auto direct = loadShaperBox (f, err);
    if (direct == nullptr) { std::cerr << "ShaperBox: " << err << "\n"; return 1; }
    direct->enableAllBuses(); direct->prepareToPlay (44100.0, 512);
    const bool selfTest = a.contains ("self"), viaPreset = a.contains ("viapreset");

    juce::MemoryBlock cur; direct->getStateInformation (cur);
    auto w = shapershell::host::wrapForShaperBox (blob, hf, cur);
    direct->setStateInformation (w.getData(), (int) w.getSize());

    std::unique_ptr<juce::AudioPluginInstance> shell;
    std::unique_ptr<shapershell::PluginProcessor> builtIn;
    juce::TemporaryFile scratchDir;
    if (viaPreset)
    {
        shapershell::PluginProcessor::Options o;
        o.loader = [hf] (shapershell::host::HostedShaperBox& h, juce::String& e) { return h.load (hf, 44100.0, 512, e); };
        o.formatName = f == Format::AU ? "au" : "vst3";
        o.dataDir = scratchDir.getFile();
        builtIn = std::make_unique<shapershell::PluginProcessor> (o);
        if (builtIn->loadError().isNotEmpty()) { std::cerr << "ShaperShell: " << builtIn->loadError() << "\n"; return 1; }
        builtIn->enableAllBuses();
        builtIn->prepareToPlay (44100.0, 512);
        if (! builtIn->loadPreset (blob, "probe", "probe")) { std::cerr << "loadPreset failed\n"; return 1; }
        scratchDir.getFile().deleteRecursively();
    }
    else
    {
        shell = selfTest ? loadShaperBox (f, err) : loadShaperShell (f, err);
        if (selfTest && shell != nullptr) { shell->enableAllBuses(); shell->prepareToPlay (44100.0, 512); }
        if (shell == nullptr) { std::cerr << "ShaperShell: " << err << "\n"; return 1; }
        juce::MemoryBlock cur2; shell->getStateInformation (cur2);
        juce::MemoryBlock w2;
        if (selfTest)
            w2 = shapershell::host::wrapForShaperBox (blob, hf, cur2);
        else
        {
            // ShaperShell's state ("SPSH" + ShaperBox's host-side state + its own settings)
            // sits inside the host's wrapping; put the preset into the ShaperBox part.
            auto mine = shapershell::host::unwrapFromShaperBox (cur2, hf);
            juce::MemoryBlock sbState; juce::var shellBlock;
            shapershell::ShaperShellState::unpack (mine, sbState, shellBlock);
            auto packed = shapershell::ShaperShellState::pack (shapershell::host::wrapForShaperBox (blob, hf, sbState), shellBlock);
            w2 = shapershell::host::wrapForShaperBox (packed, hf, cur2);
        }
        shell->setStateInformation (w2.getData(), (int) w2.getSize());
    }
    juce::AudioProcessor& other = viaPreset ? static_cast<juce::AudioProcessor&> (*builtIn) : *shell;

    auto busInfo = [] (juce::AudioProcessor& p)
    {
        juce::String r;
        for (int i = 0; i < p.getBusCount (true); ++i)
            r << "in" << i << "=" << p.getBus (true, i)->getName() << ":" << p.getBus (true, i)->getNumberOfChannels()
              << (p.getBus (true, i)->isEnabled() ? "" : "(off)") << " ";
        return r + "totalIn=" + juce::String (p.getTotalNumInputChannels());
    };
    if (juce::SystemStats::getEnvironmentVariable ("SBPROBE_BUSES", {}).isNotEmpty())
        std::cout << "direct: " << busInfo (*direct) << " | other: " << busInfo (other) << "\n";
    auto A = render (*direct, seconds, sc, midi);
    auto B = render (other, seconds, sc, midi);
    float peak = 0, level = 0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < A.getNumSamples(); ++i)
        {
            peak = juce::jmax (peak, std::abs (A.getSample (ch, i) - B.getSample (ch, i)));
            level = juce::jmax (level, std::abs (A.getSample (ch, i)));
        }
    if (auto dump = juce::SystemStats::getEnvironmentVariable ("SBPROBE_DUMP", {}); dump.isNotEmpty())
    {
        auto w = [&] (const juce::AudioBuffer<float>& b, const juce::String& name)
        {
            juce::MemoryBlock m;
            for (int ch = 0; ch < 2; ++ch) m.append (b.getReadPointer (ch), sizeof (float) * (size_t) b.getNumSamples());
            fileArg (dump + name).replaceWithData (m.getData(), m.getSize());
        };
        w (A, "-direct.f32"); w (B, "-other.f32");
    }
    float passPeak = 0, levelB = 0;
    {
        juce::Random rng (1234);
        for (int i = 0; i < B.getNumSamples(); ++i)
        {
            auto l = rng.nextFloat() * 0.5f - 0.25f; auto r = rng.nextFloat() * 0.5f - 0.25f;
            passPeak = juce::jmax (passPeak, std::abs (B.getSample (0, i) - l), std::abs (B.getSample (1, i) - r));
            levelB = juce::jmax (levelB, std::abs (B.getSample (0, i)));
        }
    }
    std::cout << "[B peak " << levelB << ", B vs dry input " << passPeak << "] ";
    std::cout << "output peak " << level << "  peak diff " << peak << (peak <= 1e-6f ? "  PASS" : "  FAIL") << "\n";
    return peak <= 1e-6f ? 0 : 1;
}

// sbprobe makepresets <blobfile> <outdir>: ShaperBox writes the blob as .vstpreset and .aupreset
static int makePresets (const juce::StringArray& a)
{
    if (a.size() < 2) return 2;
    juce::MemoryBlock blob; fileArg (a[0]).loadFileAsData (blob);
    auto outDir = fileArg (a[1]);
    outDir.createDirectory();
    juce::String err;

    auto vst3 = loadShaperBox (Format::VST3, err);
    if (vst3 == nullptr) { std::cerr << err << "\n"; return 1; }
    juce::MemoryBlock cur; vst3->getStateInformation (cur);
    auto w = shapershell::host::wrapForShaperBox (blob, shapershell::host::PluginFormat::VST3, cur);
    vst3->setStateInformation (w.getData(), (int) w.getSize());
    auto* client = vst3->getVST3Client();
    if (client == nullptr) { std::cerr << "no VST3 client\n"; return 1; }
    auto preset = client->getPreset();
    outDir.getChildFile ("sample.vstpreset").replaceWithData (preset.getData(), preset.getSize());

    auto au = loadShaperBox (Format::AU, err);
    if (au == nullptr) { std::cerr << err << "\n"; return 1; }
    au->getStateInformation (cur);
    w = shapershell::host::wrapForShaperBox (blob, shapershell::host::PluginFormat::AU, cur);
    au->setStateInformation (w.getData(), (int) w.getSize());
    juce::MemoryBlock classInfo; au->getStateInformation (classInfo);
    // An .aupreset is the AU ClassInfo dictionary saved as an XML property list.
    auto data = CFDataCreate (nullptr, (const UInt8*) classInfo.getData(), (CFIndex) classInfo.getSize());
    auto plist = CFPropertyListCreateWithData (nullptr, data, kCFPropertyListImmutable, nullptr, nullptr);
    auto xml = plist != nullptr ? CFPropertyListCreateData (nullptr, plist, kCFPropertyListXMLFormat_v1_0, 0, nullptr) : nullptr;
    if (xml != nullptr)
        outDir.getChildFile ("sample.aupreset").replaceWithData (CFDataGetBytePtr (xml), (size_t) CFDataGetLength (xml));
    if (xml) CFRelease (xml);
    if (plist) CFRelease (plist);
    CFRelease (data);
    std::cout << "vstpreset " << preset.getSize() << " bytes, aupreset " << (xml != nullptr ? "written" : "FAILED") << "\n";
    return xml != nullptr && preset.getSize() > 0 ? 0 : 1;
}

static int saveSnapshot (juce::Component& shot, const juce::String& path)
{
    const float scale = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_SCALE", "2").getFloatValue();
    if (! (scale > 0 && scale <= 4)) return 2;
    auto img = shot.createComponentSnapshot (shot.getLocalBounds(), true, scale);
    juce::FileOutputStream out (fileArg (path));
    out.setPosition (0); out.truncate();
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, out) ? 0 : 1;
}

// Drive JUCE handlers without moving the desktop pointer, loading sounds or committing drops.
static int saveBrowserStates (shapershell::ui::BrowserPanel& panel, const juce::String& path)
{
    using namespace shapershell::ui;
    if (saveSnapshot (panel, path) != 0) return 1;
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_STATES", {}) != "1") return 0;
    auto* chips = dynamic_cast<SectionView*> (panel.getComponentAt (35, 72));
    if (chips == nullptr) return 2;
    auto snap = [&] (const juce::String& suffix)
    {
        return saveSnapshot (panel, fileArg (path).getSiblingFile (fileArg (path).getFileNameWithoutExtension()
                             + "-" + suffix + ".png").getFullPathName()) == 0;
    };
    auto event = [] (juce::Component& c, int x, int y)
    {
        juce::Point<float> pt ((float) x, (float) y);
        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pt,
                                 juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0,
                                 &c, &c, {}, pt, {}, 1, false);
    };
    auto* refresh = dynamic_cast<IconButton*> (panel.getComponentAt (panel.getWidth() - 95, 25));
    if (refresh == nullptr) return 2;
    refresh->setState (juce::Button::buttonOver);
    if (! snap ("tool-hover")) return 1;
    refresh->setState (juce::Button::buttonDown);
    if (! snap ("tool-down")) return 1;
    refresh->setState (juce::Button::buttonNormal);
    refresh->setEnabled (false);
    if (! snap ("tool-disabled")) return 1;
    refresh->setEnabled (true);
    const auto chip = event (*chips, 24, 15);
    chips->mouseMove (chip);
    if (! snap ("hover")) return 1;
    chips->mouseDown (chip);
    if (! snap ("pressed")) return 1;
    chips->mouseUp (event (*chips, -1, -1));
    panel.fileDragEnter ({}, 0, 0);
    if (! snap ("folder")) return 1;
    panel.fileDragExit ({});

    auto* list = dynamic_cast<PresetList*> (panel.getComponentAt (52, panel.getHeight() - 90));
    if (list == nullptr || list->numRows() < 3) return 2;
    const auto row = event (*list, 30, PresetList::kRowHeight / 2);
    list->mouseMove (row);
    if (! snap ("row")) return 1;
    list->mouseDown (row);
    if (! snap ("down")) return 1;
    list->mouseUp (event (*list, -1, 0));
    const auto current = list->currentId;
    list->currentId = [id = list->entry (0)->id] { return id; };
    const auto heart = event (*list, 15, PresetList::kRowHeight + 12);
    list->mouseMove (heart);
    if (! snap ("heart")) return 1;
    list->mouseExit (heart);
    list->currentId = current;
    if (list->canDrop)
    {
        auto* banks = dynamic_cast<SectionView*> (panel.getComponentAt (35, 130));
        if (banks == nullptr) return 2;
        juce::DragAndDropTarget::SourceDetails overBank ("preset:" + list->entry (0)->id, list, { 25, 38 });
        banks->itemDragMove (overBank);
        if (! snap ("bank-drop")) return 1;
        banks->itemDragExit (overBank);
        juce::DragAndDropTarget::SourceDetails drag ("preset:" + list->entry (0)->id, list, { 25, 2 * PresetList::kRowHeight });
        list->itemDragMove (drag);
        if (! snap ("insert")) return 1;
        list->itemDragExit (drag);
    }
    if (! snap ("restored")) return 1;
    auto* view = list->findParentComponentOfClass<juce::Viewport>();
    if (view == nullptr || chips->findParentComponentOfClass<juce::Viewport>() != view) return 2;
    const auto start = view->getViewPosition();
    view->setViewPosition (0, list->getY() + 6 * PresetList::kRowHeight);
    if (! snap ("scroll")) return 1;
    view->setViewPosition (start);
    return 0;
}

// Exercise JUCE's normal input routing without moving the desktop pointer.
static bool checkDrawerFocus (shapershell::ui::Drawer& drawer, const juce::String& path)
{
    auto& panel = drawer.panel();
    auto* peer = drawer.getPeer();
    auto* importButton = dynamic_cast<juce::TextButton*> (panel.getComponentAt (150, 112));
    if (peer == nullptr || importButton == nullptr || importButton->getButtonText() != "Import folder") return false;
    auto snap = [&] (const juce::String& suffix)
    {
        const auto file = fileArg (path);
        return saveSnapshot (drawer, file.getSiblingFile (file.getFileNameWithoutExtension() + suffix + ".png").getFullPathName()) == 0;
    };
    const auto clickChip = [&] (juce::Point<float> position)
    {
        const auto pt = drawer.getLocalPoint (&panel, position);
        for (auto flags : { 0, (int) juce::ModifierKeys::leftButtonModifier, 0 })
            peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, pt,
                                    juce::ModifierKeys (flags), 0, 0, juce::Time::currentTimeMillis());
    };
    const auto tab = [&] (bool reverse)
    {
        peer->handleKeyPress (juce::KeyPress (juce::KeyPress::tabKey,
                              juce::ModifierKeys (reverse ? (int) juce::ModifierKeys::shiftModifier : 0), 0));
    };
    const auto& theme = dynamic_cast<const shapershell::ui::ShellLookAndFeel&> (panel.getLookAndFeel());
    peer->grabFocus();
    clickChip ({ 36, 137 });
    if (! snap ("-mouse") || ! panel.hasKeyboardFocus (false)) return false;
    for (int i = 0; i < 24 && ! importButton->hasKeyboardFocus (false); ++i) tab (false);
    if (! snap ("-tab") || ! theme.showsFocus (*importButton)) return false;
    tab (false);
    if (importButton->hasKeyboardFocus (false)) return false;
    tab (true);
    if (! theme.showsFocus (*importButton)) return false;
    clickChip ({ 98, 165 });
    return snap ("-mouse-again") && panel.hasKeyboardFocus (false) && ! theme.showsFocus (*importButton);
}

// Exercise the real modal helpers with inert callbacks, never changing the library.
static bool checkDialogs (shapershell::ui::Drawer& drawer, const juce::String& path)
{
    using namespace shapershell::ui;
    auto& parent = drawer.panel();
    const auto file = fileArg (path);
    auto capture = [&] (const juce::String& suffix, int key)
    {
        auto* loop = juce::MessageManager::getInstance();
        loop->runDispatchLoopUntil (100);
        auto* dialog = dynamic_cast<juce::AlertWindow*> (juce::Component::getCurrentlyModalComponent());
        if (dialog == nullptr) return false;
        auto output = file.getSiblingFile (file.getFileNameWithoutExtension() + "-" + suffix + ".png");
        const auto ok = saveSnapshot (*dialog, output.getFullPathName()) == 0;
        if (suffix == "new")
        {
            dialog->getPeer()->handleKeyPress (juce::KeyPress (juce::KeyPress::tabKey));
            auto* cancel = dialog->getButton ("Cancel");
            if (cancel == nullptr || ! cancel->hasKeyboardFocus (false)) return false;
            if (saveSnapshot (*dialog, output.getSiblingFile (file.getFileNameWithoutExtension() + "-tab.png").getFullPathName()) != 0) return false;
        }
        if (suffix == "report")
        {
            juce::Viewport* view = nullptr;
            for (auto* child : dialog->getChildren())
                if (auto* v = dynamic_cast<juce::Viewport*> (child)) view = v;
            if (view == nullptr || ! view->isVerticalScrollBarShown()) return false;
            view->setViewPosition (0, view->getViewedComponent()->getHeight());
            if (saveSnapshot (*dialog, output.getSiblingFile (file.getFileNameWithoutExtension() + "-end.png").getFullPathName()) != 0) return false;
        }
        const bool used = dialog->getPeer()->handleKeyPress (juce::KeyPress (key));
        for (int i = 0; i < 20 && juce::Component::getCurrentlyModalComponent() != nullptr; ++i)
            loop->runDispatchLoopUntil (50);
        loop->runDispatchLoopUntil (100);
        std::cout << suffix << " handled " << used << " modal " << juce::Component::getNumCurrentlyModalComponents() << std::endl;
        return ok && juce::Component::getCurrentlyModalComponent() == nullptr;
    };

    juce::String result;
    auto record = [&] (juce::String value) { result = value; };
    askText (parent, "Rename bank", {}, "BIOSPHERE", "Rename", record);
    if (! capture ("rename", juce::KeyPress::returnKey) || result != "BIOSPHERE") return false;
    askText (parent, "New bank", "Name for the new bank", "My bank", "Create", record);
    if (! capture ("new", juce::KeyPress::escapeKey) || result != "BIOSPHERE") return false;
    askText (parent, "Import bank", "Name for the bank from \"Jasper - BIOSPHERE - SHAPERBOX BANK\":",
             "BIOSPHERE", "Import", {});
    if (! capture ("import", juce::KeyPress::escapeKey)) return false;
    askText (parent, "Save preset", "Preset name", "AZURE", "Save", record);
    if (! capture ("save", juce::KeyPress::returnKey) || result != "AZURE") return false;
    confirm (parent, "Move AZURE to the Trash?", "The saved preset goes to the macOS Trash.", "Move to Trash", {});
    if (! capture ("trash", juce::KeyPress::escapeKey)) return false;
    shapershell::ImportReport report;
    report.imported = 50;
    for (int i = 0; i < 12; ++i)
        report.notImported.add ("Field recordings/Atmosphere and texture take " + juce::String (i + 1) + ".wav");
    showMessage (parent, "Bank imported", importSummary ("BIOSPHERE", report));
    return capture ("report", juce::KeyPress::returnKey);
}

static bool snapshotChain (shapershell::ui::BrowserPanel& panel)
{
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_CHAIN", {}) != "1") return true;
    for (auto* child : panel.getChildren())
        if (auto* b = dynamic_cast<juce::Button*> (child); b && b->getName() == "Random chain")
        {
            auto wait = [&]
            {
                for (int i = 0; i < 1500 && ! b->isEnabled(); ++i)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
                return b->isEnabled();
            };
            if (! wait()) return false;
            const auto start = juce::Time::getMillisecondCounterHiRes();
            b->onClick();
            if (! wait()) return false;
            std::cout << "Chain request " << juce::Time::getMillisecondCounterHiRes() - start << " ms\n";
            return true;
        }
    return false;
}

// Capture only the probe's own window, including the native hosted editor.
static int captureEditor (shapershell::PluginEditor& editor, const juce::String& path, bool open)
{
    juce::DocumentWindow window ("ShaperShell preview", juce::Colours::black, 0);
    window.setUsingNativeTitleBar (true);
    window.setContentNonOwned (&editor, true);
    window.centreWithSize (window.getWidth(), window.getHeight());
    window.setVisible (true);
    const bool checkFocus = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_FOCUS", {}) == "1";
    if (checkFocus || juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_DIALOGS", {}) == "1")
    {
        // macOS peers reject pointer events if another window covers the test point.
        juce::Process::makeForegroundProcess();
        window.setAlwaysOnTop (true);
        window.toFront (true);
    }
    if (editor.getDrawer() == nullptr)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        const auto result = saveSnapshot (editor, path);
        window.clearContentComponent();
        return result;
    }
    auto& drawer = *editor.getDrawer();
    auto* loop = juce::MessageManager::getInstance();
    loop->runDispatchLoopUntil (5000);
    if (! snapshotChain (drawer.panel())) return 1;
    const auto size = editor.getLocalBounds();
    using Logic = shapershell::ui::DrawerLogic;
    const juce::Rectangle<int> expected (Logic::drawerX (drawer.side(), size.getWidth(), open ? 1.0f : 0.0f),
                                         0, Logic::kWidth + Logic::kHandle, size.getHeight());
    // Wait for the last animation frame even when the message thread is busy.
    for (int i = 0; i < 60 && drawer.getBounds() != expected; ++i)
    {
        drawer.setOpen (open);
        loop->runDispatchLoopUntil (40);
    }
    loop->runDispatchLoopUntil (100);
    const bool ready = drawer.getBounds() == expected && size == editor.getLocalBounds();
    if (ready && open && checkFocus)
    {
        if (! checkDrawerFocus (drawer, path)) return 1;
        drawer.setOpen (true); // Snapshot encoding can outlast the pointer-away delay.
        loop->runDispatchLoopUntil (60);
    }
    if (ready && open && juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_DIALOGS", {}) == "1")
    {
        if (! checkDialogs (drawer, path)) return 1;
        drawer.setOpen (true);
        loop->runDispatchLoopUntil (100);
    }
    if (ready && open && juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_TOOLTIPS", {}) == "1")
    {
        auto& panel = drawer.panel();
        juce::TooltipWindow* tip = nullptr;
        for (auto* child : panel.getChildren())
            if (auto* t = dynamic_cast<juce::TooltipWindow*> (child)) tip = t;
        if (tip == nullptr) return 2;
        const auto file = fileArg (path);
        const auto capture = [&] (juce::Point<int> point, const juce::String& text, const juce::String& suffix)
        {
            tip->displayTip (panel.localPointToGlobal (point), text);
            const auto out = file.getSiblingFile (file.getFileNameWithoutExtension() + "-" + suffix + ".png");
            return panel.getLocalBounds().contains (tip->getBounds()) && ! tip->getBounds().contains (point)
                && saveSnapshot (drawer, out.getFullPathName()) == 0;
        };
        auto* refresh = dynamic_cast<juce::TooltipClient*> (panel.getComponentAt (205, 25));
        if (refresh == nullptr
            || ! capture ({ 205, 25 }, refresh->getTooltip(), "refresh")
            || ! capture ({ 282, 412 }, "Preset actions", "actions")
            || ! capture ({ 35, 708 }, "Midnight Atmosphere - Extended Version [BIOSPHERE]", "long")
            || ! capture ({ 40, 408 }, juce::String::repeatedString ("BIOSPHERE", 12), "unbroken")) return 1;
        drawer.setOpen (true);
        tip->displayTip (panel.localPointToGlobal (juce::Point<int> (205, 25)), refresh->getTooltip());
        loop->runDispatchLoopUntil (50);
    }
    const auto menuKind = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_MENU", {});
    if (ready && open && menuKind.isNotEmpty())
    {
        auto& panel = drawer.panel();
        const auto bankPoint = panel.localPointToGlobal (juce::Point<int> (35, 130));
        if (menuKind == "preset" || menuKind == "copy")
        {
            auto* list = dynamic_cast<shapershell::ui::PresetList*> (panel.getComponentAt (52, panel.getHeight() - 90));
            if (list == nullptr || list->numRows() == 0 || ! list->onMenu) return 2;
            list->onMenu (0);
        }
        else if (menuKind == "save")
        {
            auto* save = dynamic_cast<juce::TextButton*> (panel.getComponentAt (245, panel.getHeight() - 18));
            if (save == nullptr || ! save->onClick || ! save->isEnabled()) return 2;
            save->onClick();
        }
        else
        {
            auto* banks = dynamic_cast<shapershell::ui::SectionView*> (panel.getComponentAt (35, 130));
            if (banks == nullptr || banks->getSelected() < 0 || ! banks->onMenu) return 2;
            banks->onMenu (banks->getSelected(), bankPoint);
        }
        auto* menu = juce::Component::getCurrentlyModalComponent();
        if (menu != nullptr && menuKind == "copy")
        {
            for (int i = 0; i < 3; ++i) menu->keyPressed (juce::KeyPress (juce::KeyPress::downKey));
            menu->keyPressed (juce::KeyPress (juce::KeyPress::rightKey));
            auto* child = juce::Component::getCurrentlyModalComponent();
            menu = child != menu ? child : nullptr;
        }
        if (menu != nullptr && menuKind == "bank")
        {
            std::cout << "Bank click " << bankPoint.toString() << " menu " << menu->getScreenBounds().toString() << std::endl;
            if (! menu->getScreenBounds().expanded (8).contains (bankPoint)) menu = nullptr;
        }
        const auto result = menu != nullptr ? saveSnapshot (*menu, path) : 1;
        juce::PopupMenu::dismissAllActiveMenus();
        loop->runDispatchLoopUntil (100);
        window.clearContentComponent();
        return result;
    }
    auto native = juce::createSnapshotOfNativeWindow (window.getWindowHandle());
    std::cout << "Editor " << size.toString() << " drawer " << drawer.getBounds().toString()
              << " native " << native.getBounds().toString() << std::endl;
    window.clearContentComponent();
    if (! ready || ! native.isValid()) return 1;
    // macOS may return an empty frame while the session is locked.
    if (native.getPixelAt (native.getWidth() / 2, native.getHeight() / 2).getBrightness() <= 0.0f) return 1;
    const int scale = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_SCALE", "2").getIntValue();
    if (scale != 1 && scale != 2) return 2;
    juce::FileOutputStream out (fileArg (path));
    out.setPosition (0);
    out.truncate();
    juce::PNGImageFormat png;
    return png.writeImageToStream (native.rescaled (size.getWidth() * scale,
        juce::roundToInt ((double) native.getHeight() * size.getWidth() * scale / native.getWidth())), out) ? 0 : 1;
}

// sbprobe uisnap <out.png> [width height] [section]: renders ShaperShell's browser off-screen
// against the real libraries (read-only apart from ShaperShell's own) and saves a PNG.
static int uiSnap (const juce::StringArray& a)
{
    if (a.isEmpty()) return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    shapershell::PluginProcessor::Options o;
    // SHAPERSHELL_SNAPSHOT_MISSING=<au|vst3> looks for ShaperBox where it isn't.
    const auto missing = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_MISSING", {});
    o.loader = [missing] (shapershell::host::HostedShaperBox& h, juce::String& e)
    {
        const bool au = missing == "au";
        if (missing.isNotEmpty()) h.setSearchOverrideForTests (au ? "AudioUnit:Effects/aumf,None,None" : "/None.vst3");
        return h.load (au ? shapershell::host::PluginFormat::AU : shapershell::host::PluginFormat::VST3, 44100.0, 512, e);
    };
    o.formatName = "vst3";
    const bool fixture = a.size() > 4;
    if (fixture) o.dataDir = fileArg (a[4]);
    shapershell::PluginProcessor proc (o);
    const auto dataRoot = fixture ? o.dataDir : shapershell::UserLists::defaultRoot();
    // Optional bank preset for checking the loaded row and the live module editor
    // without changing the user's recent history.
    const auto preset = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_PRESET", {});
    if (preset.isNotEmpty())
    {
        const auto catalog = shapershell::buildCatalog (shapershell::BankLibrary (dataRoot.getChildFile ("Banks")), {});
        const auto index = catalog.indexOfId (preset);
        if (index < 0) return 2;
        const auto& entry = catalog.entries[(size_t) index];
        juce::MemoryBlock blob;
        if (! entry.file.loadFileAsData (blob) || ! proc.loadPreset (blob, entry.id, entry.name)) return 1;
    }
    // section "settings" shows the settings page; "drawer" renders the whole drawer with its handle
    const bool open = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_CLOSED", {}) != "1";
    const auto section = a.size() > 3 ? a[3] : juce::String();
    if (section.startsWith ("editor:")) proc.setShellSetting ("lastSection", section.substring (7));
    else if (section.startsWith ("drawer:")) proc.setShellSetting ("lastSection", section.substring (7));
    else if (section.isNotEmpty() && section != "settings" && section != "drawer" && section != "editor")
        proc.setShellSetting ("lastSection", section);
    if (section == "editor" || section.startsWith ("editor:"))
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        if (auto* pe = dynamic_cast<shapershell::PluginEditor*> (editor.get()))
            return captureEditor (*pe, a[0], open);
        return 1;
    }
    juce::Component window;
    window.setSize ((a.size() > 2 ? a[1].getIntValue() : shapershell::ui::DrawerLogic::kWidth) + shapershell::ui::DrawerLogic::kHandle, a.size() > 2 ? a[2].getIntValue() : 793);
    shapershell::ui::Drawer drawer (window, std::make_unique<shapershell::ui::BrowserPanel> (proc, dataRoot, ! fixture));
    auto& panel = drawer.panel();
    drawer.setSize (window.getWidth(), window.getHeight());

    if (section == "settings") panel.showSettings (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (6000);
    if (! snapshotChain (panel)) return 1;
    if (proc.currentPresetId().startsWith ("chain:"))
        std::cout << proc.getShellSetting ("chainRecipe").toString() << std::endl;
    if (juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_SNAPSHOT_CHAIN_MENU", {}) == "1")
    {
        for (auto* child : panel.getChildren())
            if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getName().startsWith ("Where random"))
                button->onClick();
        auto& desktop = juce::Desktop::getInstance();
        if (desktop.getNumComponents() == 0) return 1;
        const auto result = saveSnapshot (*desktop.getComponent (desktop.getNumComponents() - 1), a[0]);
        juce::PopupMenu::dismissAllActiveMenus();
        return result;
    }
    if (section == "drawer" || section.startsWith ("drawer:"))
    {
        drawer.setOpen (open);
        return saveSnapshot (drawer, a[0]);
    }
    if (section == "settings") return saveSnapshot (panel, a[0]);
    return saveBrowserStates (panel, a[0]);
}

// sbprobe editorwin <seconds> [open]: shows ShaperShell's whole editor (ShaperBox + drawer) in a
// window for a while, printing its window number so it can be captured with screencapture -l.
static int editorWin (const juce::StringArray& a)
{
    juce::ScopedJuceInitialiser_GUI gui;
    shapershell::PluginProcessor::Options o;
    o.loader = [] (shapershell::host::HostedShaperBox& h, juce::String& e) { return h.load (shapershell::host::PluginFormat::AU, 44100.0, 512, e); };
    o.formatName = "au";
    shapershell::PluginProcessor proc (o);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::DocumentWindow w ("ShaperShell probe", juce::Colours::black, 0);
    w.setUsingNativeTitleBar (true);
    w.setContentNonOwned (ed.get(), true);
    w.setTopLeftPosition (60, 60);
    w.setVisible (true);
    if (a.size() > 1 && a[1] == "open")
        if (auto* pe = dynamic_cast<shapershell::PluginEditor*> (ed.get()); pe != nullptr && pe->getDrawer() != nullptr) pe->getDrawer()->setOpen (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (3000);   // ShaperBox's view appears; the drawer slides out
    if (auto* pe = dynamic_cast<shapershell::PluginEditor*> (ed.get()); pe != nullptr && pe->getDrawer() != nullptr)
    {
        auto& d = *pe->getDrawer();
        int siblings = 0;
        const bool front = shapershell::host::overlayIsInFront (d, { 2, 200 }, siblings);   // the handle (the drawer has closed: the mouse is elsewhere)
        std::cout << "editor " << ed->getWidth() << "x" << ed->getHeight()
                  << " drawer at " << d.getBounds().toString() << " on desktop " << (int) d.isOnDesktop()
                  << " other views " << siblings << " drawer in front and hit " << (int) front << std::endl;
    }
    auto b = w.getScreenBounds();
    std::cout << "bounds " << b.getX() << "," << b.getY() << "," << b.getWidth() << "," << b.getHeight() << std::endl;
    juce::MessageManager::getInstance()->runDispatchLoopUntil (a[0].getIntValue() * 1000);
    w.clearContentComponent();
    return 0;
}

// Load the installed wrapper and construct its hosted editor without a DAW.
static int checkInstalled (const juce::StringArray& args)
{
    Format format;
    if (args.isEmpty() || ! parseFormat (args[0], format)) return 2;
    juce::OwnedArray<juce::PluginDescription> found;
    if (format == Format::VST3)
    {
        juce::VST3PluginFormat vst;
        vst.findAllTypesForFile (found, juce::File::getSpecialLocation (juce::File::userHomeDirectory)
            .getChildFile ("Library/Audio/Plug-Ins/VST3/Unbox.vst3").getFullPathName());
    }
    else
    {
        juce::AudioUnitPluginFormat au;
        for (const auto& id : au.searchPathsForPlugins ({}, false, false))
            if (id.contains ("SpSh") && id.contains ("Seto")) au.findAllTypesForFile (found, id);
    }
    if (found.size() != 1 || found[0]->name != "Unbox") return 1;
    juce::AudioPluginFormatManager manager;
    juce::addDefaultFormatsToManager (manager);
    juce::String error;
    auto instance = manager.createPluginInstance (*found[0], 44100.0, 512, error);
    if (! instance) { std::cerr << error << std::endl; return 1; }
    instance->prepareToPlay (44100.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorAndMakeActive());
    if (! editor) return 1;
    std::cout << found[0]->fileOrIdentifier << " editor " << editor->getWidth() << "x" << editor->getHeight() << std::endl;
    editor.reset();
    instance->releaseResources();
    return 0;
}

// sbprobe chains <n> [au|vst3] [folder for states that changed]: builds random chains from the installed library, loads each into
// ShaperBox and checks it keeps the modules, their order and settings. Reads presets, saves nothing.
static int chains (const juce::StringArray& a)
{
    using namespace shapershell;
    juce::ScopedJuceInitialiser_GUI gui;
    if (a.isEmpty()) return 2;
    const auto format = a[1] == "vst3" ? host::PluginFormat::VST3 : host::PluginFormat::AU;
    ShaperBoxLibrary sb;
    const auto catalog = buildCatalog (BankLibrary (UserLists::defaultRoot().getChildFile ("Banks")), sb.refresh());
    std::vector<int> all;
    for (int i = 0; i < (int) catalog.entries.size(); ++i) all.push_back (i);
    for (auto& [module, presets] : chainModules (catalog, all))
        std::cout << module << " " << presets.size() << "\n";

    ChainHabits habits;
    ChainCache cache ({});   // never saved
    auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (const auto& bank : catalog.banks)
        for (int i : bank.entries)
        {
            habits.learn (cache.modulesOf (catalog.entries[(size_t) i].file));
        }
    std::cout << "learned " << habits.chainsLearned() << " chains in " << juce::Time::getMillisecondCounterHiRes() - t0 << " ms\n";
    for (int level = 0; level < wildnessNames().size(); ++level)
    {
        juce::Random r (level + 1);
        std::map<juce::String, int> uses;
        int length = 0, timeFirst = 0, compressorLast = 0;
        constexpr int samples = 20000;
        juce::StringArray examples;
        juce::StringArray modules;
        for (auto& [module, presets] : chainModules (catalog, all)) modules.add (module);
        for (int n = 0; n < samples; ++n)
        {
            const auto w = (Wildness) level;
            const int size = habits.pickLength (w, r);
            auto picked = habits.pickModules (modules, size, w, r);
            picked.removeRange (size, picked.size());
            const auto order = habits.order (picked, w, r);
            length += size;
            for (auto& m : order) ++uses[m];
            timeFirst += order[0] == "time";
            compressorLast += order[size - 1] == "dynamics";
            if (n < 6) examples.add (order.joinIntoString (">"));
        }
        auto percent = [] (int x) { return juce::String (juce::roundToInt (100.0 * x / samples)) + "%"; };
        std::cout << wildnessNames()[level] << ": length " << juce::String ((double) length / samples, 1) << ", starts with time "
                  << percent (timeFirst) << ", compressor last " << percent (compressorLast) << "\n  uses";
        for (auto& [m, k] : uses) std::cout << " " << m << " " << percent (k);
        std::cout << "\n  " << examples.joinIntoString ("  ") << "\n";
    }
    ChainWorkshop workshop;
    host::HostedShaperBox box;
    juce::String error;
    if (! box.load (format, 44100, 512, error)) return 1;
    juce::Random rng (20261223);
    int bad = 0;
    double slowest = 0, total = 0;
    const int count = a[0].getIntValue();
    if (count <= 0) return 2;
    const bool stress = juce::SystemStats::getEnvironmentVariable ("SHAPERSHELL_STRESS_AUDIO", {}) == "1";
    int silent = 0, nonfinite = 0, over = 0;
    float peak = 0;
    for (int n = 0; n < count; ++n)
    {
        const auto t = juce::Time::getMillisecondCounterHiRes();
        const auto chain = workshop.build (catalog, all, format, habits, (Wildness) (n % 4), rng);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t;
        total += ms; slowest = juce::jmax (slowest, ms);
        const bool loaded = ! chain.state.isEmpty() && box.setPresetBlob (chain.state);
        const auto back = loaded ? host::unwrapFromShaperBox (box.getState(), format) : juce::MemoryBlock();
        if (loaded && stress)
        {
            // Offline rendering can outrun asynchronous impulse-response loading.
            juce::MessageManager::getInstance()->runDispatchLoopUntil (250);
            const auto audio = render (*box.instance(), 2.0, true, true);
            float highest = 0;
            bool finite = true;
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                for (int i = 0; i < audio.getNumSamples(); ++i)
                {
                    const float value = audio.getSample (ch, i);
                    finite = finite && std::isfinite (value);
                    highest = std::max (highest, std::abs (value));
                }
            peak = std::max (peak, highest);
            nonfinite += ! finite;
            silent += highest < 1.0e-6f;
            over += highest > 1;
            if (! finite || highest < 1.0e-6f || highest > 1)
                std::cout << "Audio peak " << highest << " finite " << finite << " " << chain.recipe.joinIntoString (", ") << "\n";
        }
        if (loaded && chainOrder (back) == chainOrder (chain.state) && sameSound (chain.state, back)) continue;
        ++bad;
        std::cout << "BAD " << (! loaded ? "not built" : chainOrder (back) != chainOrder (chain.state) ? "order" : "settings")
                  << ": " << chain.recipe.joinIntoString (", ") << "\n";
        if (a.size() > 2 && loaded)
        {
            fileArg (a[2]).getChildFile (juce::String (n) + "-built.sbstate").replaceWithData (chain.state.getData(), chain.state.getSize());
            fileArg (a[2]).getChildFile (juce::String (n) + "-back.sbstate").replaceWithData (back.getData(), back.getSize());
        }
    }
    if (stress)
    {
        std::cout << "Audio peak " << peak << ", over full scale " << over << ", silent " << silent << ", nonfinite " << nonfinite << "\n";
        if (nonfinite || silent) ++bad;
    }
    std::cout << count << " chains, " << bad << " bad, average " << total / count << " ms, slowest " << slowest << " ms" << std::endl;
    return bad == 0 ? 0 : 1;
}

juce::StringArray commandNames() { return { "list", "installed", "getstate", "roundtrip", "statediff", "nulltest", "makepresets", "uisnap", "editorwin", "chains" }; }

int run (const juce::String& command, const juce::StringArray& args)
{
    if (command == "list") return list();
    if (command == "installed") return checkInstalled (args);
    if (command == "getstate") return getState (args);
    if (command == "roundtrip") return roundTrip (args);
    if (command == "statediff") return stateDiff (args);
    if (command == "nulltest") return nullTest (args);
    if (command == "makepresets") return makePresets (args);
    if (command == "uisnap") return uiSnap (args);
    if (command == "chains") return chains (args);
    if (command == "editorwin") return editorWin (args);
    std::cerr << "unknown command: " << command << "\n";
    return 2;
}
}
