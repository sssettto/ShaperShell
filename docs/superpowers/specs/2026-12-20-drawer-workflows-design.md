# Drawer workflows: browse, tweak, build

Date: 2026-12-20. Builds on `2026-12-20-shaperbox-shell-design.md` (the drawer, banks, favourites).

## Intent

Make ShaperBox inside ShaperShell as easy to use as possible for three kinds of people, with one drawer for all of them:

- **Browsers** click through presets and do nothing more.
- **Tweakers** load a preset, change it, and want to keep the result.
- **Builders** make their own banks, mostly by designing presets one by one, sometimes by gathering existing presets from other banks and ShaperBox's library.

ShaperShell will be shared with other ShaperBox owners, so everything must be findable by someone who has never seen it: visible controls, tooltips, no feature that only exists behind a right-click or a shortcut.

## Goals

1. Browsing works without opening the drawer.
2. A stranger opening the drawer for the first time knows what it is and how to get banks in.
3. Tweaking is safe: you can see that you've changed something, keep it, or go back.
4. Saving into your own banks, including a new one, is obvious.
5. Presets can be renamed, duplicated, copied, moved, reordered and trashed.
6. A new preset can be started from ShaperBox's default sound, inside a bank.
7. Presets can be gathered into a bank by dragging.

## Non-goals

- Writing to ShaperBox's own library (its user presets, favourites). ShaperShell only reads it; ShaperBox's own Save still does that.
- Themes (dropped 2026-12-20).
- Separate UIs, tabs, or modes per kind of user.

## Anti-goals (fails if any happens)

- The drawer gets so busy that someone who only browses finds it harder than before.
- A tweak is lost without warning (e.g. Save overwrites a preset the user didn't mean to change, or a bought preset is changed in place).
- A favourite or recent entry silently disappears because its preset was edited, renamed or moved.
- Anything works only by right-click, drag, or keyboard.

## Approaches considered

- **A. One drawer, actions where they're needed (chosen).** The current layout stays; each tool appears where it applies. Nobody picks a mode. Cost: footer and rows get busier in a 300 px drawer, so space needs care.
- B. Tabs per user (Browse / Edit / Build). Clean per tab, but strangers must know which tab they need and real work crosses tabs constantly.
- C. A Simple / Full switch. Calmest for browsers, but hides the rest behind a switch strangers won't find.

The user chose A: "We should not have separate UIs for the different kinds of users."

## Design

### 1. Browsing without the drawer, and first run

- **Handle arrows.** The 16 px handle beside ShaperBox gets a small ▲ above and ▼ below the orange pull tab: previous / next preset in the list the drawer last showed (same as the footer arrows). Hovering the handle shows the current preset's name and its bank as a tooltip. *(Our call: the handle is 16 px wide, so the name can't be shown on it; the tooltip carries it.)*
- **Opening the drawer** scrolls the current preset into view and highlights it.
- **Empty state.** With no banks imported, the Banks section shows a short note: what the drawer is, "drag a folder of presets here or click Import". ShaperBox's own presets still show below.
- **Tooltips** on every icon (refresh, import, settings, close, dice, heart, arrows, ⋯).

### 2. Tweaking

