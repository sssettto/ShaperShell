#include <catch2/catch_test_macros.hpp>
#include "plugin/PluginProcessor.h"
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
    REQUIRE (p.startNewPreset ("Demo", state));
    REQUIRE (p.isEdited());
    REQUIRE (p.currentPresetId() == "new:Demo");
}
