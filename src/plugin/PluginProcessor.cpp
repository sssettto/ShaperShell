#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ProxyParameter.h"
#include "core/ShaperShellState.h"
#include "core/UserLists.h"
#include "core/StateInfo.h"

namespace shapershell
{
PluginProcessor::PluginProcessor() : PluginProcessor (Options {}) {}

PluginProcessor::PluginProcessor (Options o)
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      shell (new juce::DynamicObject())
{
    // ShaperShell-AU hosts ShaperBox's AU, ShaperShell-VST3 hosts its VST3.
    const bool au = wrapperType == wrapperType_AudioUnit;
    if (! o.loader)
        o.loader = [au] (host::HostedShaperBox& h, juce::String& e)
        { return h.load (au ? host::PluginFormat::AU : host::PluginFormat::VST3, 44100.0, 512, e); };
    if (o.formatName.isEmpty()) o.formatName = au ? "au" : "vst3";
    if (o.dataDir == juce::File()) o.dataDir = UserLists::defaultRoot();

    o.loader (sb, error);
    if (auto* p = sb.instance()) p->addListener (this);
    createParameters (o.formatName, o.dataDir);
}

PluginProcessor::~PluginProcessor()
{
    if (auto* p = sb.instance()) p->removeListener (this);
    cancelPendingUpdate();
}

void PluginProcessor::createParameters (const juce::String& formatName, const juce::File& dataDir)
{
    auto cache = dataDir.getChildFile ("params-" + formatName + ".json");
    if (auto* p = sb.instance())
    {
        juce::Array<juce::var> list;
        juce::StringArray used;
        auto& hosted = p->getParameters();
        for (int i = 0; i < hosted.size(); ++i)
        {
            auto* h = hosted[i];
            juce::String id;
            if (auto* withId = dynamic_cast<juce::HostedAudioProcessorParameter*> (h)) id = withId->getParameterID();
            if (id.isEmpty() || used.contains (id)) id = "p" + juce::String (i);
            used.add (id);
            addParameter (new ProxyParameter (id, h->getName (128), h->getDefaultValue(), h));

            auto* entry = new juce::DynamicObject();
            entry->setProperty ("id", id);
            entry->setProperty ("name", h->getName (128));
            entry->setProperty ("default", h->getDefaultValue());
            list.add (juce::var (entry));
        }
        // Remember the list, so a project opened while ShaperBox is missing keeps its automation.
        auto json = juce::JSON::toString (juce::var (list));
        if (cache.loadFileAsString() != json && dataDir.createDirectory())
            cache.replaceWithText (json);
        return;
    }

    auto cached = juce::JSON::parse (cache);
    if (auto* a = cached.getArray())
        for (auto& e : *a)
            addParameter (new ProxyParameter (e["id"].toString(), e["name"].toString(), (float) e["default"], nullptr));
}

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
    dry.clear();
    if (auto* p = sb.instance())
        work.setSize (juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), samplesPerBlock);
    updateLatency();
}

void PluginProcessor::reset()
{
    dry.clear();
    if (auto* p = sb.instance()) p->reset();
}

void PluginProcessor::setNonRealtime (bool offline) noexcept
{
    AudioProcessor::setNonRealtime (offline);
    if (auto* p = sb.instance(); p != nullptr && p->isNonRealtime() != offline) p->setNonRealtime (offline);
}

void PluginProcessor::updateLatency()
{
    if (auto* p = sb.instance()) setLatencySamples (p->getLatencySamples());
}

void PluginProcessor::audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& details)
{
    if (details.latencyChanged) triggerAsyncUpdate();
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

    dry.write (buffer);
    p->setPlayHead (getPlayHead());

    // ShaperBox expects 4 inputs (main + sidechain) and 2 outputs.
    const int need = juce::jmax (p->getTotalNumInputChannels(), p->getTotalNumOutputChannels());
    if (buffer.getNumChannels() >= need)
    {
        sb.process (buffer, midi);
        return;
    }
    // Sidechain disabled by the host: give ShaperBox silent sidechain channels.
    work.setSize (need, buffer.getNumSamples(), false, false, true);   // allocates only if the block outgrew prepareToPlay
    work.clear();
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        work.copyFrom (ch, 0, buffer, ch, 0, buffer.getNumSamples());
    sb.process (work, midi);
    for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch)
        buffer.copyFrom (ch, 0, work, ch, 0, buffer.getNumSamples());
}

void PluginProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    dry.write (buffer);
    dry.read (buffer, getLatencySamples());
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

void PluginProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (! sb.isLoaded())
    {
        dest = lastRawState;   // keep the project's state exactly as it was
        return;
    }
    const juce::ScopedLock sl (shellLock);
    auto saved = shell.clone();
    if (saved["presetId"].toString().startsWith ("chain:") && ! baseline.isEmpty())
        saved.getDynamicObject()->setProperty ("chainBaseline", baseline.toBase64Encoding());
    dest = ShaperShellState::pack (sb.getState(), saved);
}

void PluginProcessor::setStateInformation (const void* data, int size)
{
    juce::MemoryBlock m (data, (size_t) size);
    lastRawState = m;
    juce::MemoryBlock sbState;
    juce::var block;
    if (! ShaperShellState::unpack (m, sbState, block)) return;
    {
        const juce::ScopedLock sl (shellLock);
        shell = block.isObject() ? block : juce::var (new juce::DynamicObject());
        baseline.reset();
        if (shell["presetId"].toString().startsWith ("chain:"))
        {
            auto encoded = shell["chainBaseline"].toString();
            // Older projects only have the live sound. Use it as the starting point.
            if (encoded.isEmpty() || ! baseline.fromBase64Encoding (encoded) || baseline.isEmpty())
                baseline = host::unwrapFromShaperBox (sbState, sb.format());
        }
        shell.getDynamicObject()->removeProperty ("chainBaseline");
        needsBaseline = baseline.isEmpty();
        ++restores;
        ++revision;
    }
    sb.setState (sbState);
    presetNews = true;
    triggerAsyncUpdate();
}

bool PluginProcessor::loadPreset (const juce::MemoryBlock& blob, const juce::String& id,
                                  const juce::String& name, const juce::MemoryBlock* reference)
{
    if (! sb.setPresetBlob (blob)) return false;
    adoptSavedPreset (id, name, reference != nullptr ? *reference : currentState());
    for (auto* p : getParameters())
        if (auto* proxy = dynamic_cast<ProxyParameter*> (p)) proxy->reportIfChanged();
    return true;
}

juce::MemoryBlock PluginProcessor::currentState()
{
    return sb.isLoaded() ? host::unwrapFromShaperBox (sb.getState(), sb.format()) : juce::MemoryBlock();
}

juce::MemoryBlock PluginProcessor::presetBaseline() const
{
    const juce::ScopedLock lock (shellLock);
    return baseline;
}

bool PluginProcessor::isEdited()
{
    if (currentPresetId().startsWith ("new:")) return true;
    const auto reference = presetBaseline();
    if (reference.isEmpty()) return false;
    const auto state = currentState();
    return ! state.isEmpty() && state != reference && ! sameSound (state, reference);
}

bool PluginProcessor::startNewPreset (const juce::String& bank, const juce::MemoryBlock& state)
{
    return loadPreset (state, "new:" + bank, "New preset");
}

bool PluginProcessor::awaitingBaseline() const
{
    const juce::ScopedLock lock (shellLock);
    return needsBaseline;
}

void PluginProcessor::restoreBaseline (const juce::MemoryBlock& state)
{
    if (state.isEmpty()) return;
    const juce::ScopedLock lock (shellLock);
    if (needsBaseline)
    {
        baseline = state;
        needsBaseline = false;
    }
}

void PluginProcessor::adoptSavedPreset (const juce::String& id, const juce::String& name,
                                       const juce::MemoryBlock& state)
{
    {
        const juce::ScopedLock lock (shellLock);
        if (auto* o = shell.getDynamicObject())
        {
            o->setProperty ("presetId", id);
            o->setProperty ("presetName", name);
        }
        baseline = state;
        needsBaseline = false;
        ++revision;
    }
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    presetNews = true;
    triggerAsyncUpdate();
}

juce::String PluginProcessor::currentPresetId() const { return getShellSetting ("presetId").toString(); }
juce::String PluginProcessor::currentPresetName() const { return getShellSetting ("presetName").toString(); }

juce::var PluginProcessor::getShellSetting (const juce::Identifier& key) const
{
    const juce::ScopedLock sl (shellLock);
    return shell.getProperty (key, {});
}

void PluginProcessor::setShellSetting (const juce::Identifier& key, const juce::var& v)
{
    const juce::ScopedLock sl (shellLock);
    if (auto* o = shell.getDynamicObject()) o->setProperty (key, v);
}

void PluginProcessor::handleAsyncUpdate()
{
    updateLatency();
    if (presetNews.exchange (false) && onPresetChanged) onPresetChanged();
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new shapershell::PluginProcessor(); }
