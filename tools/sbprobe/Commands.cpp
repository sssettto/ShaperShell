#include "Commands.h"
#include "Probe.h"
#include "host/StateWrap.h"
#include "plugin/PluginProcessor.h"
#include "ui/BrowserPanel.h"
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
               id = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins/VST3/ShaperShell.vst3").getFullPathName(); }
        fmt->findAllTypesForFile (found, id);
        if (found.isEmpty()) { error = "ShaperShell not found at " + id; return {}; }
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

// sbprobe uisnap <out.png> [width height] [section]: renders ShaperShell's browser off-screen
// against the real libraries (read-only apart from ShaperShell's own) and saves a PNG.
static int uiSnap (const juce::StringArray& a)
{
    if (a.isEmpty()) return 2;
    juce::ScopedJuceInitialiser_GUI gui;
    shapershell::PluginProcessor::Options o;
    o.loader = [] (shapershell::host::HostedShaperBox& h, juce::String& e) { return h.load (shapershell::host::PluginFormat::VST3, 44100.0, 512, e); };
    o.formatName = "vst3";
    const bool fixture = a.size() > 4;
    if (fixture) o.dataDir = fileArg (a[4]);
    shapershell::PluginProcessor proc (o);
    const auto dataRoot = fixture ? o.dataDir : shapershell::UserLists::defaultRoot();
    // section "settings" shows the settings page; "drawer" renders the whole drawer with its handle
    const auto section = a.size() > 3 ? a[3] : juce::String();
    if (section.isNotEmpty() && section != "settings" && section != "drawer") proc.setShellSetting ("lastSection", section);
    juce::Component window;
    window.setSize (900, a.size() > 2 ? a[2].getIntValue() : 820);
    shapershell::ui::Drawer drawer (window, std::make_unique<shapershell::ui::BrowserPanel> (proc, dataRoot, ! fixture));
    auto& panel = drawer.panel();
    drawer.setSize (shapershell::ui::DrawerLogic::kWidth + shapershell::ui::DrawerLogic::kHandle, window.getHeight());
    if (section != "drawer") panel.setSize (a.size() > 2 ? a[1].getIntValue() : 300, window.getHeight());
    if (section == "settings") panel.showSettings (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (6000);
    juce::Component& shot = section == "drawer" ? (juce::Component&) drawer : (juce::Component&) panel;
    auto img = shot.createComponentSnapshot (shot.getLocalBounds(), true, 2.0f);
    juce::FileOutputStream out (fileArg (a[0]));
    out.setPosition (0); out.truncate();
    juce::PNGImageFormat png;
    return png.writeImageToStream (img, out) ? 0 : 1;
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
        if (auto* pe = dynamic_cast<shapershell::PluginEditor*> (ed.get())) pe->getDrawer().setOpen (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (3000);   // ShaperBox's view appears; the drawer slides out
    if (auto* pe = dynamic_cast<shapershell::PluginEditor*> (ed.get()))
    {
        auto& d = pe->getDrawer();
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

juce::StringArray commandNames() { return { "list", "getstate", "roundtrip", "statediff", "nulltest", "makepresets", "uisnap", "editorwin" }; }

int run (const juce::String& command, const juce::StringArray& args)
{
    if (command == "list") return list();
    if (command == "getstate") return getState (args);
    if (command == "roundtrip") return roundTrip (args);
    if (command == "statediff") return stateDiff (args);
    if (command == "nulltest") return nullTest (args);
    if (command == "makepresets") return makePresets (args);
    if (command == "uisnap") return uiSnap (args);
    if (command == "editorwin") return editorWin (args);
    std::cerr << "unknown command: " << command << "\n";
    return 2;
}
}
