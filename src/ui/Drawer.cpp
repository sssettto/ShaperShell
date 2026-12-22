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

    const auto handle = handleArea();
    const int top = (getHeight() - 80) / 2;
    for (auto part : { HandlePart::Previous, HandlePart::Next })
    {
        const bool previous = part == HandlePart::Previous;
        const float y = (float) (previous ? top - 11 : top + 91);
        const float x = (float) handle.getCentreX();
        const float direction = previous ? -1.0f : 1.0f;
        juce::Path arrow;
        arrow.startNewSubPath (x - 3, y - 2 * direction);
        arrow.lineTo (x, y + 2 * direction);
        arrow.lineTo (x + 3, y - 2 * direction);
        g.setColour (hoverPart == part ? p.accent : p.text);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
    }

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

juce::String Drawer::getTooltip()
{
    const auto p = getMouseXYRelative();
    if (! handleArea().contains (p)) return {};
    switch (DrawerLogic::handlePartAt (p.y, getHeight()))
    {
        case HandlePart::Previous: return "Previous preset";
        case HandlePart::Next: return "Next preset";
        case HandlePart::Tab:
        case HandlePart::None: return browser->currentDescription();
    }
    return {};
}

void Drawer::mouseUp (const juce::MouseEvent& e)
{
    if (! handleArea().contains (e.getPosition()) || e.mouseWasDraggedSinceMouseDown()
        || ! e.mods.isLeftButtonDown()) return;
    const auto part = DrawerLogic::handlePartAt (e.y, getHeight());
    if (part == HandlePart::Previous) browser->step (-1);
    else if (part == HandlePart::Next) browser->step (1);
    else logic.isOpen() ? logic.close() : logic.open();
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
    const auto local = getMouseXYRelative();
    const auto part = handleArea().contains (local) ? DrawerLogic::handlePartAt (local.y, getHeight()) : HandlePart::None;
    if (hot != edgeHot || part != hoverPart)
    {
        edgeHot = hot;
        hoverPart = part;
        repaint (handleArea());
    }
    if (logic.isOpen() != wasOpen)
    {
        browser->setDrawerOpen (logic.isOpen());
        wasOpen = logic.isOpen();
    }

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
