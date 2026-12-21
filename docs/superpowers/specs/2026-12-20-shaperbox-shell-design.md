# ShaperBox shell plugin: design

Date: 2026-12-20. Status: approved by the user on 2026-12-20, including theming, favourites/recents, random preset and bank export (approved the same day).

## Intent

The user produces in Ableton Live 12 Suite on an Apple-silicon Mac and owns ShaperBox 3 (Cableguys, v3.6.3, installed as AU and VST3). They like ShaperBox's sound and its shape editing and want neither to change. What they don't like is ShaperBox's preset browser:

- The category panel has a fixed height and cannot scroll. A category added below the visible area is cut off.
- Rows of buttons do not wrap. The BANKS row is cut off after MUSIQUE, so SPACELOVE can't be reached.
- There is no way to import a bank. Getting 633 bank presets in took writing directly into ShaperBox's private SQLite database, which only works while Ableton is closed.

So they want a plugin of their own that wraps their real ShaperBox: ShaperBox's sound and editor, untouched, beside a preset browser that works and an importer that takes a bank folder in one step.

It is for this one user on this one Mac. It is not for sale or distribution.

## Goals

1. A plugin (named **ShaperShell** by the user) that Ableton loads like any effect. Inside, it runs the installed ShaperBox 3 and shows ShaperBox's own editor, unmodified.
2. Sound is identical to ShaperBox loaded directly: audio, sidechain input, MIDI input (ShaperBox's MIDI/audio triggering), tempo and transport all pass through.
3. A preset browser beside the editor that:
   - scrolls and wraps, so every section and every bank is always reachable;
   - lists each bank as its own section, plus ShaperBox's own presets (factory, community, My Presets) so nothing becomes harder to reach;
   - searches by name across everything;
   - loads a preset into ShaperBox with one click, with previous/next stepping.
4. Bank import: drag a folder of ShaperBox presets (`.fst` FL Studio presets and/or `.fxp` VST presets, possibly in subfolders) onto the browser. It becomes a bank named after the folder, ready immediately, without quitting Ableton.
5. ~~Theming~~ — dropped at the user's request (2026-12-20): built and tried in Ableton, but recoloured ShaperBox didn't look good enough. The code was removed.
6. Favourites and recently used presets, across all banks and ShaperBox's own presets.
7. A random-preset button that picks from the current bank, section or search results.
8. Export a bank as a folder of `.fxp` files, to share or back up.
9. Ableton projects recall correctly: reopening a project restores ShaperBox's exact state, and automation of ShaperBox parameters works.

## Non-goals

- No sound processing of our own. ShaperBox does all of it.
- No changes to ShaperBox's editor, shapes or editing features.
- No reverse engineering of ShaperBox's program code. We only read its preset data, which is already decoded (see "What we already know").
- Not Windows, not for other users, not sold.
- Matching the Ableton theme automatically (discussed, not chosen for now).
- Not replacing ShaperBox's own top preset bar (it stays visible inside its editor; that's accepted).

## Anti-goals (it fails if any of these happen, even if it "works")

- It sounds or behaves differently from ShaperBox loaded directly.
- A preset loads with different settings from the original file.
- Any of the user's presets or banks are lost or altered.
- An Ableton project saved with it doesn't reopen to the same sound.
- Theming changes anything other than what's on screen: no effect on sound, on mouse/keyboard input reaching ShaperBox, or on ShaperBox's files and settings.
- It corrupts or confuses ShaperBox's own library (`~/Library/Cableguys/ShaperBox3/presets.db`). ShaperShell reads that database only, never writes it.

## Constraints

