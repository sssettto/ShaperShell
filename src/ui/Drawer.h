#pragma once
#include "BrowserPanel.h"
#include "DrawerLogic.h"
#include "host/NativeOverlay.h"

namespace shapershell::ui
{
    // The browser as a drawer over ShaperBox's editor, from the left or right (a setting).
    // Closed, only a 16 px handle with a pull tab shows, beside ShaperBox. ShaperBox's
    // editor is a native view that would cover anything drawn in the plugin window itself, so
    // the drawer sits on its own native view on top, and an event filter keeps the mouse
    // events over it away from ShaperBox.
    // Beside mode (Windows) needs none of that: the window grows to make room for the drawer,
    // which is an ordinary part of it. It opens and closes only by clicking the tab, so the
    // window never changes size just because the pointer passed by.
    class Drawer : public juce::Component,
                   public juce::FileDragAndDropTarget,
                   public juce::TooltipClient,
                   private juce::Timer
    {
    public:
       #if JUCE_MAC
        static constexpr bool kBesideByDefault = false;
       #else
        static constexpr bool kBesideByDefault = true;
       #endif
        Drawer (juce::Component& window, std::unique_ptr<BrowserPanel>, bool sitsBeside = kBesideByDefault);
        ~Drawer() override;

        BrowserPanel& panel() { return *browser; }
        DrawerSide side() const { return browser->settings().drawerSide(); }
        void windowChanged();   // the plugin window was resized, got or lost its native view, or the side changed
        void detach();
        bool isBeside() const { return beside; }
        bool isOpenBeside() const { return beside && amount > 0.0f; }   // the window needs room for it
        std::function<void()> onRoomChanged;
        void setOpen (bool o) { o ? logic.open() : logic.close(); }

        juce::String getTooltip() override;
        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;

        bool isInterestedInFileDrag (const juce::StringArray& f) override { return browser->isInterestedInFileDrag (f); }
        void fileDragEnter (const juce::StringArray& files, int x, int y) override
        {
            logic.open();
            browser->fileDragEnter (files, x, y);
        }
        void fileDragExit (const juce::StringArray& files) override { browser->fileDragExit (files); }
        void filesDropped (const juce::StringArray& f, int x, int y) override { browser->filesDropped (f, x, y); }

    private:
        void timerCallback() override;
        juce::Rectangle<int> handleArea() const;
        void place();
        juce::Component& window;
        const bool beside;
        std::unique_ptr<BrowserPanel> browser;
        DrawerLogic logic;
        host::OverlayEventFilter events;
        float amount = 0.0f;   // 0 closed .. 1 open
        int ticks = 0;
        bool edgeHot = false, wasOpen = false;
        HandlePart hoverPart = HandlePart::None;
        juce::TooltipWindow tooltip { browser.get(), 600 };
    };
}
