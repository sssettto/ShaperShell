#include "PluginEditor.h"
#include "ui/Palette.h"
#include "ui/Typography.h"

namespace shapershell
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    if (auto* sbInst = proc.shaperBox().instance())
        inner.reset (sbInst->createEditorIfNeeded());

    if (inner == nullptr)
    {
        const auto notice = noticeWithout (proc.shaperBox());
        setTitle (notice.title);   // for VoiceOver; paint() draws it
        setDescription (notice.body);
        setSize (520, 480);
        return;
    }
    drawer = std::make_unique<ui::Drawer> (*this, std::make_unique<ui::BrowserPanel> (proc));
    proc.onPresetChanged = [this] { drawer->panel().presetChanged(); };
    drawer->panel().onSettingsChanged = [this] { updateSize(); };
    addAndMakeVisible (*inner);
    inner->addComponentListener (this);
    updateSize();
}

PluginEditor::Notice PluginEditor::noticeWithout (const host::HostedShaperBox& sb)
{
    const juce::String version = sb.format() == host::PluginFormat::AU ? "Audio Unit" : "VST3";
    if (sb.wasFound())
        return { "ShaperBox 3 didn't open",
                 "Unbox found the " + version + " version on this Mac, but couldn't open it. Check that ShaperBox "
                 "works on its own in your DAW.\n\nThen reload Unbox. Until then, your audio passes through unchanged." };
    return { "Unbox needs ShaperBox 3",
             "It opens your own copy of ShaperBox, and couldn't find the " + version + " version on this Mac. "
             "ShaperBox is sold separately by Cableguys.\n\n"
             "Once it's installed, reload Unbox. Until then, your audio passes through unchanged." };
}

void PluginEditor::updateSize()
{
    const int w = ui::DrawerLogic::windowWidthFor (inner->getWidth());
    const int h = inner->getHeight();
    if (getWidth() == w && getHeight() == h) resized();
    else setSize (w, h);
}

PluginEditor::~PluginEditor()
{
    proc.onPresetChanged = nullptr;
    if (drawer != nullptr) drawer->detach();
    if (inner != nullptr)
    {
        inner->removeComponentListener (this);
    }
}

void PluginEditor::paint (juce::Graphics& g)
{
    const auto& p = ui::Palette::current();
    g.fillAll (p.panel);
    if (inner != nullptr) return;

    const auto notice = noticeWithout (proc.shaperBox());
    juce::AttributedString s;
    s.setLineSpacing (4.0f);
    s.append (notice.title + "\n\n", ui::type::face (17.0f, juce::Font::bold), p.text);
    s.append (notice.body, ui::type::face (13.0f), p.chipText);
    juce::TextLayout layout;
    layout.createLayout (s, 380.0f);
    layout.draw (g, getLocalBounds().toFloat().withSizeKeepingCentre (380.0f, layout.getHeight()));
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
