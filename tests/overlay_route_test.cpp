#include <catch2/catch_test_macros.hpp>
#include "host/OverlayRoute.h"

using namespace shapershell::host;
using E = OverlayEvent;
using R = OverlayRoute;

TEST_CASE("pointer movement over the drawer goes to the drawer, never to ShaperBox underneath")
{
    OverlayRouter r;
    REQUIRE (r.route (E::Moved, true, true, false) == R::ToOverlay);
    REQUIRE (r.route (E::Moved, true, false, false) == R::ToOverlay);
    REQUIRE (r.route (E::Moved, false, false, false) == R::Pass);
}

TEST_CASE("ShaperBox's enter and cursor events are held back inside the drawer")
{
    OverlayRouter r;
    REQUIRE (r.route (E::Entered, true, false, false) == R::Drop);
    REQUIRE (r.route (E::CursorUpdate, true, false, false) == R::Drop);
    REQUIRE (r.route (E::Entered, true, false, true) == R::Pass);     // the drawer's own tracking
    REQUIRE (r.route (E::Exited, true, false, false) == R::Pass);     // ShaperBox may clear its hover
    REQUIRE (r.route (E::Entered, false, false, false) == R::Pass);
}

TEST_CASE("a click in the drawer, and the drag that follows, belong to the drawer")
{
    OverlayRouter r;
    REQUIRE (r.route (E::Down, true, true, false) == R::Pass);        // AppKit already sends it to the drawer
    REQUIRE (r.route (E::Dragged, false, false, false) == R::Pass);
    REQUIRE (r.route (E::Up, false, false, false) == R::Pass);

    REQUIRE (r.route (E::Down, true, false, false) == R::ToOverlay);  // would have reached ShaperBox
    REQUIRE (r.route (E::Dragged, false, false, false) == R::ToOverlay);
    REQUIRE (r.route (E::Up, false, false, false) == R::ToOverlay);
    REQUIRE (r.route (E::Dragged, false, false, false) == R::Pass);   // the drag ended

    REQUIRE (r.route (E::Down, false, false, false) == R::Pass);      // a click on ShaperBox stays there
}

TEST_CASE("scrolling over the drawer scrolls the drawer")
{
    OverlayRouter r;
    REQUIRE (r.route (E::Scroll, true, false, false) == R::ToOverlay);
    REQUIRE (r.route (E::Scroll, true, true, false) == R::Pass);
    REQUIRE (r.route (E::Scroll, false, false, false) == R::Pass);
}
