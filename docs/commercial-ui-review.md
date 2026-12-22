# ShaperShell commercial UI review

**Release recommendation — revise the browser hierarchy before shipping.** In the Studio view, the first thing I see is Import. The next thing I see is a cluster of library controls. The three sounds I can audition come third. That order makes sense for setting up a library once. It works poorly for the repeated task of finding a sound while a track plays.

I reviewed the local Studio capture (`bank-final.png`, three presets, none loaded) against the [ShaperBox measurements](shaperbox-design-system.md). The [existing fidelity audit](ui-fidelity-audit.md) documents the full drawer in the larger All collection. I couldn't verify that the local capture matches the intended attachment. This is a visual review. Hover, keyboard focus and playback behaviour remain untested.

## 1. High priority — Make the drawer belong to the editor

The full-window capture documented in the audit shows the drawer covering the left ends of the ShaperBox header and module chain. Its search toolbar starts a second horizontal layout, and the bottom save strip ends it. Together those edges make the drawer look like a separate utility laid over the instrument. Matching the background colour more closely would leave that impression intact.

Keep the global header and chain visually continuous. Align the browser with the workspace below them and the existing lower boundary. Check both drawer positions at the smallest supported editor size. The important test is whether opening the browser leaves the same global controls visible in the same places.

## 2. High priority — Give the strongest accent to the current selection

The solid orange **Import** button outweighs the fine orange outline around **Studio 3**. A second **+ Import a bank** control sits just below it. Both open the same folder chooser. The duplication suggests two different import scopes and makes an occasional task look like the main action.

Keep the contextual import action under Banks and the folder drop behaviour. Remove the duplicate toolbar button. Preserve the orange selection outline. With the solid button gone, the outline can identify the active bank without getting brighter or thicker.

## 3. High priority — Separate places, counts and commands

**Favourites 0**, **Recently used 0**, **All 3**, **Studio 3**, **+ Import a bank** and **+ New bank** share much the same capsule shape and text weight. **Community 0** and **Your presets 0** switch to outlines without an obvious explanation. A user has to read every label to know which controls will change the list and which will open a workflow.

This is the strongest web-dashboard cue. ShaperBox itself uses rounded bank selectors. The problem is how many different meanings the shell gives them. Reserve selectors for destinations, group creation and import separately, and give counts less emphasis than names. Keep the counts available, especially when a search spans banks.

The repeated group heading, pill row and plus-prefixed action pattern is also what feels templated or AI-generated here. It is an impression of the layout, not evidence of how it was made.

## 4. High priority — Restore a stable scan line for preset names

In the Studio capture, **Soft pulse** starts farther left than **Tape throw** and **Wide sweep** because it has one module dot instead of two. With a long bank, the eye has to reacquire the start of each name. The packed dots also lose a useful ShaperBox convention. In the original browser, a module has a consistent horizontal position across rows.

Give all names one left edge. Preserve fixed module positions where the drawer width allows. If that leaves too little room for names, keep a compact dot area of constant width and prioritise readable names. Test with one module, many modules and long names in consecutive rows.

**Studio · 3 presets** also reads at nearly the same weight as the results. ShaperBox uses a bright heading and quieter result text. Establish that distinction while keeping the names legible at normal DAW scale.

## 5. Medium priority — Reduce the visual weight of the save strip

In the **No preset loaded** state, three equal-width bevel-edged rectangles occupy the entire bottom row. **Revert** and **Save** are disabled, yet their filled backgrounds still frame a large part of the footer. **Save as…** looks available. This is the area that most resembles a stock JUCE dialog. The impression comes from the equal sizing, borders and persistent button faces, regardless of how they were drawn.

Keep the previous and next arrows beside the loaded preset name. Make that line the anchor of the footer. Reduce the framing of unavailable commands. If Save as… captures the current editor settings without a loaded preset, make that clear in its tooltip. Preserve the distinction between the bank being browsed and the sound currently loaded.

## 6. Lower priority — Resolve the remaining control inconsistencies

The square, dark inset search field, rounded Import button, bare refresh and gear icons, and double chevron compete in a single short row. The list header repeats the inconsistency with a boxed ellipsis beside a bare die. The die has a built-in outline, so adding another box around it would only add clutter.

After removing the duplicate Import button, align the search text and icon centres optically. Give the ellipsis and die comparable visual weight and hit areas. Keep collapse visually separate from commands that operate on the library. Check these details at actual size before spending time on small palette differences.

## Preserve

- **Search all presets** states its scope clearly. Keep it visible even when a single bank is selected.
- **The dark, uninterrupted result area** lets the names and module colours carry the information. The empty space below three results needs no illustration, texture or extra dividers.
- **The coloured module dots** connect the browser to the editor and help users recognise a processing combination before auditioning it.
- **The outlined active bank and wrapping bank names** support real libraries. Preserve full names when narrowing the drawer.
- **The die beside the current collection** puts random auditioning near the sounds it affects. Keep that proximity.

The first review after revision should use both the three-preset Studio bank and a populated All view. In each, a user should be able to identify the current collection, scan the next few sounds and locate the loaded preset before any library-management action draws attention.
