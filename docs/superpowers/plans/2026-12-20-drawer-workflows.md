# Drawer Workflows Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** One drawer that serves people who browse presets, tweak them, and build banks: browsing from the handle, an edited marker with Save / Save as… / Revert / Undo, a preset menu, bank header, New preset and New bank, and drag-to-gather.

**Architecture:** Library changes live in `src/core` (BankLibrary gets stable preset ids, a "made here" flag and preset operations; Catalog resolves old ids; UserLists migrates keys). Edit tracking lives in the processor (baseline blob + a pure state comparison in core). The UI changes stay in the existing BrowserPanel / PresetList / SectionView / Drawer; pure layout and rule helpers get unit tests, visuals are checked with `sbprobe uisnap` and by the user in Ableton.

**Tech Stack:** C++20, JUCE 9.0.7, Catch2, CMake (Xcode generator), macOS arm64.

**Spec:** `docs/superpowers/specs/2026-12-20-drawer-workflows-design.md`

## Global Constraints

- One drawer for every kind of user: no tabs, modes or Simple/Full switch.
- Nothing only by right-click, drag or keyboard: every such action has a visible control (a button, the `⋯` menu).
- ShaperBox's library (`~/Library/Cableguys/ShaperBox3/presets.db`) stays read-only.
- Save never overwrites a preset in an imported bank or in ShaperBox's library: there it acts as Save as…. Banks existing before this work count as imported.
- Trash = macOS Trash, after a confirm dialog.
- Library writes run on the existing single background pool in order, then the catalogue rebuilds (`BrowserPanel::runInBackground`).
- Drawer 300 px wide; window = ShaperBox + 16 px handle; mouse events over the open drawer stay with it.
- Favourites, recents and project preset ids for bank presets use the stable id `bank:<uuid>`; nothing a user favourited may disappear because a preset was saved, renamed or moved.
- After adding source files run `cmake -B build`. Tests: `ctest --test-dir build -C Debug`. AU check: `killall -9 AudioComponentRegistrar; auval -v aumf SpSh Seto`.
- Commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Do not push.

## Review Focus

1. Saving in place a preset that is favourited and in recents: it stays favourited and in recents (Task 2 test `replacePreset keeps the id`).
2. A project saved before this work (preset id `bank:<bank>/<file>`) reopens: the footer still names the preset and Revert works (Task 2 test `legacy project ids resolve`).
3. Copying a preset into the bank it's already in: a second, separate preset with its own id and favourite state (Task 2 test `copy into the same bank makes a separate preset`).
4. Renaming a preset to a name already in the bank, or to blank: blank is refused, a clash still gives a unique file, the display name is kept as typed (Task 2 test `rename keeps files unique`).
5. Trashing the loaded preset: no crash, footer drops Revert, favourites skip it (Task 2 test `trashed presets are gone from find and lists`; Task 4 manual check).

---

### Task 1: Browsing from the handle, first run, tooltips

**Files:**
- Modify: `src/ui/DrawerLogic.h`, `src/ui/Drawer.h/.cpp`, `src/ui/BrowserPanel.h/.cpp`
- Test: `tests/ui_layout_test.cpp`

**Interfaces:**
- Produces: `enum class HandlePart { None, Previous, Tab, Next };` and `static HandlePart DrawerLogic::handlePartAt (int y, int height);` — tab is 80 px centred vertically; Previous is the 22 px above it, Next the 22 px below. `BrowserPanel::step (int)` made public; `BrowserPanel::revealCurrent()`; `BrowserPanel::currentDescription() -> juce::String` ("name · origin", or "No preset loaded").

- [ ] **Step 1: Write the failing test** in `tests/ui_layout_test.cpp`:

```cpp
TEST_CASE("handle parts: previous above the tab, next below, tab in the middle")
{
    using ui::DrawerLogic; using ui::HandlePart;
    const int h = 800, tabTop = (h - 80) / 2;
    REQUIRE (DrawerLogic::handlePartAt (tabTop + 40, h) == HandlePart::Tab);
    REQUIRE (DrawerLogic::handlePartAt (tabTop - 11, h) == HandlePart::Previous);
    REQUIRE (DrawerLogic::handlePartAt (tabTop + 80 + 11, h) == HandlePart::Next);
    REQUIRE (DrawerLogic::handlePartAt (10, h) == HandlePart::None);
    REQUIRE (DrawerLogic::handlePartAt (h - 10, h) == HandlePart::None);
}
```

