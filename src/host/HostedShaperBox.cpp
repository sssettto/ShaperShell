#include "HostedShaperBox.h"

namespace shapershell::host
{
bool HostedShaperBox::load (PluginFormat f, double sampleRate, int blockSize, juce::String& error)
{
    plugin.reset();
    fmt = f;
    std::unique_ptr<juce::AudioPluginFormat> format;
    if (f == PluginFormat::AU) format = std::make_unique<juce::AudioUnitPluginFormat>();
    else                       format = std::make_unique<juce::VST3PluginFormat>();

    auto id = override.isNotEmpty() ? override
                                    : juce::String (f == PluginFormat::AU ? kShaperBoxAuId : kShaperBoxVst3);
    juce::OwnedArray<juce::PluginDescription> found;
    if (format->fileMightContainThisPluginType (id))
        format->findAllTypesForFile (found, id);
    present = ! found.isEmpty() || (juce::File::isAbsolutePath (id) && juce::File (id).exists());
    if (found.isEmpty())
    {
        error = "ShaperBox 3 (" + format->getName() + ") was not found at " + id;
        return false;
    }

    juce::AudioPluginFormatManager fm;
    fm.addFormat (std::move (format));
    plugin = fm.createPluginInstance (*found[0], sampleRate, blockSize, error);
    if (plugin == nullptr)
    {
        if (error.isEmpty()) error = "ShaperBox 3 could not be started";
        return false;
    }
    plugin->enableAllBuses();
    prepare (sampleRate, blockSize);
    return true;
}

void HostedShaperBox::prepare (double sampleRate, int blockSize)
{
    if (plugin == nullptr) return;
    plugin->setRateAndBufferSizeDetails (sampleRate, blockSize);
    plugin->prepareToPlay (sampleRate, blockSize);
}

void HostedShaperBox::release()
{
    if (plugin != nullptr) plugin->releaseResources();
}

void HostedShaperBox::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    if (plugin != nullptr) plugin->processBlock (buffer, midi);
}

juce::MemoryBlock HostedShaperBox::getState() const
{
    juce::MemoryBlock m;
    if (plugin != nullptr) plugin->getStateInformation (m);
    return m;
}

bool HostedShaperBox::setState (const juce::MemoryBlock& hostState)
{
    if (plugin == nullptr || hostState.isEmpty()) return false;
    plugin->setStateInformation (hostState.getData(), (int) hostState.getSize());
    return true;
}

bool HostedShaperBox::setPresetBlob (const juce::MemoryBlock& blob)
{
    if (plugin == nullptr) return false;
    auto wrapped = wrapForShaperBox (blob, fmt, getState());
    return ! wrapped.isEmpty() && setState (wrapped);
}
}
