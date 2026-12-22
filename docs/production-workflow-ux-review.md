# ShaperShell — production workflow UX review

## Overall assessment

ShaperShell should feel like an extension of ShaperBox that disappears when the producer starts editing.

During an active Ableton Live session, the priority is maintaining the musical loop, listening to changes and making decisions quickly. Every time the producer has to reposition a window, recover keyboard focus, find their previous bank or dismiss a dialog, attention moves away from the music.

**The biggest opportunity is reducing the interaction required to move between browsing and editing.** The existing functionality is already comprehensive.

This is a code-based walkthrough using the current implementation, the measured ShaperBox design reference and previous Ableton testing notes. It does not include a fresh hands-on session in Live. Host-specific behaviour and actual audition latency remain to be verified. All changes below are recommendations.

## 1. The plugin window getting wider

**Priority — Critical**

The [previous Ableton testing notes](gate-results.md#L64) explicitly identify the browser pushing ShaperBox off-screen.

The current source already uses an overlay drawer, which substantially addresses the original problem.

| Window state | Current implementation |
|---|---|
| Browser closed | ShaperBox width + 16 px |
| Browser open | ShaperBox width + 16 px |
| Browser content | 300 px overlay |
| Browser position | Left or right |
| Editor scale | Preserved |

Opening the current drawer should no longer increase the window width. However, the permanent 16 px addition can still cause problems when ShaperBox already occupies the available display width.

### Recommended behaviour

**Closed**

```text
┌──────────────────────────────────────────┐
│                                          │
│              SHAPERBOX                   │
│                                          │
│                                          │
└──────────────────────────────────────────┘
```

**Open**

```text
┌──────────────────────────────────────────┐
│ PRESETS      │                           │
│ Search       │                           │
│ Banks        │       SHAPERBOX           │
│              │                           │
│ Preset list  │                           │
│              │                           │
└──────────────────────────────────────────┘
```

The outer window should remain stationary throughout.

### Smallest improvement

- Keep the existing overlay architecture.
- When the additional 16 px would exceed the available display area, place the handle inside the editor boundary. Verify that it leaves essential controls accessible.
- Avoid automatically scaling down ShaperBox.
- Preserve the user's chosen window position and drawer side.
- Verify the result at every supported ShaperBox scale in Live.

A separate floating browser would create another window to manage, introduce additional focus transitions and make laptop use harder.

Relevant implementation — [DrawerLogic.h](../src/ui/DrawerLogic.h) and [PluginEditor.cpp](../src/plugin/PluginEditor.cpp).

## 2. Auditioning 50 presets in rapid succession

**Priority — High**

### Producer scenario

A drum loop is playing. I'm looking for an interesting rhythmic effect. I want to listen to a preset for a bar, move on, occasionally favourite something and continue.

### Current experience

ShaperShell already provides single-click loading, Up and Down navigation when the browser has focus, previous and next buttons in the footer and on the collapsed handle, random selection and automatic scrolling to the loaded preset.

The collapsed handle navigation is particularly valuable. It allows auditioning while watching the actual ShaperBox editor.

| Interaction | Problem |
|---|---|
| Clicking 50 individual rows | Continuous pointer movement and visual tracking |
| Using collapsed arrows | Small 16 × 22 px targets |
| Moving into ShaperBox | Browser can close and keyboard navigation may lose focus |
| Favouriting during audition | Requires locating the heart on the individual row |
| Reopening the browser | Potential interruption to the listening rhythm |
| Loading a broken preset | A dialog interrupts the sequence |

Each load reads the preset file, updates recent history, recalculates sections, lays out content and repaints. Profile the actual cost in Live before deciding whether optimisation is necessary.

### Recommended experience

```text
Select first preset
        ↓
Press ↓ repeatedly
        ↓
Press F occasionally
        ↓
Continue pressing ↓
        ↓
Edit the chosen preset
```

### Smallest improvements

- Add `F` to toggle the current favourite while the preset list has focus.
- Increase the vertical hit area of the collapsed navigation arrows without increasing window width.
- Keep the current preset visible and highlighted during keyboard navigation.
- Show loading failures inline where recovery is possible.
- Avoid rebuilding unchanged bank controls after every successful load.

Keep keyboard shortcuts local to the browser. Ableton's transport, editing shortcuts and MIDI workflow should remain unaffected.

**Success criterion** — I can audition all 50 presets and shortlist five without moving the mouse after selecting the first preset.

## 3. Finding a half-remembered preset

**Priority — High**

### Producer scenario

I remember a preset called something like *Dark Pulse*. It may have been in a particular bank, but I can't remember which one.

### Current experience

Global search covers imported banks, ShaperBox categories, community presets and user presets. The [current search implementation](../src/core/Catalog.cpp) uses a case-insensitive, contiguous substring match against the preset name.

| Search | Hypothetical preset | Current match |
|---|---|---|
| `dark` | Dark Pulse | Yes |
| `DARK` | Dark Pulse | Yes |
| `dark pul` | Dark Pulse | Yes |
| `pulse dark` | Dark Pulse | No |
| `drk pulse` | Dark Pulse | No |
| `biosphere pulse` | Pulse in BIOSPHERE | No, unless the phrase appears in the name |

### Friction

- The search field competes for width with four other header controls.
- Bank and category sections remain above the results while searching.
- Enter moves focus to the list without loading a result.
- Selecting a different bank clears the search.
- Search focus can keep the drawer open after the pointer leaves.

### Smallest improvements

1. Match individual search words in any order.
2. Include bank and category names in matching.
3. Collapse bank and category sections while a query is active.
4. Give the search field more width when focused.
5. Let Down move directly from search into the first result.
6. Let Escape clear the query and restore the previous browsing position.

Defer sophisticated fuzzy matching until real usage shows that word-based matching is insufficient. The key improvement is making results immediately visible.

## 4. Switching between preset banks

**Priority — High**

### Producer scenario

I'm comparing two banks. I audition several presets in one, switch to another, then return to the first.

### Current experience

The wrapping bank chips improve on ShaperBox's native bank presentation, particularly with larger collections. The bank controls, categories and presets share one scrollable viewport.

```text
┌──────────────────────┐
│ Search               │
├──────────────────────┤
│ Favourites   Recent  │
│                      │
│ BANKS                │
│ Bank A   Bank B      │
│ Bank C   Bank D      │
│ Bank E   Bank F      │
│                      │
│ SHAPERBOX            │
│ Categories...        │
│                      │
│ PRESETS              │
│ Preset 01            │
│ Preset 02            │
└──────────────────────┘
```

After scrolling through a long bank, the bank selector disappears above the visible area. Switching banks then involves scrolling back up, locating the bank, selecting it and potentially scrolling down again.

### Smallest improvement

Introduce a compact, persistent current-bank selector immediately below search.

```text
┌──────────────────────┐
│ Search presets       │
├──────────────────────┤
│ ‹  BIOSPHERE  50   › │
├──────────────────────┤
│ Aspen              ♡ │
│ Avalanche          ♡ │
│ Canopy             ♥ │
│ Cascade            ♡ │
│ ...                  │
└──────────────────────┘
```

Clicking the bank name reveals the existing wrapped chips. The chevrons step between banks.

- Remember the scroll position for each bank.
- Restore the previously selected row when returning.
- Avoid changing the sound simply because a different bank was selected.
- Make the distinction between the loaded preset and the currently browsed bank clear.

Reuse the existing chip components and chevron styling.

**Success criterion** — Switching to an adjacent bank takes one click regardless of how far down the preset list I have scrolled.

## 5. Importing a new bank

**Priority — Medium**

### Producer scenario

I've downloaded a preset collection. I want to hear it immediately in the context of the current project.

### Current experience

ShaperShell supports folder selection, folder drag-and-drop and multiple-bank imports. Import processing already runs in the background.

```text
Drag folder into browser
          ↓
Confirm bank name
          ↓
Wait for import
          ↓
Dismiss completion dialog
          ↓
Audition presets
```

The completion dialog is the main unnecessary interruption. The name prompt is also redundant whenever the folder already has a suitable name.

### Smallest improvements

- Use the folder name by default for drag-and-drop.
- Ask for a name when there is a conflict or an invalid name.
- Show progress inside the browser.
- Automatically display the imported bank.
- Replace the successful completion dialog with a temporary inline message.
- Retain detailed reporting for failed or partially successful imports.

Example inline message

> **BIOSPHERE imported** · 50 presets\
> Rename

Multiple-folder imports can retain their existing confirmation because the scope is larger.

**Success criterion** — Dropping a valid, uniquely named folder makes its presets available without any additional clicks.

## 6. Favouriting and revisiting presets

**Priority — High**

### Producer scenario

I've auditioned 50 presets and marked five candidates. I now want to compare those five repeatedly.

### Current experience

ShaperShell already provides persistent favourites across banks, hearts on individual rows, recently used presets, a dedicated Favourites collection and preset origin information.

When navigating with the keyboard or collapsed controls, favouriting requires returning to the list and locating the loaded row. The Favourites collection can also scroll out of view.

### ShaperBox convention

ShaperBox places a heart beside the current preset name and exposes a heart near its browser search controls.

### Smallest improvements

Add a heart to the existing current-preset footer.

```text
┌─────────────────────────────┐
│ ♡   ASPEN              ‹  › │
│ Revert    Save    Save as   │
└─────────────────────────────┘
```

Add a heart beside search to toggle the favourites view.

```text
┌─────────────────────────────┐
│ ♡  Search presets...      ⚙ │
└─────────────────────────────┘
```

- Support `F` while navigating the list.
- Return to the previous bank and position when leaving favourites.
- Keep the remaining list stable when removing a favourite.
- Preserve ShaperBox's heart icon and active-state treatment.

The producer should be able to shortlist sounds without leaving the listening workflow.

## 7. Editing a loaded preset in ShaperBox

**Priority — Critical**

### Producer scenario

I've found a preset I like. I want to adjust the envelope, change the mix, audition another preset and potentially return to my edited version.

### Current experience

The current drawer has a 250 ms hover-open delay, a 500 ms hover-close delay, immediate close logic when clicking into the exposed editor, an edited-state indicator, Revert, Save, Save as and a temporary Undo action after replacing an edited sound.

### Friction

**Accidental opening.** The entire vertical handle can trigger the drawer after a short hover, except over its navigation arrows. That creates a risk when reaching towards controls near the edge of ShaperBox.

**Covered editing controls.** An overlay preserves window width but temporarily covers part of the editor. If the desired control is underneath the drawer, the producer must dismiss it before editing.

**Unpredictable closing.** Moving between the list and editor can cause the drawer to disappear even when the producer intends to continue comparing presets. Search focus can produce the opposite behaviour, keeping the drawer open when the producer expects it to close.

**Recovering edits.** The existing Undo action expires after six seconds once its timer is active. Six seconds represents only three bars at 120 BPM in 4/4. A producer evaluating a newly loaded effect could easily miss that recovery window.

### Smallest improvements

- Limit automatic opening to the visible browser tab.
- Keep explicit clicking available for immediate opening.
- Support Escape to dismiss the browser when search is empty.
- Ensure clicking an exposed ShaperBox control both dismisses the browser and performs the intended edit.
- Preserve browsing position and search state across ordinary drawer dismissal.
- Retain the previous edited sound until another edited sound supersedes it. Keep a less intrusive recovery action available after the initial notification disappears.

Producers frequently make valuable adjustments before deciding whether to commit to a preset. Avoid confirmation dialogs every time a modified preset is replaced because they would interrupt rapid auditioning.

## 8. Working on a laptop

**Priority — Critical**

Limited screen space makes every persistent control more expensive. The existing drawer is 300 px wide, with a 44 px header, 64 px footer and 24 px preset rows.

At a hypothetical 600 px editor height, the layout budget is as follows.

| Element | Height or capacity |
|---|---:|
| Header | 44 px |
| Footer | 64 px |
| Available scrolling area | 492 px |
| Preset list heading | 32 px |
| Maximum complete preset rows before bank controls | 19 |

Every additional 120 px of bank and category controls consumes the equivalent of five preset rows. The main space problem inside the current drawer is the amount of navigation content competing with presets.

### Recommended compact arrangement

```text
┌──────────────────────────────┐
│ ♡  Search presets...     ⚙ × │
├──────────────────────────────┤
│ ‹   BIOSPHERE · 50       ›   │
├──────────────────────────────┤
│ ASPEN                      ♡ │
│ AVALANCHE                  ♡ │
│ BAMBOO                     ♥ │
│ CANOPY                     ♡ │
│ CASCADE                    ♡ │
│ CLOUD                      ♡ │
│ CRYSTAL                    ♡ │
│ DRIFT                      ♥ │
│ FOREST                     ♡ │
│ FROST                      ♡ │
│ GLACIER                    ♡ │
│ ...                          │
├──────────────────────────────┤
│ ♥   DRIFT               ‹  › │
│ Revert    Save     Save as   │
└──────────────────────────────┘
```

*Illustrative layout concept.*

Bank management, imports, categories and collection selection remain accessible through the bank selector or existing menus.

Retain the existing font size and row height. Making everything smaller would reduce readability and increase trackpad targeting errors.

## 9. Comparison with ShaperBox

The [ShaperBox design reference](shaperbox-design-system.md#L111) provides a basis for comparing the two interfaces.

| Convention | ShaperBox | ShaperShell | Recommendation |
|---|---|---|---|
| Browser presentation | Within existing editor bounds | Overlay with external handle | Preserve editor footprint |
| Current preset | Central preset well | Footer | Adopt familiar control ordering |
| Favourite | Heart beside preset name | Heart on list rows | Add current-preset heart |
| Navigation | Paired chevrons | Footer and handle arrows | Retain both |
| Bank selection | Filter chips | Wrapping chips | Keep wrapping |
| Search | Prominent near results | Fixed but crowded header | Give more width |
| Results | Dedicated results area | Shared scrolling region | Prioritise results |
| Close | Explicit close control | Collapse control and hover | Make dismissal predictable |
| Preset characteristics | Coloured Shaper indicators | Primarily textual | Consider later |

### Visual consistency

Retain the charcoal backgrounds, ShaperBox-derived text colours, existing typography, rounded filter chips, heart and chevron iconography, established accent colours and minimal separators.

Most of the improvements can be achieved through positioning, visibility, focus handling and state preservation. There is no need for a new visual identity.

## 10. Recommended implementation priorities

Ordered by likely production benefit relative to the scope of the change.

| Rank | Change | Impact | Estimated scope |
|---:|---|---|---|
| 1 | Guarantee the editor fits without additional window width | Critical | Small–medium |
| 2 | Preserve browsing context across drawer dismissal | High | Small |
| 3 | Add a current-preset heart and `F` shortcut | High | Small |
| 4 | Hide navigation sections during search | High | Small |
| 5 | Make drawer opening and dismissal predictable | High | Small |
| 6 | Add persistent bank navigation | High | Medium |
| 7 | Remember scroll position per bank | High | Small–medium |
| 8 | Improve recovery of previously edited sounds | High | Small–medium |
| 9 | Remove successful import dialogs | Medium | Small |
| 10 | Support unordered search words and bank names | Medium | Small |
| 11 | Profile rapid preset loading in Ableton | Medium | Investigation |

## What to leave alone

- The embedded ShaperBox editor.
- The underlying sound and preset-loading architecture.
- The existing bank file format.
- The overall drawer concept.
- The current colour palette.
- The wrapping bank chips.
- The existing favourites and recent-history model.

## Final recommendation

Make the next iteration a focused usability pass with three objectives.

1. **Keep ShaperBox completely usable on a laptop.** Opening the browser must never move, enlarge or rescale the editor.
2. **Make auditioning and shortlisting continuous.** The producer should be able to navigate, favourite and compare sounds with minimal pointer movement.
3. **Preserve context.** Returning from editing, searching or switching banks should feel like picking up exactly where you left off.
