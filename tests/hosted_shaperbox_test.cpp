// Needs ShaperBox 3 installed on this Mac. Tagged [shaperbox].
#include <catch2/catch_test_macros.hpp>
#include "host/HostedShaperBox.h"

using namespace shapershell::host;

static juce::MemoryBlock fixture (const char* rel)
{
    juce::MemoryBlock m;
    REQUIRE (juce::File (SHAPERSHELL_FIXTURES).getChildFile (rel).loadFileAsData (m));
    return m;
}

TEST_CASE("HostedShaperBox loads both formats and round-trips a preset", "[shaperbox]")
{
    juce::ScopedJuceInitialiser_GUI init;
    for (auto fmt : { PluginFormat::AU, PluginFormat::VST3 })
    {
        HostedShaperBox sb;
        juce::String error;
        REQUIRE (sb.load (fmt, 44100.0, 512, error));
        REQUIRE (sb.isLoaded());
        REQUIRE (sb.instance() != nullptr);
        REQUIRE (sb.instance()->getTotalNumInputChannels() == 4);   // main + sidechain, stereo each
        REQUIRE (sb.instance()->getTotalNumOutputChannels() == 2);

        auto blob = fixture ("presets/biosphere-aspen-v75.state");
        REQUIRE (sb.setPresetBlob (blob));
        REQUIRE (unwrapFromShaperBox (sb.getState(), fmt).getSize() > 0);

        juce::AudioBuffer<float> buf (4, 512);
        buf.clear();
        juce::MidiBuffer midi;
        sb.process (buf, midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                REQUIRE (std::isfinite (buf.getSample (ch, i)));
    }
}

TEST_CASE("HostedShaperBox reports a clear error when it cannot load", "[shaperbox]")
{
    HostedShaperBox sb;
    juce::String error;
    sb.setSearchOverrideForTests ("/nonexistent/ShaperBox 3.vst3");
    REQUIRE_FALSE (sb.load (PluginFormat::VST3, 44100.0, 512, error));
    REQUIRE_FALSE (sb.isLoaded());
    REQUIRE (error.isNotEmpty());
}
