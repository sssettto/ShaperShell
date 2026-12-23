#include "Drawer.h"
#include "Palette.h"
#include "BrowserGeometry.h"

namespace shapershell::ui
{
Drawer::Drawer (juce::Component& w, std::unique_ptr<BrowserPanel> b, bool sitsBeside)
    : window (w), beside (sitsBeside), browser (std::move (b))
{
    addAndMakeVisible (*browser);
    tooltip.setOpaque (false);
    tooltip.setInterceptsMouseClicks (false, false);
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
    if (beside)
    {
        place();
        return;
    }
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
    const auto& p = Palette::current();
    const bool left = side() == DrawerSide::Left;
    const auto rail = handleArea();
    g.setColour (p.bar);
    g.fillRect (rail);
    g.setColour (p.background);
    g.fillRect (left ? rail.withTrimmedLeft (rail.getWidth() - 1) : rail.withWidth (1));

    // One segmented control. The paint and the hit test share the same boundaries.
    const auto tab = rail.withY (DrawerLogic::tabTop (getHeight())).withHeight (DrawerLogic::kTabHeight);
    const auto group = tab.expanded (0, DrawerLogic::kStepHeight).reduced (1, 0);
    g.setColour (p.chip);
    g.fillRoundedRectangle (group.toFloat(), kControlRadius);
    for (auto part : { HandlePart::Previous, HandlePart::Next })
    {
        const bool previous = part == HandlePart::Previous;
        const auto step = group.withY (previous ? group.getY() : tab.getBottom()).withHeight (DrawerLogic::kStepHeight);
        const bool hot = hoverPart == part;
        if (hot)
        {
            g.setColour (p.button);
            g.fillRoundedRectangle (step.toFloat(), kControlRadius);
        }
        juce::Graphics::ScopedSaveState state (g);
        g.addTransform (juce::AffineTransform::scale (0.8f).translated (step.toFloat().getCentre()));
        g.setColour (hot ? p.text : p.textDim);
        drawChevron (g, {}, (previous ? -1.0f : 1.0f) * juce::MathConstants<float>::halfPi);
    }

    g.setColour (p.bar);
    g.fillRect (tab.expanded (0, 1));
    g.setColour (edgeHot ? p.thumb : p.button);
    g.fillRect (tab.reduced (1, 0));
    const bool pointsRight = left != logic.isOpen();
    g.setColour (p.accent);
    drawChevron (g, { (float) tab.getCentreX(), (float) tab.getY() + 11.0f },
                 pointsRight ? 0.0f : juce::MathConstants<float>::pi);

    juce::Graphics::ScopedSaveState state (g);
    g.addTransform (juce::AffineTransform::rotation ((left ? -1.0f : 1.0f) * juce::MathConstants<float>::halfPi)
                        .translated ((float) tab.getCentreX(), (float) tab.getCentreY() + 8.0f));
    g.setColour (edgeHot ? juce::Colours::white : p.groupText);
    g.setFont (type::face (9.0f, juce::Font::bold).withExtraKerningFactor (0.04f));
    g.drawText ("PRESETS", -30, -7, 60, 14, juce::Justification::centred);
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
    if (! handleArea().contains (e.getMouseDownPosition())
        || DrawerLogic::handlePartAt (e.getMouseDownY(), getHeight()) != part) return;
    if (part == HandlePart::Previous) browser->step (-1);
    else if (part == HandlePart::Next) browser->step (1);
    else logic.isOpen() ? logic.close() : logic.open();
}

void Drawer::timerCallback()
{
    if (! beside)
    {
        if (! isOnDesktop())
        {
            if (window.getPeer() != nullptr && window.isShowing()) windowChanged();
            return;
        }
        const auto mouse = DrawerLogic::fromEdge (side(), window.getLocalPoint (nullptr, juce::Desktop::getMousePosition()), window.getWidth());
        logic.update (juce::Time::getMillisecondCounterHiRes(), mouse, getHeight(),
                      host::anyMouseButtonDown(), browser->isBusy(), browser->isTyping());
    }

    const auto local = getMouseXYRelative();
    const auto part = handleArea().contains (local) ? DrawerLogic::handlePartAt (local.y, getHeight()) : HandlePart::None;
    const bool hot = part == HandlePart::Tab;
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
    if (beside)
    {
        if (amount == target) return;
        amount = target;
        if (onRoomChanged) onRoomChanged();
        place();
        repaint();
        return;
    }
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