- macOS 26.5, arm64. Xcode 26.0, CMake 4.2.3 and Homebrew are installed. JUCE is not installed; it will be downloaded from its official GitHub repo when building starts (the user is asked first).
- Ableton Live 12 Suite is the only host that matters. Build AU and VST3; the user can use either. Builds are signed ad hoc for local use and must pass `auval`.
- ShaperBox 3 component: `/Library/Audio/Plug-Ins/Components/ShaperBox 3.component`, AU manufacturer `Cabl`, name "Cableguys: ShaperBox 3". VST3 at `/Library/Audio/Plug-Ins/VST3/ShaperBox 3.vst3`. ShaperShell runs the user's own licensed install; it never copies or modifies ShaperBox's files.
- ShaperBox's library database is held open by the host while ShaperBox is loaded. Writes then fail, but reads work: this session read `presets.db` read-only (`file:…?mode=ro`) and made SQLite `.backup` copies while Ableton had ShaperBox open, with no error. ShaperShell opens it read-only, off the audio thread, retries briefly if it is mid-write, and falls back to its last good index.

## What we already know

From earlier work this session (Python tools in `scripts/shaperbox/` and the project's import logs):

- **Preset state format.** A ShaperBox 3 state is `#zip#\0` followed by a zlib stream of a JUCE ValueTree (binary). Root type `PluginState`, with module children (`TimeState`, `VolumeState`, `FilterState`, …), each holding up to 3 bands, each band an `LfoState` with a drawn wave of points plus speed/length/timing/trigger settings, and global `userWaves`, `moduleSlots`, `midi`, `audioTriggering`.
- **Where states live in preset files.** In `.fst` (FL Studio) the state is inside event 213 (plugin data); in `.fxp` it is the `FBCh` chunk (`CcnK` header, plugin ID `CGL3`). In both, the state can be found by locating `#zip#\0` and taking the complete zlib stream after it. `sbstate.state_from_fst()` does exactly this and is tested byte-exact.
- **ShaperBox's library** (`~/Library/Cableguys/ShaperBox3/`): `presets.db` with tables `presets(hash, name, author, liked, version, custom)`, `packs(name, teaser, image_hash)` with names like `Category@Subcategory`, `pack_positions(preset, pack, position)`. Each preset's state is in `<hash[0]>/<hash[1]>/<hash>.dat`, byte-identical to the state format above. `custom` lists the visible modules (e.g. `time,filter,volume`).
- **The user's banks** already imported there: 633 presets in 8 `Banks@` packs (AUDiOTRAUMA 30, BIOSPHERE 50, BLOSSOM 10, EUROPE 16, GOXAN 73, Life's Good 16, MUSIQUE 20, SPACELOVE 418), named `<name> [<BANK>]`. Import logs: `~/Library/Cableguys/ShaperBox3-import-backup/import-log*.jsonl`.
- **Naming rules** used so far (`catalog.display_name`): NFC-normalize; strip a leading `[SHAPERBOX]`; for SPACELOVE strip everything up to `SH3 - ` and the `[エクソディア]` tag; duplicates are detected by md5 of the state blob.

## Approaches considered

- **A. Shell around the real ShaperBox (chosen by the user).** ShaperShell hosts ShaperBox inside itself and adds the browser and importer. Sound and editing are 100% ShaperBox; weeks of work. Depends on ShaperBox being installed and licensed; ShaperBox's own preset bar stays visible.
- **B. Full rebuild.** Our own DSP for 12 modules and our own copy of the shape editor, matched to ~95% of ShaperBox's sound by comparing recordings. Independent of ShaperBox, but months of work, and sound and editing would always differ slightly. Rejected for now: the user likes ShaperBox's sound and editing as they are; only the browser and import are the problem.
- **C. A now, B later.** The browser and importer from A would carry over to B. Not chosen as a commitment; nothing in A should block it.

Reverse engineering ShaperBox's code to copy its DSP was raised and set aside (licence and copyright). Matching by measurement remains open if B is ever revisited.

## Design

### Hosting

