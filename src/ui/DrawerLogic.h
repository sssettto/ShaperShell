#pragma once
#include <juce_graphics/juce_graphics.h>
#include "core/ShellSettings.h"

namespace shapershell::ui
{
    // When the browser drawer opens and closes. It slides out over ShaperBox's left side when the
    // pointer rests on the window's left edge, and slides away when the pointer leaves it.
    // Positions are measured from the drawer's edge (see fromEdge); times in milliseconds.
    enum class HandlePart { None, Previous, Tab, Next };

    class DrawerLogic
    {
    public:
        static constexpr int kHandle = 16, kWidth = 300;

        static constexpr int kTabHeight = 80, kStepHeight = 22;
        static int tabTop (int height) { return (height - kTabHeight) / 2; }

        static HandlePart handlePartAt (int y, int height)
        {
            if (y < 0 || y >= height) return HandlePart::None;
            const int top = tabTop (height);
            if (y >= top && y < top + kTabHeight) return HandlePart::Tab;
            if (y >= top - kStepHeight && y < top) return HandlePart::Previous;
            if (y >= top + kTabHeight && y < top + kTabHeight + kStepHeight) return HandlePart::Next;
            return HandlePart::None;
        }

        // Geometry. The handle sits beside ShaperBox (the window is ShaperBox plus the handle);
        // the drawer's view is the panel plus the handle, sliding over ShaperBox from that side.
        static int windowWidthFor (int innerWidth, bool openBeside = false) { return innerWidth + kHandle + (openBeside ? kWidth : 0); }
        static int innerX (DrawerSide s, bool openBeside = false)
        {
            return s == DrawerSide::Left ? kHandle + (openBeside ? kWidth : 0) : 0;
        }
        static int drawerX (DrawerSide s, int windowWidth, float openAmount)
        {
            const int shown = juce::roundToInt (openAmount * (float) kWidth);
            return s == DrawerSide::Left ? shown - kWidth : windowWidth - kHandle - shown;
        }
        // A window position measured from the drawer's own edge (mirrored for the right side).
        static juce::Point<int> fromEdge (DrawerSide s, juce::Point<int> p, int windowWidth)
        {
            return s == DrawerSide::Left ? p : juce::Point<int> (windowWidth - 1 - p.x, p.y);
        }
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
                const auto part = handlePartAt (mouse.y, height);
                if (! armed || buttonDown || part == HandlePart::Previous || part == HandlePart::Next) { hotSince = -1; return; }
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
