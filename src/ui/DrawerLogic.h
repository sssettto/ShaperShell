#pragma once
#include <juce_graphics/juce_graphics.h>

namespace shapershell::ui
{
    // When the browser drawer opens and closes. It slides out over ShaperBox's left side when the
    // pointer rests on the window's left edge, and slides away when the pointer leaves it.
    // Positions are in the plugin window's coordinates; times in milliseconds.
    class DrawerLogic
    {
    public:
        static constexpr int kHandle = 5, kWidth = 300;
        static constexpr double kOpenDelayMs = 250, kCloseDelayMs = 500;

        bool isOpen() const { return openNow; }
        void open()  { openNow = true; awaySince = -1; }
        void close() { openNow = false; hotSince = -1; armed = false; }

        // buttonDown: any mouse button held. hold: a menu, dialog or folder chooser is up.
        // typing: the search box has the keyboard.
        void update (double now, juce::Point<int> mouse, int height, bool buttonDown, bool hold, bool typing)
        {
            const bool inHeight = mouse.y >= 0 && mouse.y < height;
            if (! openNow)
            {
                const bool onEdge = inHeight && mouse.x >= 0 && mouse.x < kHandle;
                if (! onEdge) { armed = true; hotSince = -1; return; }
                if (! armed || buttonDown) { hotSince = -1; return; }
                if (hotSince < 0) hotSince = now;
                else if (now - hotSince >= kOpenDelayMs) open();
                return;
            }
            const bool onDrawer = inHeight && mouse.x >= 0 && mouse.x < kWidth + kHandle;
            const bool onShaperBox = inHeight && mouse.x >= kWidth + kHandle;
            if (hold || onDrawer) { awaySince = -1; return; }
            if (buttonDown && onShaperBox) { close(); return; }
            if (typing) { awaySince = -1; return; }
            if (awaySince < 0) awaySince = now;
            else if (now - awaySince >= kCloseDelayMs) close();
        }

    private:
        bool openNow = false, armed = true;
        double hotSince = -1, awaySince = -1;
    };
}
