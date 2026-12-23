#include "PluginEditor.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p, bool drawerBeside) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    drawer = std::make_unique<ui::Drawer> (*this, std::make_unique<ui::BrowserPanel> (proc), drawerBeside);
    if (drawerBeside) addAndMakeVisible (*drawer);
    drawer->onRoomChanged = [this] { updateSize(); };
    proc.onPresetChanged = [this] { drawer->panel().presetChanged(); };
    drawer->panel().onSettingsChanged = [this] { updateSize(); };

    if (inner != nullptr)
    {
        addAndMakeVisible (*inner);
        inner->addComponentListener (this);
    }
    updateSize();
}

void PluginEditor::updateSize()
{
    const int w = ui::DrawerLogic::windowWidthFor (inner != nullptr ? inner->getWidth() : 520, drawer->isOpenBeside());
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
                          getLocalBounds().withTrimmedLeft (ui::DrawerLogic::innerX (drawer->side(), drawer->isOpenBeside())).reduced (16),
                          juce::Justification::centred, 4);
    }
}

void PluginEditor::resized()
{
    if (inner != nullptr) inner->setTopLeftPosition (ui::DrawerLogic::innerX (drawer->side(), drawer->isOpenBeside()), 0);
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
