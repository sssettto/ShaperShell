#include "PluginEditor.h"
#include "host/ColourCube.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    drawer = std::make_unique<ui::Drawer> (*this, std::make_unique<ui::BrowserPanel> (proc));
    proc.onPresetChanged = [this] { drawer->panel().presetChanged(); };
    drawer->panel().onSettingsChanged = [this] { updateSize(); };

    if (inner != nullptr)
    {
        addAndMakeVisible (*inner);
        inner->addComponentListener (this);

        // Theming check (gate 3): while ~/Music/ShaperShell/test-recolour exists,
        // ShaperBox's editor is shown with every hue rotated by 180 degrees.
        recolour.exclude (drawer.get());
        recolour.attach (*this);
        if (juce::File::getSpecialLocation (juce::File::userMusicDirectory)
                .getChildFile ("ShaperShell/test-recolour").existsAsFile())
            recolour.setCube (host::hueRotationCube (32, 180.0f), 32);
    }
    updateSize();
}

void PluginEditor::updateSize()
{
    const int w = ui::DrawerLogic::windowWidthFor (inner != nullptr ? inner->getWidth() : 520);
    const int h = inner != nullptr ? inner->getHeight() : 480;
    if (getWidth() == w && getHeight() == h) resized();
    else setSize (w, h);
}

PluginEditor::~PluginEditor()
{
    proc.onPresetChanged = nullptr;
    drawer->detach();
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
                          getLocalBounds().withTrimmedLeft (ui::DrawerLogic::innerX (drawer->side())).reduced (16),
                          juce::Justification::centred, 4);
    }
}

void PluginEditor::resized()
{
    if (inner != nullptr) inner->setTopLeftPosition (ui::DrawerLogic::innerX (drawer->side()), 0);
    if (drawer != nullptr) drawer->windowChanged();
}

void PluginEditor::parentHierarchyChanged() { if (drawer != nullptr) drawer->windowChanged(); }
void PluginEditor::visibilityChanged()      { if (drawer != nullptr) drawer->windowChanged(); }

void PluginEditor::componentMovedOrResized (juce::Component& c, bool, bool wasResized)
{
    if (wasResized && &c == inner.get())
        updateSize();
}
}