- [ ] **Step 2: Run** `ctest --test-dir build -C Debug -R "handle parts"`. Expected: build FAIL (`handlePartAt` not declared).
- [ ] **Step 3: Implement** `handlePartAt`. In `Drawer`: paint ▲ / ▼ chevrons in the Previous / Next areas (text colour, accent on hover); a click there calls `browser->step (∓1)` and does not open the drawer (the edge-rest open rule must not fire while the pointer is over an arrow: treat arrows like the tab for opening — only a rest on None/Tab parts opens). `Drawer` implements `juce::TooltipClient`: arrows → "Previous preset" / "Next preset"; elsewhere → `browser->currentDescription()`. Add a `juce::TooltipWindow` owned by `BrowserPanel` (parent `this`, 600 ms). On open (`logic` turns open), call `browser->revealCurrent()` (select the current preset's row if the list holds it, scroll it into view).
- [ ] **Step 4: First run and tooltips.** When `catalog->banks` is empty, the Banks section shows a note under its title: "Your banks show up here. Drag a folder of presets onto this drawer, or click Import." (`juce::Label`, textDim, 12 pt), with the "+ Import a bank" chip still below. Tooltips: refresh "Re-read banks and ShaperBox's presets", import "Import a folder of presets as a bank", gear "Settings", close "Close the drawer", dice "Random preset from this list", heart (PresetList row tooltip when over the heart) "Favourite", footer arrows "Previous preset" / "Next preset".
- [ ] **Step 5: Run** all tests. Expected: all pass. Run `sbprobe uisnap <scratch>/drawer.png 300 820 drawer` and look: arrows above/below the orange tab.
- [ ] **Step 6: Commit** `feat(ui): browse from the handle, first-run note, tooltips`.

### Task 2: Stable preset ids, made-here banks, preset operations

**Files:**
- Modify: `src/core/BankLibrary.h/.cpp`, `src/core/Catalog.h/.cpp`, `src/core/UserLists.h/.cpp`, every caller of `addPreset` / `createBank` (`src/core/Importer.cpp`, `src/core/Migration.cpp`, `src/ui/BrowserPanel.cpp`)
- Test: `tests/bank_library_test.cpp`, `tests/catalog_test.cpp`, `tests/user_lists_test.cpp`

**Interfaces:**
- Produces (BankLibrary):
  ```cpp
  struct PresetRef { juce::String id /* uuid */, bank, name; juce::File file; juce::StringArray modules;
                     juce::String key /* "bank:<uuid>" */, legacyKey /* md5 */, legacyId /* "bank:<bank>/<file>" */; };
  struct BankInfo { ...; bool madeHere = false; };
  juce::String createBank (const juce::String& name, const juce::String& sourceFolder, bool madeHere = false);
  juce::String addPreset (bankId, name, blob, modules, int index = -1);     // new preset's uuid, empty on failure
  bool replacePreset (const juce::String& bankId, const juce::String& presetId, const juce::MemoryBlock&, const juce::StringArray& modules);
  bool renamePreset (bankId, presetId, const juce::String& newName);
  bool movePreset (fromBankId, presetId, toBankId);                       // keeps the id, appended at the end
  bool reorderPreset (bankId, presetId, int newIndex);
  bool trashPreset (bankId, presetId);
  std::optional<PresetRef> findPreset (const juce::String& presetId) const;
  std::map<juce::String, juce::String> ensureIds();                       // gives id-less presets a uuid; returns old key/id -> "bank:<uuid>"
  ```
- Produces (Catalog): `CatalogEntry` gains `juce::String presetId, bankId; bool editable /* bank made here */; bool inBank;`; `int Catalog::indexOfId (const juce::String& id) const` (accepts `bank:<uuid>`, legacy `bank:<bank>/<file>`, `sb:<hash>`).
- Produces (UserLists): `void rekey (const std::map<juce::String, juce::String>&)` (renames keys in favourites and recents, keeps order, saves).
- Consumes: existing bank.json format (`displayName`, `sourceFolder`, `imported`, `presets[] {name, file, modules, key}`); new fields `madeHere` (bank) and `id` (preset).

- [ ] **Step 1: Write failing tests** (names exact):
  - `bank_library_test.cpp`: "presets get a uuid when added and keep it through rename, replace and move"; "replacePreset keeps the id" (key unchanged, file contents = new blob); "rename keeps files unique" (rename to "" fails; rename B to A's name → both readable, display names "A" and "A", different files); "copy into the same bank makes a separate preset" (addPreset with an existing preset's blob → new id, count+1); "reorderPreset moves within a bank" (ids order [b,a,c] after moving a to 1); "trashed presets are gone from find and lists" (trash fn called with the file; `findPreset` empty); "ensureIds migrates old banks" (write a bank.json without ids → map has md5→`bank:<uuid>` and `bank:<bank>/<file>`→`bank:<uuid>`, second call returns empty map); "banks made here are flagged; old banks are imported" (`createBank(...,true).madeHere`, a bank.json without the field → false).
  - `catalog_test.cpp`: "legacy project ids resolve" (`indexOfId ("bank:<bank>/<file>")` == `indexOfId ("bank:<uuid>")` ≥ 0); "entries know whether their bank is editable".
  - `user_lists_test.cpp`: "rekey moves favourites and recents to new keys in order".
- [ ] **Step 2: Run** `ctest --test-dir build -C Debug`. Expected: build FAIL (new members missing).
- [ ] **Step 3: Implement.** uuid = `juce::Uuid().toDashedString()`. Every write uses the existing temp-file `writeJson`. `addPreset` callers: Importer and Migration pass `madeHere=false`; BrowserPanel "New bank…" passes `true`. `BrowserPanel::refresh` runs `lib.ensureIds()` on the background thread before `buildCatalog`, and if the map isn't empty applies `UserLists::rekey` on the message thread. Processor / BrowserPanel lookups of the saved preset id use `indexOfId`.
- [ ] **Step 4: Run** all tests. Expected: all pass (paid-preset tests may skip).
- [ ] **Step 5: Commit** `feat(core): stable preset ids, made-here banks, preset operations`.

### Task 3: Edit tracking in the processor

**Files:**
- Create: `src/core/StateCompare.h/.cpp`, `tests/state_compare_test.cpp`
- Modify: `src/plugin/PluginProcessor.h/.cpp`, `tools/sbprobe/Commands.cpp`, `src/core/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces:
  ```cpp
  // core/StateCompare.h
  extern const juce::StringArray kUiOnlyProperties;   // filled from the Step 1 finding
  bool sameSound (const juce::MemoryBlock& a, const juce::MemoryBlock& b);   // "#zip#" blobs; decoded trees equal ignoring kUiOnlyProperties
  // PluginProcessor
  bool loadPreset (const juce::MemoryBlock& blob, const juce::String& id, const juce::String& name,
                   const juce::MemoryBlock* baseline = nullptr);   // baseline defaults to blob
  void setBaseline (const juce::MemoryBlock&);                      // after a project reopens
  void startNewPreset (const juce::String& bankId, const juce::MemoryBlock& defaultState);   // id "new:<bankId>", name "New preset"
  bool isEdited();               // true for "new:" ids; false with no baseline; else ! sameSound (current, baseline)
  juce::MemoryBlock currentState();   // raw "#zip#" from ShaperBox
  ```

- [ ] **Step 1: Find what ShaperBox stores besides the sound.** Add `sbprobe statediff <preset.sbstate>`: load the preset into a hosted ShaperBox, read the state back, decode both trees, print every property path whose value differs (and node additions/removals). Run it on three presets from `tests/fixtures` (sample fixtures, not private). Record the differing property names in the ledger as a Ruling and in `kUiOnlyProperties` only if they are UI/editor state (tab, zoom, editor size, scroll), never sound parameters.
- [ ] **Step 2: Write failing tests** in `tests/state_compare_test.cpp`: "a blob is the same sound as itself"; "a changed parameter is a different sound" (decode a fixture, change a numeric property of a module node, re-encode); "UI-only properties are ignored" (change each name in `kUiOnlyProperties`, still same — skip with a SUCCEED if the list is empty); "a damaged blob is never the same sound". Add to `tests/processor_test.cpp`: "loadPreset is not edited until the state changes"; "a new preset is edited"; "with no baseline nothing is edited" (fake loader as in existing processor tests).
- [ ] **Step 3: Run**, expect build FAIL. **Implement**, using `testutil::decodeBlob`'s approach (zlib after `#zip#\0`) in core, comparing `ValueTree`s recursively with ignored properties removed. Baseline is kept in the processor (not saved with the project).
- [ ] **Step 4: Run** all tests. Expected: pass.
- [ ] **Step 5: Commit** `feat(plugin): know when the loaded preset has been edited`.

### Task 4: Tweaking in the footer: edited marker, Save, Save as…, Revert, Undo

**Files:**
- Modify: `src/ui/BrowserPanel.h/.cpp`, `src/plugin/PluginEditor.cpp`
- Test: `tests/ui_layout_test.cpp`

**Interfaces:**
- Consumes: Task 2 (`replacePreset`, `addPreset`, `CatalogEntry::editable`, `indexOfId`), Task 3 (`isEdited`, `currentState`, `loadPreset(..., baseline)`, `setBaseline`).
- Produces: `enum class SaveAction { InPlace, AskWhere };` `SaveAction saveActionFor (const CatalogEntry*)` (free function in `BrowserPanel.h`, pure): InPlace only for an entry in an editable bank; null, imported bank, or ShaperBox entry → AskWhere.

- [ ] **Step 1: Write failing tests:** "Save works in place only in banks made here" (`saveActionFor` with editable bank entry → InPlace; imported bank entry, ShaperBox entry, nullptr → AskWhere).
- [ ] **Step 2: Run**, expect FAIL. **Implement:**
  - Footer becomes two rows (`kFooterHeight` 64): row 1 = ◀ ▶ and the name label (`name  ·  origin`, with "  • edited" in accent when edited); row 2 = `Revert` `Save` `Save as…` evenly split. Save and Revert are enabled only while edited; Revert also needs the preset to resolve.
  - A 4 Hz timer in BrowserPanel polls `proc.isEdited()` and updates the footer only when it changes.
  - **Save**: `saveActionFor (current entry)`; InPlace → `replacePreset` on the pool, then `setBaseline (state)`; AskWhere → Save as…. For a `new:<bank>` preset Save asks only for a name and adds it to that bank.
  - **Save as…**: today's `saveCurrentToBank` menu; when a bank is being viewed it is the first item (ticked) above the others; New bank… creates it with `madeHere=true`. After saving, the saved preset becomes the current one (id, name, baseline).
  - **Revert**: reload the current preset's file (`loadPreset`).
  - **Undo note**: when `load`/`step`/random replace an edited sound, keep `{state, id, name, baseline}` and show for 6 s in row 2 instead of the buttons: "Unsaved changes to <name>" + `Undo` button, which reloads the kept state with its id, name and baseline (so it stays edited).
  - After a project reopens and the catalogue is ready, call `proc.setBaseline` with the current preset's file.
- [ ] **Step 3: Run** all tests; `sbprobe uisnap` the footer. Expected: pass; footer shows two rows.
- [ ] **Step 4: Commit** `feat(ui): edited marker, Save, Save as, Revert and Undo`.

### Task 5: Building: preset menu, bank header, New preset, New bank

**Files:**
- Create: `src/plugin/DefaultState.h/.cpp`, `tests/default_state_test.cpp`
- Modify: `src/ui/PresetList.h/.cpp`, `src/ui/BrowserPanel.h/.cpp`, `src/plugin/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/ui_layout_test.cpp`

**Interfaces:**
- Consumes: Task 2 operations; Task 3 `startNewPreset`.
- Produces: `juce::Rectangle<int> PresetList::menuArea (int row) const` (22×22, left of the heart, shown on hover and on the selected row); `std::function<void (int row)> PresetList::onMenu` (⋯ click or right-click); `juce::MemoryBlock defaultShaperBoxState (const juce::File& cache, std::function<juce::MemoryBlock()> capture)` — returns the cached blob if the file holds a `#zip#` blob, else calls `capture`, writes the cache, returns it (empty if capture fails, nothing written).

- [ ] **Step 1: Write failing tests:** ui_layout "the row menu button sits left of the heart and inside the row" (no overlap with `heartArea`, inside `getLocalBounds`); default_state "default state is captured once and then read from the cache" (capture counter 1 after two calls); "a failed capture is not cached".
- [ ] **Step 2: Run**, expect FAIL. **Implement:**
  - Preset `⋯` menu (and right-click): Rename… / Duplicate / Copy to bank ▸ (user banks + New bank…) / Move to bank ▸ / Move up / Move down / Move to Trash…. ShaperBox-library entries: Copy to bank only. Move up/down only in a bank view. Duplicate = `addPreset` same bank, name "<name> copy", index after the original. Trash asks "Move <name> to the Trash?".
  - Bank header: in a ShaperShell bank view the list title shows `<bank> · <n> presets`, then `+ New preset` (text button) and `⋯` (the existing `bankMenu`), dice stays.
  - `+ New bank` chip after "+ Import a bank": askText name → `createBank (name, {}, true)` → select it.
  - New preset: `defaultShaperBoxState (~/Music/ShaperShell/default-state.sbstate, capture)` where capture loads a throwaway `HostedShaperBox` of the same format, reads and unwraps its state; then `proc.startNewPreset (bankId, blob)`. Runs on the pool (capture can take a second); show "Preparing…" on the button meanwhile.
- [ ] **Step 3: Run** all tests; `uisnap` a bank view. Expected: pass; header buttons visible; ⋯ on the selected row.
- [ ] **Step 4: Commit** `feat(ui): preset menu, bank header, new preset and new bank`.

### Task 6: Gathering by drag

**Files:**
- Modify: `src/ui/PresetList.h/.cpp`, `src/ui/SectionView.h/.cpp`, `src/ui/BrowserPanel.h/.cpp`
- Test: `tests/ui_layout_test.cpp`

**Interfaces:**
- Consumes: Task 2 `addPreset`, `reorderPreset`.
- Produces: `int PresetList::insertIndexAt (int y) const` (0..numRows, the gap nearest y); drag description `"preset:<catalog entry index>"`.

- [ ] **Step 1: Write failing test:** "dropping between rows gives the gap index" (`insertIndexAt` at row 2's top half → 2, bottom half → 3, below the last row → numRows, above → 0).
- [ ] **Step 2: Run**, expect FAIL. **Implement:** BrowserPanel is the `DragAndDropContainer`; dragging a row (after 6 px) starts a drag with a row snapshot. The Banks `SectionView` is a `DragAndDropTarget`: highlights the chip under the pointer (accent outline), drop → `addPreset` of that entry's blob into that bank (ShaperShell banks only; "+ Import"/"+ New bank" chips ignore). PresetList is a target only in a bank view: shows an insert line, drop of an entry from the same bank → `reorderPreset`, from elsewhere → copy into this bank at that index.
- [ ] **Step 3: Run** all tests. Expected: pass.
- [ ] **Step 4: Commit** `feat(ui): drag presets onto banks and reorder them`.

### Task 7: Build, validate, check with the user in Ableton

- [ ] **Step 1:** `cmake --build build --config Debug`, all tests, auval. Expected: build succeeds, all tests pass, `AU VALIDATION SUCCEEDED`.
- [ ] **Step 2:** Ask the user to check in Ableton, one line each: handle arrows and tooltip; first-run note (if no banks — otherwise skip); tweak a preset → "edited", Revert, Save as… into a new bank, Save in place there, Save on an imported preset asks where; Undo after browsing away; preset ⋯ menu actions; + New preset; drag a preset onto a bank chip and reorder. Record the answers in `docs/gate-results.md` under "Drawer workflows (2026-12-20)".
- [ ] **Step 3:** Commit `docs: drawer workflows check`.