- ShaperShell is a JUCE audio plugin (AU + VST3). At creation it loads ShaperBox 3 through JUCE's plugin hosting (`AudioPluginFormatManager`), preferring the AU when ShaperShell itself is the AU and the VST3 when ShaperShell is the VST3, so each wraps its own kind.
- Bus layout mirrors ShaperBox's: stereo main in/out plus the sidechain input bus. ShaperShell accepts MIDI input and forwards it.
- `prepareToPlay`, `processBlock`, `releaseResources`, latency and tail length are forwarded. The host's play head (tempo, position, playing state) is passed to ShaperBox unchanged.
- Bypass: ShaperShell's bypass bypasses ShaperBox.
- If ShaperBox can't be loaded (uninstalled, licence problem), ShaperShell passes audio through unchanged and shows a clear message instead of the editor, and keeps any saved state so it can be restored later.

### Editor and window

- ShaperShell's window = browser panel on the left + ShaperBox's own editor (created by ShaperBox, added as a child component) on the right.
- The browser panel can be collapsed to a thin strip so the window shrinks to almost ShaperBox's size.
- When ShaperBox changes its editor size (its scale setting), ShaperShell resizes its window to fit.

### Parameters and automation

- ShaperShell exposes ShaperBox's parameters as its own (same names, same ranges, same order), each one forwarding to the hosted ShaperBox, so Ableton can automate them and Ableton's macro mapping works.
- Changes made inside ShaperBox's editor are reported to the host as changes of ShaperShell's matching parameter, so automation recording works.
- Builder decides how to handle ShaperBox's parameter list being fixed at load time (it must be stable across sessions for automation to recall).

### State and recall

- ShaperShell's saved state = ShaperBox's own state (exactly what ShaperBox returns) + a small ShaperShell block (the loaded preset's id and name, browser panel open/closed, last section). Restoring a project restores ShaperBox's state first.
- Loading a preset from the browser sets ShaperBox's state from the preset's stored state blob. **First build step: confirm the exact form ShaperBox's AU and VST3 accept** (the raw `#zip#` blob, or that blob inside a wrapper) by comparing ShaperBox's own saved state against its `.dat` files for the same preset, and by a round trip (load blob → read state back → identical settings). Everything else depends on this.

### Preset library

ShaperShell keeps its own library of the user's banks, separate from ShaperBox's database:

- Location (our call): `~/Music/ShaperShell/Banks/<bank>/`. One `.sbstate` file per preset (the raw state blob, named after the preset) plus `bank.json` with the bank's display name, preset order, source folder and import date.
- First run migrates the 633 presets already in ShaperBox's `Banks@` packs into this library (one bank per pack, same names without the ` [BANK]` suffix, which the bank section makes redundant), reading ShaperBox's database read-only. The `Banks@` packs in ShaperBox's database are left alone.
- ShaperBox's own presets (factory, community, the user's own) are read read-only from `presets.db` and the `.dat` files and shown in their own sections. The index is reloaded when the browser opens or the user presses refresh; if the database is locked or unreadable, the last good index is used.
- Saving: ShaperBox's own Save (in its top bar) still saves to ShaperBox's library as before. ShaperShell also offers "Save to bank…", which writes the current ShaperBox state into a chosen bank in ShaperShell's library.

### Bank import

