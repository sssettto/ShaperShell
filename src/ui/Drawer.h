#pragma once
#include "BrowserPanel.h"
#include "DrawerLogic.h"

namespace shapershell::ui
{
    // The browser as a drawer over ShaperBox's left side. ShaperBox's editor is a native view,
    // which would cover anything drawn in the plugin window itself, so the drawer sits on its
    // own native view on top (added to the desktop inside the window's view). Closed, only a
    // 5 px handle on the window's left edge shows. The window stays exactly ShaperBox's size.
    class Drawer : public juce::Component,
                   public juce::FileDragAndDropTarget,
                   private juce::Timer
    {
    public:
        Drawer (juce::Component& window, std::unique_ptr<BrowserPanel>);
        ~Drawer() override;

        BrowserPanel& panel() { return *browser; }
        void windowChanged();   // the plugin window was resized, or got or lost its native view
        void detach();
        void setOpen (bool o) { o ? logic.open() : logic.close(); }

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;

        bool isInterestedInFileDrag (const juce::StringArray& f) override { return browser->isInterestedInFileDrag (f); }
        void fileDragEnter (const juce::StringArray&, int, int) override { logic.open(); }
        void filesDropped (const juce::StringArray& f, int x, int y) override { browser->filesDropped (f, x, y); }

    private:
        void timerCallback() override;
        juce::Component& window;
        std::unique_ptr<BrowserPanel> browser;
        DrawerLogic logic;
        float x = -(float) DrawerLogic::kWidth;
        int ticks = 0;
        bool edgeHot = false;
    };
}
