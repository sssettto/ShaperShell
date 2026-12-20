#include "PluginEditor.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    ui::Palette::applyTheme (themes->active());   // before the browser takes its colours
    drawer = std::make_unique<ui::Drawer> (*this, std::make_unique<ui::BrowserPanel> (proc));
    proc.onPresetChanged = [this] { drawer->panel().presetChanged(); };
    drawer->panel().onSettingsChanged = [this] { updateSize(); };

    if (inner != nullptr)
    {
        addAndMakeVisible (*inner);
        inner->addComponentListener (this);

        recolour.exclude (drawer.get());
        recolour.attach (*this);
    }
    showTheme (themes->active());
    themes->addChangeListener (this);
    updateSize();
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*) { showTheme (themes->active()); }

void PluginEditor::showTheme (const Theme& t)
{
    ui::Palette::applyTheme (t);
    if (inner != nullptr)
        recolour.setCube (t.changesAnything() ? buildCube (t, 32) : juce::MemoryBlock(), 32);
    drawer->panel().themeChanged();
    drawer->repaint();
    repaint();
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
    themes->removeChangeListener (this);
    proc.onPresetChanged = nullptr;
    drawer->detach();
    if (inner != nullptr)
    {
        inner->removeComponentListener (this);
    }
}

void PluginEditor::paint (juce::Graphics& g)
{
    g.fillAll (ui::Palette::current().bar);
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
