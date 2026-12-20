#include "ProxyParameter.h"

namespace shapershell
{
thread_local bool ProxyParameter::settingFromHost = false;

ProxyParameter::ProxyParameter (const juce::String& id, const juce::String& name, float defaultValue,
                                juce::AudioProcessorParameter* t)
    : AudioProcessorParameterWithID (juce::ParameterID { id, 1 }, name),
      target (t), def (defaultValue),
      value (t != nullptr ? t->getValue() : defaultValue),
      lastReported (value.load())
{
    if (target != nullptr) target->addListener (this);
}

ProxyParameter::~ProxyParameter()
{
    if (target != nullptr) target->removeListener (this);
}

float ProxyParameter::getValue() const { return target != nullptr ? target->getValue() : value.load(); }

void ProxyParameter::setValue (float v)
{
    value = v;
    lastReported = v;   // the host set it, so the host knows it
    if (target != nullptr)
    {
        const juce::ScopedValueSetter<bool> guard (settingFromHost, true);
        target->setValue (v);
    }
}

juce::String ProxyParameter::getText (float v, int maxLen) const
{
    return target != nullptr ? target->getText (v, maxLen) : juce::String (v, 3).substring (0, maxLen);
}

float ProxyParameter::getValueForText (const juce::String& text) const
{
    return target != nullptr ? target->getValueForText (text) : juce::jlimit (0.0f, 1.0f, text.getFloatValue());
}

int ProxyParameter::getNumSteps() const
{
    return target != nullptr ? target->getNumSteps() : juce::AudioProcessor::getDefaultNumParameterSteps();
}

bool ProxyParameter::isDiscrete() const { return target != nullptr && target->isDiscrete(); }
bool ProxyParameter::isBoolean() const { return target != nullptr && target->isBoolean(); }
juce::String ProxyParameter::getLabel() const { return target != nullptr ? target->getLabel() : juce::String(); }
bool ProxyParameter::isAutomatable() const { return target == nullptr || target->isAutomatable(); }

void ProxyParameter::reportIfChanged()
{
    const auto v = getValue();
    if (v == lastReported.load()) return;
    value = v;
    lastReported = v;
    sendValueChangedMessageToListeners (v);
}

void ProxyParameter::parameterValueChanged (int, float v)
{
    if (settingFromHost || gestureDepth.load() <= 0) return;   // echo of the host's own change
    value = v;
    lastReported = v;
    sendValueChangedMessageToListeners (v);
}

void ProxyParameter::parameterGestureChanged (int, bool starting)
{
    if (starting) { ++gestureDepth; beginChangeGesture(); }
    else if (gestureDepth.load() > 0) { endChangeGesture(); --gestureDepth; }
}
}