- **Edited marker.** When ShaperBox's sound differs from the loaded preset, the footer shows the name with a dot and "edited". Detection: compare ShaperBox's current state to the state that was loaded, a few times a second on the message thread. The builder must check what ShaperBox stores in its state besides the sound (e.g. which module tab is open, editor size); if such things change the bytes, compare the decoded ValueTree with those properties ignored. Parameter changes from host automation count as edits.
- **Footer buttons:** `Save`, `Save as…`, `Revert`. Save and Revert are enabled only while edited.
  - **Save** updates the preset in place only when it's in a bank the user made in ShaperShell. In an **imported bank** (usually a bought pack) and for ShaperBox-library presets, Save behaves as Save as…, so the original sound is never overwritten. *(User's choice, 2026-12-20: "Protect imported banks".)* Each bank records whether it was imported or made here; banks that exist today were all imported. Renaming, reordering, moving and trashing presets in imported banks is allowed (it doesn't change a sound; trash asks first). *(Our call.)*
  - **Save as…** is today's Save to bank: pick a bank or New bank…, then a name. While a bank is being viewed, that bank is listed first and preselected.
  - **Revert** reloads the loaded preset's state.
- **Loading another preset while edited** just loads it (browsers shouldn't be interrupted), but Revert-like recovery is offered: the footer briefly shows "Unsaved changes to <name> — Undo" for a few seconds, which goes back to the edited sound. *(Our call: a confirm dialog on every click would punish browsers; the undo note protects tweakers without blocking.)*
- **Favourites and recents follow edits.** They are keyed by the preset's content hash today. When a preset is saved in place, renamed or moved, its favourite and recent entries move to the new key. *(Required by the anti-goal.)*

### 3. Building

- **Preset menu.** Every row shows a `⋯` button on hover (and the selected row always shows it); right-click opens the same menu:
  - Rename…
  - Duplicate
  - Copy to bank ▸ (the user's banks, then New bank…)
  - Move to bank ▸ (only for presets in the user's banks)
  - Move up / Move down (only inside a bank view)
  - Move to Trash… (only for presets in the user's banks; asks first; the file goes to the macOS Trash)
  For ShaperBox-library presets only Copy to bank is offered.
- **Bank header.** When one of the user's banks is shown, the list title becomes: bank name · count, then `+ New preset` and `⋯` (Rename, Move up/down, Export as .fxp, Move to Trash — today's right-click bank menu, now visible).
- **New preset** loads ShaperBox's default sound (the state a freshly loaded ShaperBox reports, captured once when ShaperShell first loads ShaperBox) as an unsaved preset "New preset" in that bank. The footer shows it as edited; Save asks for a name and saves it there.
- **New bank** is also offered directly: a `+ New bank` chip at the end of the Banks section (beside "+ Import a bank"), creating an empty bank and selecting it.

### 4. Gathering

- Drag a preset row onto a bank chip: copies it into that bank (the chip highlights while hovering). Works from any list: a bank, favourites, recent, search results, ShaperBox's library.
- Drag rows within a bank view to reorder.
- Dragging is always a shortcut: every drag has a menu equivalent (Copy to bank, Move up/down).

## Identity, baselines and defaults (our calls, after the builder check)

- **Stable preset ids.** Every preset in a bank gets a permanent id (a UUID stored with it in the bank's index), set when it's created, imported, copied or duplicated, and kept through rename, move and save-in-place. Favourites, recents and the preset id saved in projects use it (`bank:<uuid>`). Existing banks get ids on first open; existing favourites/recents (content hashes) and project ids (`bank:<bank>/<file>`) are migrated by lookup. Copies and duplicates get new ids, so two byte-identical presets are two separate favourites. ShaperBox-library presets keep their current keys.
- **What "edited" compares against.** The loaded preset's state as it was when loaded. When a project reopens, the baseline is the preset as it is now in its bank (no extra data in the project); if the preset can't be found, there is no marker and Revert is disabled. Revert loads the preset as it is now.
- **New preset's sound.** ShaperShell captures the default state of a throwaway ShaperBox instance the first time New preset is used, and keeps it in `~/Music/ShaperShell/default-state.sbstate` for next time. An unsaved new preset is not a row in the list; the footer shows "New preset · edited", and browsing away gets the same Undo note as any edit.

## Constraints

- ShaperBox's library (`presets.db`) stays read-only. Paid bank presets never leave the user's machine.
- All library writes keep running on the existing single background thread, in order, then the catalogue rebuilds.
- Trash means the macOS Trash, after a confirm.
- The drawer stays 300 px wide; the window stays ShaperBox + 16 px.
- Mouse events over the open drawer stay with the drawer (existing event filter); the handle arrows must not open the drawer when clicked.

## Order of work

Four parts, each usable when it lands: 1 browsing and first run, 2 tweaking, 3 building, 4 gathering.

## Left to the builder

- Exact visuals (sizes, icons, colours from the existing Palette), tooltip wording, the empty-state copy.
- BankLibrary needs new operations: replace a preset's state, rename, move between banks, reorder, trash a preset, copy. Their file layout follows the existing bank format.
- How long the "Undo" note stays (a few seconds).
