#include "PluginEditor.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    if (inner != nullptr)
    {
        addAndMakeVisible (*inner);
        inner->addComponentListener (this);
        setSize (inner->getWidth(), inner->getHeight());
    }
    else
        setSize (480, 200);
}

PluginEditor::~PluginEditor()
{
    if (inner != nullptr)
    {
        inner->removeComponentListener (this);
    }
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1e1e1e));
    if (inner == nullptr)
    {
        g.setColour (juce::Colours::white);
        g.drawFittedText ("ShaperBox 3 could not be loaded.\n" + proc.loadError()
                              + "\nAudio is passing through unchanged.",
                          getLocalBounds().reduced (16), juce::Justification::centred, 4);
    }
}

void PluginEditor::resized()
{
    if (inner != nullptr) inner->setTopLeftPosition (0, 0);
}

void PluginEditor::componentMovedOrResized (juce::Component& c, bool, bool wasResized)
{
    if (wasResized && &c == inner.get())
        setSize (inner->getWidth(), inner->getHeight());
}
}
