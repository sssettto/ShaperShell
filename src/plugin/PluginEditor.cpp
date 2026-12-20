#include "PluginEditor.h"
#include "host/ColourCube.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    browser = std::make_unique<ui::BrowserPanel> (proc);
    addAndMakeVisible (*browser);
    browser->onWidthChanged = [this] { updateSize(); };
    proc.onPresetChanged = [this] { browser->presetChanged(); };

    if (inner != nullptr)
    {
        addAndMakeVisible (*inner);
        inner->addComponentListener (this);

        // Theming check (gate 3): while ~/Music/ShaperShell/test-recolour exists,
        // ShaperBox's editor is shown with every hue rotated by 180 degrees.
        recolour.attach (*this);
        if (juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                .getChildFile ("ShaperShell/test-recolour").existsAsFile())
            recolour.setCube (host::hueRotationCube (32, 180.0f), 32);
    }
    updateSize();
}

void PluginEditor::updateSize()
{
    if (browser == nullptr) return;
    const int w = browser->currentWidth() + (inner != nullptr ? inner->getWidth() : 480);
    const int h = juce::jmax (480, inner != nullptr ? inner->getHeight() : 560);
    if (getWidth() == w && getHeight() == h) resized();
    else setSize (w, h);
}

PluginEditor::~PluginEditor()
{
    proc.onPresetChanged = nullptr;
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
                          getLocalBounds().withTrimmedLeft (browser != nullptr ? browser->currentWidth() : 0).reduced (16),
                          juce::Justification::centred, 4);
    }
}

void PluginEditor::resized()
{
    const int bw = browser != nullptr ? browser->currentWidth() : 0;
    if (browser != nullptr) browser->setBounds (0, 0, bw, getHeight());
    if (inner != nullptr) inner->setTopLeftPosition (bw, 0);
}

void PluginEditor::componentMovedOrResized (juce::Component& c, bool, bool wasResized)
{
    if (wasResized && &c == inner.get())
        updateSize();
}
}
