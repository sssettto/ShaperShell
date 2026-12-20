#include "Drawer.h"
#include "Palette.h"
#include "host/NativeOverlay.h"

namespace shapershell::ui
{
Drawer::Drawer (juce::Component& w, std::unique_ptr<BrowserPanel> b) : window (w), browser (std::move (b))
{
    addAndMakeVisible (*browser);
    browser->onCloseRequested = [this] { logic.close(); };
    setOpaque (false);
    startTimerHz (60);
}

Drawer::~Drawer()
{
    stopTimer();
    detach();
}

void Drawer::detach()
{
    if (isOnDesktop()) removeFromDesktop();
}

void Drawer::windowChanged()
{
    auto* peer = window.getPeer();
    if (peer == nullptr) { detach(); return; }
    if (! isOnDesktop())
    {
        setVisible (true);
        addToDesktop (0, peer->getNativeHandle());
    }
    setBounds (juce::roundToInt (x), 0, DrawerLogic::kWidth + DrawerLogic::kHandle, juce::jmax (100, window.getHeight()));
    host::keepOnTop (*this);
}

void Drawer::resized()
{
    browser->setBounds (0, 0, DrawerLogic::kWidth, getHeight());
}

void Drawer::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    auto handle = getLocalBounds().removeFromRight (DrawerLogic::kHandle);
    g.setColour (p.panel.withAlpha (logic.isOpen() ? 1.0f : 0.85f));
    g.fillRect (handle);
    g.setColour (edgeHot || logic.isOpen() ? p.accent : p.textFaint);
    g.fillRoundedRectangle (handle.withSizeKeepingCentre (2, 44).toFloat(), 1.0f);
}

void Drawer::mouseUp (const juce::MouseEvent& e)
{
    if (e.x >= DrawerLogic::kWidth)   // a click on the handle opens or closes it at once
        logic.isOpen() ? logic.close() : logic.open();
}

void Drawer::timerCallback()
{
    if (! isOnDesktop())
    {
        if (window.getPeer() != nullptr && window.isShowing()) windowChanged();
        return;
    }
    const auto mouse = window.getLocalPoint (nullptr, juce::Desktop::getMousePosition());
    logic.update (juce::Time::getMillisecondCounterHiRes(), mouse, window.getHeight(),
                  host::anyMouseButtonDown(), browser->isBusy(), browser->isTyping());

    const bool hot = mouse.x >= 0 && mouse.x < DrawerLogic::kHandle && mouse.y >= 0 && mouse.y < window.getHeight();
    if (hot != edgeHot) { edgeHot = hot; repaint(); }

    const float target = logic.isOpen() ? 0.0f : -(float) DrawerLogic::kWidth;
    if (std::abs (target - x) > 0.5f)
    {
        x += (target - x) * 0.35f;
        if (std::abs (target - x) < 1.0f) x = target;
        setTopLeftPosition (juce::roundToInt (x), 0);
        repaint();
    }
    if (++ticks % 30 == 0) host::keepOnTop (*this);   // ShaperBox's view can appear after ours
}
}
