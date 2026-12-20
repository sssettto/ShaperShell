#include "Drawer.h"
#include "Palette.h"

namespace shapershell::ui
{
Drawer::Drawer (juce::Component& w, std::unique_ptr<BrowserPanel> b) : window (w), browser (std::move (b))
{
    addAndMakeVisible (*browser);
    browser->onCloseRequested = [this] { logic.close(); };
    startTimerHz (60);
}

Drawer::~Drawer()
{
    stopTimer();
    detach();
}

void Drawer::detach()
{
    events.stop();
    if (isOnDesktop()) removeFromDesktop();
}

void Drawer::place()
{
    setBounds (DrawerLogic::drawerX (side(), window.getWidth(), amount), 0,
               DrawerLogic::kWidth + DrawerLogic::kHandle, juce::jmax (100, window.getHeight()));
}

void Drawer::windowChanged()
{
    auto* peer = window.getPeer();
    if (peer == nullptr) { detach(); return; }
    if (! isOnDesktop())
    {
        setVisible (true);
        addToDesktop (0, peer->getNativeHandle());
        events.start (*this);
    }
    place();
    resized();
    repaint();
    host::keepOnTop (*this);
}

juce::Rectangle<int> Drawer::handleArea() const
{
    auto r = getLocalBounds();
    return side() == DrawerSide::Left ? r.removeFromRight (DrawerLogic::kHandle) : r.removeFromLeft (DrawerLogic::kHandle);
}

void Drawer::resized()
{
    auto r = getLocalBounds();
    if (side() == DrawerSide::Left) r.removeFromRight (DrawerLogic::kHandle);
    else r.removeFromLeft (DrawerLogic::kHandle);
    browser->setBounds (r);
}

void Drawer::paint (juce::Graphics& g)
{
    auto& p = Palette::current();
    const bool left = side() == DrawerSide::Left;
    auto h = handleArea();
    g.setColour (p.bar);
    g.fillRect (h);

    // a thin orange line down the whole edge, on the side facing ShaperBox
    auto line = left ? h.removeFromRight (3) : h.removeFromLeft (3);
    g.setColour (p.accent.withAlpha (edgeHot || logic.isOpen() ? 0.9f : 0.6f));
    g.fillRect (line);

    // the pull tab, halfway down, with a chevron pointing the way the drawer will move
    auto tab = handleArea().withSizeKeepingCentre (DrawerLogic::kHandle, 80).toFloat();
    g.setColour (edgeHot ? p.accent.brighter (0.25f) : p.accent);
    g.fillRoundedRectangle (tab, 6.0f);
    const bool pointsRight = left != logic.isOpen();
    const auto c = tab.getCentre();
    juce::Path chevron;
    const float d = pointsRight ? 2.5f : -2.5f;
    chevron.startNewSubPath (c.x - d, c.y - 5.0f);
    chevron.lineTo (c.x + d, c.y);
    chevron.lineTo (c.x - d, c.y + 5.0f);
    g.setColour (p.bar);
    g.strokePath (chevron, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void Drawer::mouseUp (const juce::MouseEvent& e)
{
    if (handleArea().contains (e.getPosition()))   // a click on the handle opens or closes it at once
        logic.isOpen() ? logic.close() : logic.open();
}

void Drawer::timerCallback()
{
    if (! isOnDesktop())
    {
        if (window.getPeer() != nullptr && window.isShowing()) windowChanged();
        return;
    }
    const auto mouse = DrawerLogic::fromEdge (side(), window.getLocalPoint (nullptr, juce::Desktop::getMousePosition()),
                                              window.getWidth());
    logic.update (juce::Time::getMillisecondCounterHiRes(), mouse, window.getHeight(),
                  host::anyMouseButtonDown(), browser->isBusy(), browser->isTyping());

    const bool hot = mouse.x >= 0 && mouse.x < DrawerLogic::kHandle && mouse.y >= 0 && mouse.y < window.getHeight();
    if (hot != edgeHot) { edgeHot = hot; repaint (handleArea()); }

    const float target = logic.isOpen() ? 1.0f : 0.0f;
    if (std::abs (target - amount) > 0.001f)
    {
        amount += (target - amount) * 0.35f;
        if (std::abs (target - amount) < 0.004f) amount = target;
        place();
        repaint (handleArea());
    }
    if (++ticks % 30 == 0) host::keepOnTop (*this);   // ShaperBox's view can appear after ours
}
}
