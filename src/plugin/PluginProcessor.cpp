#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace shapershell
{
PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true))
{
    // ShaperShell-AU hosts ShaperBox's AU, ShaperShell-VST3 hosts its VST3.
    auto fmt = wrapperType == wrapperType_AudioUnit ? host::PluginFormat::AU : host::PluginFormat::VST3;
    sb.load (fmt, 44100.0, 512, error);
}

PluginProcessor::~PluginProcessor() = default;

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layout) const
{
    if (layout.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (layout.getMainInputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    auto sc = layout.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::stereo();
}

void PluginProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sb.prepare (sampleRate, samplesPerBlock);
    if (auto* p = sb.instance())
        setLatencySamples (p->getLatencySamples());
}

void PluginProcessor::releaseResources() { sb.release(); }

double PluginProcessor::getTailLengthSeconds() const
{
    if (auto* p = sb.instance()) return p->getTailLengthSeconds();
    return 0.0;
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    auto* p = sb.instance();
    if (p == nullptr)
        return;   // pass-through: main input is already in the output channels

    p->setPlayHead (getPlayHead());

    // ShaperBox expects 4 inputs (main + sidechain) and 2 outputs.
    const int need = juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
    if (buffer.getNumChannels() >= need)
    {
        sb.process (buffer, midi);
        return;
    }
    // Sidechain disabled by the host: give ShaperBox silent sidechain channels.
    juce::AudioBuffer<float> work (need, buffer.getNumSamples());
    work.clear();
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        work.copyFrom (ch, 0, buffer, ch, 0, buffer.getNumSamples());
    sb.process (work, midi);
    for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch)
        buffer.copyFrom (ch, 0, work, ch, 0, buffer.getNumSamples());
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

void PluginProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    dest = sb.isLoaded() ? sb.getState() : unappliedState;
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    juce::MemoryBlock m (data, (size_t) size);
    if (! sb.setState (m))
        unappliedState = m;
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new shapershell::PluginProcessor(); }