- Drop a folder (or several) onto the browser, or use an Import button that opens a folder picker.
- Formats. Every preset file under the folder, including subfolders, is scanned:
  - `.fst` (FL Studio presets; 635 of the user's bank files) and `.fxp` (VST presets; BIOSPHERE's 50). Both hold the raw state, found by locating `#zip#\0` and taking the complete zlib stream, exactly as `sbstate.state_from_fst` does. Port to C++ and test against the Python tool's output on all 685 files, byte for byte.
  - Our call, for banks still to come: `.vstpreset` (VST3 presets) and `.aupreset` (AU presets, a property list whose state is stored base64-encoded, so a raw `#zip#` search won't find it and it must be decoded first). None of the user's banks use these yet, so test fixtures are made by saving a preset from ShaperBox in Ableton as each type.
  - Anything else (Ableton `.adv` device presets, text, PDFs, images) is listed in the import summary as not imported, never silently dropped.
- Files without a ShaperBox 3 state are skipped and listed in an import summary.
- Duplicates (our call): every bank stays complete. Only exact duplicates (md5) *inside the same import* are skipped. A preset that is also in another bank or in ShaperBox's library is kept, so a bank always matches its source folder. (This differs from the earlier one-off import, which skipped cross-bank duplicates.)
- Bank name (our call): the folder name with generic cleaning (strip leading symbols such as `!` and `#`, `(@handle)` tags, and words like "ShaperBox 3 Bank" / "SH3"), shown in an editable field before the import completes. Preset names: file name, NFC-normalized, a leading `[SHAPERBOX]` removed. The old per-bank special cases (SPACELOVE etc.) only apply to migrating the existing 633.
- Import never moves or changes the source files. It works while Ableton is open.

### Browser

- Sections, top to bottom: Banks (one entry per bank), ShaperBox factory categories, Community, My Presets (ShaperBox's own user presets), All. Everything scrolls; rows of buttons wrap.
- How ShaperBox's own presets are split (our call, from the database's real contents): **factory** = presets in a non-`Banks@` pack; **community** = presets with a non-empty `author`; **My Presets** = `author` empty and in no pack. The 633 presets in `Banks@` packs appear only under their bank in ShaperShell, not again in My Presets or All.
- Search box filters across all sections by name.
- A preset list shows the chosen section's presets; one click loads it, arrow keys or prev/next buttons step through.
- Each preset row shows which modules it uses (from the state's visible modules), as ShaperBox's coloured dots do.
- Bank management: rename, reorder, delete a bank (delete moves its folder to the Trash).
- Look: its own design, not a copy of ShaperBox's. Visual details are left to the builder, with one mockup shown to the user before building the UI.

### Theming

- ShaperBox has no colour settings of its own (checked: none in its preferences or library). So ShaperShell recolours ShaperBox's editor on screen, after ShaperBox has drawn it: a macOS Core Image colour filter attached to the layer of the hosted editor's view. Mouse and keyboard events go to ShaperBox unchanged; the audio path is not involved.
- A theme is a named set of colour slots. The slots are ShaperBox's own palette (dark backgrounds, panels, lines/grid, text, the orange accent, module colours), measured from screenshots of its editor during the theming check below. Each slot maps to a colour the user picks; a slot can be left as "original". The mapping is applied as a 3D colour lookup table (`CIColorCube`), built so shades and anti-aliased edges between two slots blend smoothly, not just exact matches.
- Every slot is user-editable, backgrounds included, so any palette is possible, light ones too (the user asked for full customisation from a menu, 2026-12-20). To make that work:
  - **Greys as a ramp.** ShaperBox's neutral colours (background → panels → grid → dim text → text) are treated as one ramp ordered by lightness. A neutral pixel is mapped by interpolating between the two ramp slots it sits between, so in-between shades (soft text edges, gradients, hatching) follow whatever colours the user picks, even when dark and light swap places. No halos.
  - **Accents by hue.** Saturated colours (orange accent, module colours, dots) move by their own slots, blended smoothly with nearby shades of the same colour; their brightness variants (e.g. darker Time-green fill) follow.
  - A built-in **Light** theme is one of the starting themes.
- Known side effect: the photos on ShaperBox's own browser tiles are recoloured too, and look odd under strong themes (most of all Light). Accepted: it only affects ShaperBox's own browser panel.
- ShaperShell's own browser draws with the same theme, so the whole window matches.
- Theme editor in ShaperShell: a list of slots with colour pickers and live preview; save, rename, duplicate, delete themes. Ships with "Original" (no change), "Light", and one more starting theme (our call).
- Themes are stored as JSON in `~/Music/ShaperShell/Themes/`. The active theme is a global setting shared by every ShaperShell instance (our call), not saved per project.
- **Theming check** (with the two first checks): attach the filter to ShaperBox's editor inside ShaperShell in Ableton; confirm it recolours, the editor still responds normally, and redraw stays smooth while shapes animate. If it fails, theming is dropped and reported to the user; the rest of the project continues (the theme then applies to the browser only).

### Favourites and recently used

- A heart on any preset row (bank presets and ShaperBox's own). Favourites and Recently used (last 50 loaded, newest first) appear as the first two sections of the browser.
- Stored by ShaperShell in `~/Music/ShaperShell/favourites.json` and `recent.json`, keyed by the md5 of the preset's state (our call): survives renames, and a preset that exists in two banks shows as a favourite in both. ShaperBox's own "liked" flag is not read or changed.
- A favourite whose preset no longer exists (bank deleted) is hidden, not shown broken.

### Random preset

- A dice button loads a random preset from what's listed right now: the selected bank or section, or the search results if a search is active. It avoids the last 10 random picks when the list is big enough. The pick is added to Recently used like any other load.

### Bank export

- Bank menu: "Export as .fxp…". The user picks a destination; ShaperShell creates a folder named after the bank (`<name> 2` etc. if it exists, never overwriting) with one `.fxp` per preset, named after the preset (made filesystem-safe).
- File layout copies what the user's BIOSPHERE files use (all 50 checked): VST2 bank chunk, `CcnK` / `FBCh`, version 1, plugin ID `CGL3`, plugin version = installed ShaperBox version (BIOSPHERE files carry 198147 = 3.6.3), 1 program, 128 reserved bytes, chunk size, then the state blob unchanged.
- Check: exporting BIOSPHERE reproduces its 50 original files byte for byte (except file names), and re-importing any exported folder gives identical states. ShaperBox itself accepts an exported `.fxp` when dragged onto it.

## Testing and verification

- **Null test:** the same audio and the same preset through ShaperBox loaded directly and through ShaperShell, rendered offline, must cancel to silence (bit-exact or within float rounding). Repeat with a sidechain-triggered and a MIDI-triggered preset.
- **Preset fidelity:** for a sample of presets across all banks, load via ShaperShell, read ShaperBox's state back, and compare the decoded ValueTree with the source file's.
- **Importer:** C++ extraction matches the Python tool byte for byte on all 633 bank presets plus BIOSPHERE's 50 `.fxp`; skip and duplicate rules covered by unit tests.
- **Recall:** save an Ableton project with ShaperShell + automation, reopen, compare state and audio.
- `auval` passes for the AU.

## Existing projects

Our call: Ableton projects that already use ShaperBox directly are left as they are. ShaperShell is for new work, or the user swaps it in by hand. No conversion tool.

## Risks

1. ShaperBox might not accept states in the form we have (see State and recall). Checked first, before the browser is built.
2. ShaperBox might behave differently inside another plugin than directly in Ableton (licence check, window handling, sidechain). The first build step also loads ShaperBox in ShaperShell inside Ableton and confirms the editor, licence, sidechain and MIDI work.
If check 1 or 2 fails (our call): stop building and come back to the user with what failed and the options (e.g. a weaker way of loading presets, or approach B). The browser and importer are not built before both checks pass.
3. The on-screen recolouring might not work on ShaperBox's editor view (for example if it draws through a path the filter can't reach) or might look rough on gradients. Covered by the theming check; failure only removes theming.
4. A future ShaperBox update could change its state format or parameter list. ShaperShell stores raw states, so existing presets keep loading as long as ShaperBox itself still accepts them.

## Left to the builder

Code structure; JUCE version (latest stable); parameter-proxy mechanics; the C++ ValueTree reading used to list modules; file-watching versus refresh for ShaperBox's library; the browser's visual design (after one mockup round with the user).
