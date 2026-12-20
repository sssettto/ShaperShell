# ShaperShell (ShaperBox shell) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A JUCE AU + VST3 plugin, "ShaperShell", that runs the user's installed ShaperBox 3 inside itself with ShaperBox's editor unmodified, next to a scrolling, wrapping preset browser with favourites, recents and a random pick, a one-step bank importer, bank export as `.fxp`, and themes that recolour ShaperBox's editor on screen.

**Architecture:** A `core` static library holds everything testable without a host: state extraction from preset files, naming, ShaperShell's bank library, the importer, the read-only ShaperBox library index and the migration. A `host` layer wraps the hosted ShaperBox instance. A `plugin` target (AU + VST3) composes host, proxy parameters, state and the browser UI. A console tool, `sbprobe`, runs the two gate checks and the null tests outside any DAW.

**Tech Stack:** C++20, JUCE (latest stable tag, pinned via CMake FetchContent), Catch2 v3 (FetchContent), CMake 4.2 + Xcode 26 toolchain, system `libsqlite3`, macOS 26 arm64.

**Spec:** `docs/superpowers/specs/2026-12-20-shaperbox-shell-design.md`

## Global Constraints

- Project lives in `~/projects/ShaperShell/`, its own git repo (`git init` in Task 1). Paths below are relative to it. The Python reference tools are at `scripts/shaperbox/` in the same repo.
- macOS arm64 only; ad-hoc signing (`codesign -s -`); the AU must pass `auval -v aufx <subtype> <manu>`.
- Never write to `~/Library/Cableguys/ShaperBox3/` (open `presets.db` only as `file:…?mode=ro`); never copy or modify ShaperBox's own bundle.
- ShaperBox AU: `/Library/Audio/Plug-Ins/Components/ShaperBox 3.component` (manufacturer `Cabl`, name "Cableguys: ShaperBox 3"); VST3: `/Library/Audio/Plug-Ins/VST3/ShaperBox 3.vst3`. ShaperShell-AU hosts the AU, ShaperShell-VST3 hosts the VST3.
- ShaperShell library root: `~/Music/ShaperShell/Banks/` (injectable for tests). One `<preset name>.sbstate` per preset (raw state blob) + `bank.json`.
- State blob = `#zip#\0` + complete zlib stream of a JUCE ValueTree, root type `PluginState`.
- ShaperShell's own files: `~/Music/ShaperShell/` → `Banks/`, `Themes/`, `favourites.json`, `recent.json`, `settings.json`.
- Theming changes only pixels on screen: never input events, sound, or ShaperBox's files.
- Deletions from ShaperShell's library go to the macOS Trash (`File::moveToTrash`), never permanent.
- Downloads (JUCE, Catch2) need the user's OK first.
- Gate rule: if Task 2 or Task 3 fails its check, stop, write what failed to `docs/gate-results.md`, and report to the user with options. Build nothing after a failed gate.
- Reference implementation for extraction and module listing: `scripts/shaperbox/sbstate.py` (`state_from_fst(path) -> bytes`, `info(blob) -> {"visible": [...]}`); its output is the golden truth.

## Review Focus

1. A bank folder with nested subfolders, `._*` AppleDouble files and non-preset files (PDF, `.url`, `.txt`): only real presets are imported; the rest are listed as "not imported", and `._` files are ignored silently. Pinned in Task 9.
2. `presets.db` held open by Ableton, or mid-write, when the browser refreshes: the browser keeps its last good index and never blocks the audio thread. Pinned in Task 10.
3. Preset names that collide inside a bank, or contain `/`, `:` or NFD Unicode (e.g. katakana): each file gets a unique, NFC-normalized, filesystem-safe name and the display name is preserved in `bank.json`. Pinned in Task 8.
4. ShaperBox missing or failing to load when a project opens: audio passes through unchanged and the saved ShaperBox state survives a save/reopen untouched. Pinned in Task 13.
5. Importing the same folder twice: the second import creates a separate bank named `<name> 2` rather than merging or overwriting. Pinned in Task 9.

---

### Task 1: Project skeleton, dependencies, `sbprobe` loads ShaperBox

**Files:**
- Create: `CMakeLists.txt`, `cmake/deps.cmake`, `src/core/CMakeLists.txt`, `tools/sbprobe/Main.cpp`, `tests/CMakeLists.txt`, `tests/smoke_test.cpp`, `.gitignore`, `docs/gate-results.md`

**Interfaces:**
- Produces: CMake targets `shapershell_core` (static lib), `shapershell_tests` (Catch2), `sbprobe` (JUCE console app). `sbprobe <command> [args]` dispatches subcommands added by later tasks.

- [ ] **Step 1:** Ask the user to approve downloading JUCE (latest stable tag) and Catch2 v3 from their official GitHub repos. Wait for a yes.
- [ ] **Step 2:** `git init`; write `cmake/deps.cmake` with FetchContent for both, pinned to exact tags (record them in `docs/gate-results.md`).
- [ ] **Step 3:** Write `tests/smoke_test.cpp`: `TEST_CASE("core links") { REQUIRE(shapershell::coreVersion() == juce::String("0.1.0")); }`. Run `cmake -B build -G Xcode && cmake --build build --target shapershell_tests`. Expected: link FAIL (`coreVersion` undefined).
- [ ] **Step 4:** Add `juce::String shapershell::coreVersion()` in `src/core/Version.cpp`. Build and run `ctest --test-dir build -C Debug`. Expected: 1 test passed.
- [ ] **Step 5:** `sbprobe list` prints the ShaperBox AU and VST3 descriptions found by `AudioPluginFormatManager` (scan only the two paths in Global Constraints). Expected output contains `Cableguys: ShaperBox 3` twice (AU, VST3).
- [ ] **Step 6:** Commit `chore: skeleton, deps, sbprobe list`.

### Task 2: GATE 1: what state form ShaperBox accepts

**Files:**
- Modify: `tools/sbprobe/Main.cpp` (add `getstate`, `roundtrip`)
- Create: `tools/sbprobe/Probe.h/.cpp`
- Modify: `docs/gate-results.md`

**Interfaces:**
- Produces: a written answer in `docs/gate-results.md`: for AU and for VST3, the exact bytes `setStateInformation` expects relative to a `.dat` blob (identical / prefix+suffix wrapper, with the wrapper's exact layout). Later tasks implement `shapershell::host::wrapForShaperBox(const MemoryBlock& blob, Format) -> MemoryBlock` from this answer.

- [ ] **Step 1:** `sbprobe getstate <au|vst3> <out>`: instantiate (44100 Hz, 512), call `getStateInformation`, write bytes. Run for both. Compare the first 16 bytes and the `#zip#` offset against `scripts/shaperbox/fixtures/state.dat` and record them.
- [ ] **Step 2:** `sbprobe roundtrip <au|vst3> <blobfile>`: `setStateInformation(blob)`, then `getStateInformation`, decode both ValueTrees (strip any wrapper found in Step 1, skip `#zip#\0`, zlib-inflate, `ValueTree::readFromData`) and print `IDENTICAL` or the first differing property path. Ignore only properties that also differ between two consecutive `getStateInformation` calls with no change (list them).
- [ ] **Step 3:** Run `roundtrip` with `state.dat` and with 3 bank presets (one SPACELOVE `.fst`, one BIOSPHERE `.fxp`, one GOXAN `.fst`, each extracted to a temp file with `python3 -I -c 'import sys; sys.path.insert(0,"scripts/shaperbox"); from sbstate import state_from_fst; open(sys.argv[2],"wb").write(state_from_fst(sys.argv[1]))' <preset> <out>`), for both formats. Expected: `IDENTICAL` all 8 runs. Record results.
- [ ] **Step 4:** If any run is not `IDENTICAL` after the wrapper is applied: STOP per the gate rule. Otherwise commit `gate1: state form verified`.

### Task 3: GATE 2: ShaperShell hosts ShaperBox (passthrough plugin)

**Files:**
- Create: `src/host/HostedShaperBox.h/.cpp`, `src/plugin/PluginProcessor.h/.cpp`, `src/plugin/PluginEditor.h/.cpp`, `src/plugin/CMakeLists.txt`
- Modify: `tools/sbprobe/Main.cpp` (add `nulltest`)

**Interfaces:**
- Produces:
  - `class shapershell::host::HostedShaperBox` with `bool load(PluginFormat fmt, double sr, int block, String& error)`, `AudioPluginInstance* instance()`, `void process(AudioBuffer<float>&, MidiBuffer&)`, `MemoryBlock getState()`, `bool setPresetBlob(const MemoryBlock& blob)` (applies Task 2's wrapper), `bool isLoaded()`.
  - Plugin targets `ShaperShell_AU`, `ShaperShell_VST3`: plugin code `SpSh`, manufacturer code `Seto`, effect with stereo main in/out + stereo sidechain input bus, accepts MIDI. Editor = ShaperBox's editor as a child, window resizes when the child resizes.

- [ ] **Step 1:** Implement `HostedShaperBox` and the processor forwarding buses, MIDI, play head, `prepareToPlay`, latency, tail, bypass; state = ShaperBox's state passed through unchanged (ShaperShell block comes in Task 13).
- [ ] **Step 2:** `sbprobe nulltest <au|vst3> <blobfile> <seconds>`: render the same seeded white noise + a 120 BPM play head through (a) ShaperBox directly and (b) the built ShaperShell plugin of the same format, both with the blob loaded; print peak abs difference. Run with `state.dat` for both formats. Expected: `peak diff <= 1e-6` (record the actual value).
- [ ] **Step 3:** Build, ad-hoc sign, install to `~/Library/Audio/Plug-Ins/{Components,VST3}`, run `auval -v aufx SpSh Seto`. Expected: `AU VALIDATION SUCCEEDED`.
- [ ] **Step 4:** Ask the user to open Ableton, load ShaperShell (AU, then VST3) on an audio track and confirm, one by one: ShaperBox's editor appears and is not in demo/unlicensed mode; editing a shape changes the sound; a sidechain-triggered preset reacts to a sidechain source; MIDI triggering reacts to MIDI notes; the window follows ShaperBox's scale setting. Record each answer.
- [ ] **Step 5:** Any failure: STOP per the gate rule. Otherwise commit `gate2: hosting verified`.

### Task 4: Theming check (failure drops theming only)

**Files:**
- Create: `src/host/EditorRecolour.h`, `src/host/EditorRecolour.mm`, `tools/palette.py`, `docs/shaperbox-palette.json`
- Modify: `src/plugin/PluginEditor.*`, `docs/gate-results.md`

**Interfaces:**
- Produces: `class shapershell::host::EditorRecolour { void attach(juce::Component& hostedEditor); void setCube(const juce::MemoryBlock& rgbaFloatCube, int size); void detach(); }`. Attaches a `CIColorCube` filter to the layer of the hosted editor's `NSView` (`wantsLayer = YES`, `layerUsesCoreImageFilters = YES`, `layer.filters = @[filter]`). An empty cube means no filter.
- Produces: `docs/shaperbox-palette.json`: `[{ "id": "background"|"panel"|"grid"|"text"|"accent"|"module-<name>"…, "rgb": "#rrggbb" }]`, the slot list Task 15 uses.

- [ ] **Step 1:** Implement `EditorRecolour`; in a debug build, an environment variable `SHAPERSHELL_TEST_RECOLOUR=1` attaches a cube that rotates hue by 180°.
- [ ] **Step 2:** With the user, in Ableton: load ShaperShell (debug build) and take a window screenshot of ShaperBox's editor without recolouring (`screencapture -o -l <window id>`). `tools/palette.py <png>` (`python3 -I`) prints the 16 most common colours with pixel shares; assign slot ids by looking at where each colour appears; write `docs/shaperbox-palette.json`.
- [ ] **Step 3:** With the user, with the test cube on: is the editor recoloured; do clicks, drags and shape drawing work exactly as before; is redraw smooth while shapes animate during playback? Record answers.
- [ ] **Step 4:** If any answer is no: record "theming: browser only" in `docs/gate-results.md`, and Task 15 skips attaching `EditorRecolour`. Not a stop. Commit `gate3: theming check`.

### Task 5: State extraction from `.fst` / `.fxp`

**Files:**
- Create: `src/core/StateExtract.h/.cpp`, `tests/state_extract_test.cpp`, `tests/fixtures/` (copy 1 `.fst` per bank + 2 BIOSPHERE `.fxp` + `state.dat`), `tools/golden.py`

**Interfaces:**
- Produces: `enum class shapershell::PresetFormat { Fst, Fxp, VstPreset, AuPreset, Unknown }`; `PresetFormat shapershell::detectFormat(const File&)` (by extension, case-insensitive); `std::optional<MemoryBlock> shapershell::extractState(const File&)` returning the exact blob or `nullopt`.

- [ ] **Step 1:** `tools/golden.py` (run with `python3 -I`): for every file in the given folders, write `relative path, md5 of state_from_fst output or "NONE"` to a CSV. Generate `tests/fixtures/golden.csv` for the fixtures.
- [ ] **Step 2:** Tests: `extractState` md5 equals golden for each fixture; a truncated `.fst` (first 200 bytes) → `nullopt`; a `.txt` → `nullopt`; `detectFormat("X.FXP") == Fxp`. Run, expect FAIL (undefined).
- [ ] **Step 3:** Implement: locate `#zip#\0`, inflate with `juce::GZIPDecompressorInputStream` (zlib format) to find where the compressed stream ends, return header + exactly the compressed bytes consumed, matching `state_from_fst`.
- [ ] **Step 4:** Tests pass. Then integration test `[real]` tag, run only when `SHAPERSHELL_REAL_BANKS` is set: generate golden CSV over `/Volumes/SANDISK USB/banks/shaperbox` and `~/Documents/Cableguys`, compare all 685. Expected: `685/685 match`.
- [ ] **Step 5:** Commit `feat(core): fst/fxp state extraction`.

### Task 6: `.vstpreset` and `.aupreset` extraction

**Files:**
- Modify: `src/core/StateExtract.cpp`, `tools/sbprobe/Main.cpp` (add `makepresets`)
- Create: `tests/fixtures/sample.vstpreset`, `tests/fixtures/sample.aupreset`, tests in `tests/state_extract_test.cpp`

**Interfaces:**
- Consumes: `extractState`, `detectFormat` from Task 5.

- [ ] **Step 1:** `sbprobe makepresets <blobfile> <outdir>`: load `state.dat` into ShaperBox, write `sample.vstpreset` via JUCE's VST3 client extension `getPreset()`, and `sample.aupreset` from the AU's `kAudioUnitProperty_ClassInfo` dictionary (via `getPlatformSpecificData()`), serialized as a property list.
- [ ] **Step 2:** Tests: both extract to a blob whose decoded ValueTree equals `state.dat`'s; an `.aupreset` with no data entry → `nullopt`. Run, expect FAIL.
- [ ] **Step 3:** Implement: `.vstpreset` uses the same `#zip#` scan; `.aupreset` parses the plist (`juce::XmlDocument` for XML plists, `PropertyListSerialization`-compatible binary via `NSPropertyListSerialization` in a `.mm` file), base64-decodes each `<data>` value and runs the `#zip#` scan on it, taking the first hit.
- [ ] **Step 4:** Tests pass. Commit `feat(core): vstpreset/aupreset extraction`.

### Task 7: Module list and names

**Files:**
- Create: `src/core/StateInfo.h/.cpp`, `src/core/Naming.h/.cpp`, `tests/state_info_test.cpp`, `tests/naming_test.cpp`

**Interfaces:**
- Produces: `StringArray shapershell::visibleModules(const MemoryBlock& blob)` (module ids whose state has `VISIBLE` true, `dynamics` renamed `compressor`, `time` first, else in state order); `String shapershell::cleanBankName(const String& folderName)`; `String shapershell::cleanPresetName(const String& fileStem)`.

- [ ] **Step 1:** Tests:
  - `visibleModules` equals Python `info(blob)["visible"]` (with the same alias/order rule) for every fixture (golden list in `golden.csv`, extended by `golden.py`).
  - `cleanBankName("! ## AUDiOTRAUMA - SHAPERBOX 3 BANK") == "AUDiOTRAUMA"`; `cleanBankName("BIOSPHERE SHAPERBOX 3 BANK (@prod_jasper)") == "BIOSPHERE"`; `cleanBankName("GOXAN SH3 Bank") == "GOXAN"`; `cleanBankName("Life's Good") == "Life's Good"`; `cleanBankName("!!!") == "!!!"` (never empty: fall back to the raw name).
  - `cleanPresetName("[SHAPERBOX] 001 ALX") == "001 ALX"`; an NFD katakana stem comes back NFC.
  Run, expect FAIL.
- [ ] **Step 2:** Implement. Bank cleaning removes, case-insensitive: leading runs of `!`, `#` and spaces; `(@…)`; the words `shaperbox 3`, `shaperbox`, `sh3`, `bank`, `preset(s)`; then trims ` -_` from the ends. NFC via `CFStringNormalize` (`kCFStringNormalizationFormC`).
- [ ] **Step 3:** Tests pass. Commit `feat(core): module list and naming`.

### Task 8: ShaperShell's bank library

**Files:**
- Create: `src/core/BankLibrary.h/.cpp`, `tests/bank_library_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  struct shapershell::PresetRef { String bank, name; File file; StringArray modules; };
  struct shapershell::BankInfo  { String id, displayName; String sourceFolder; Time imported; int count; };
  class shapershell::BankLibrary {
    explicit BankLibrary(File root);              // default root: ~/Music/ShaperShell/Banks
    Array<BankInfo> banks() const;                // in user order (root/order.json)
    Array<PresetRef> presets(const String& bankId) const;  // in bank.json order
    String createBank(const String& displayName, const String& sourceFolder); // returns id; "<name> 2" etc. on clash
    bool addPreset(const String& bankId, const String& displayName, const MemoryBlock& blob, const StringArray& modules);
    bool renameBank(const String& bankId, const String& newName);
    bool moveBank(const String& bankId, int newIndex);
    bool trashBank(const String& bankId);         // File::moveToTrash
  };
  ```

- [ ] **Step 1:** Tests (temp root): create/add/list round trip; `createBank("GOXAN")` twice gives display names `GOXAN` and `GOXAN 2`; two presets both named `A/B:C` get distinct safe file names and keep display name `A/B:C`; NFD name stored NFC; `trashBank` removes it from `banks()` and the folder is no longer under root; reopening a `BankLibrary` on the same root sees identical data. Run, expect FAIL.
- [ ] **Step 2:** Implement. `bank.json`: `{ "displayName", "sourceFolder", "imported", "presets": [ { "name", "file", "modules": [...] } ] }`. Write via temp file + rename.
- [ ] **Step 3:** Tests pass. Commit `feat(core): bank library`.

### Task 9: Importer

**Files:**
- Create: `src/core/Importer.h/.cpp`, `tests/importer_test.cpp`

**Interfaces:**
- Consumes: `extractState`, `detectFormat`, `visibleModules`, `cleanPresetName`, `cleanBankName`, `BankLibrary`.
- Produces: `struct shapershell::ImportReport { String bankId; int imported; StringArray duplicates; StringArray notImported; };` and `ImportReport shapershell::importFolder(const File& folder, const String& bankName, BankLibrary&)`. `bankName` defaults to `cleanBankName(folder.getFileName())` at the call site (the UI shows it editable first).

- [ ] **Step 1:** Tests, on a temp folder built from fixtures: nested subfolders are found; `._x.fst`, `.DS_Store` ignored and not reported; a `.pdf` and a `.url` appear in `notImported`; a byte-identical copy of a preset in the same import appears in `duplicates` and is imported once; a preset identical to one in another existing bank is still imported; source folder bytes unchanged afterwards (md5 of every file before/after); importing the same folder twice yields two banks (`X`, `X 2`). Presets sorted A–Z case-insensitively. Run, expect FAIL.
- [ ] **Step 2:** Implement (runs on a background thread in the plugin; the function itself is synchronous).
- [ ] **Step 3:** Tests pass. Commit `feat(core): bank importer`.

### Task 10: Read-only ShaperBox library index

**Files:**
- Create: `src/core/ShaperBoxLibrary.h/.cpp`, `tests/shaperbox_library_test.cpp`, `tests/fixtures/sb_lib/` (built in the test from `scripts/shaperbox/fixtures/schema.sql` plus a few rows and `.dat` files)

**Interfaces:**
- Produces:
  ```cpp
  struct shapershell::SbPreset { String hash, name, author; StringArray modules; File datFile; };
  struct shapershell::SbIndex  { std::map<String /*"Category@Sub"*/, Array<SbPreset>> factory;
                            Array<SbPreset> community, mine;
                            std::map<String /*bank*/, Array<SbPreset>> banksPacks; bool fromCache; };
  class shapershell::ShaperBoxLibrary {
    explicit ShaperBoxLibrary(File libDir);   // default ~/Library/Cableguys/ShaperBox3
    SbIndex refresh();                        // never throws; returns last good index on failure with fromCache=true
  };
  ```

- [ ] **Step 1:** Tests: classification (in a non-`Banks@` pack → factory under that pack, ordered by position; non-empty author → community; empty author, no pack → mine; in a `Banks@` pack → only in `banksPacks`, not in `mine`); `modules` from the `custom` column split on `,`; a second connection holding `BEGIN EXCLUSIVE` makes `refresh()` return the previous index with `fromCache == true` within 1 s; the database file's md5 is unchanged after `refresh()`. Run, expect FAIL.
- [ ] **Step 2:** Implement with system sqlite3, URI `file:<path>?mode=ro`, `sqlite3_busy_timeout` 250 ms, up to 3 attempts.
- [ ] **Step 3:** Tests pass. Commit `feat(core): read-only ShaperBox library index`.

### Task 11: Favourites, recently used, random pick

**Files:**
- Create: `src/core/UserLists.h/.cpp`, `src/core/RandomPicker.h/.cpp`, `tests/user_lists_test.cpp`, `tests/random_picker_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  juce::String shapershell::presetKey(const MemoryBlock& blob);   // md5 hex of the state blob
  class shapershell::UserLists {
    explicit UserLists(File root);                 // default ~/Music/ShaperShell; files favourites.json, recent.json
    bool isFavourite(const String& key) const;
    void setFavourite(const String& key, bool on);
    StringArray favourites() const;                // in order favourited
    void noteLoaded(const String& key);            // most recent first, no duplicates, max 50
    StringArray recent() const;
    static StringArray existing(const StringArray& keys, const std::set<String>& known); // drops keys of deleted presets
  };
  class shapershell::RandomPicker {
    explicit RandomPicker(int64 seed = Time::currentTimeMillis());
    int pick(const StringArray& listedKeys);       // index into listedKeys, -1 if empty
  };
  ```

- [ ] **Step 1:** Tests: after 60 `noteLoaded` calls `recent().size() == 50` and newest is first; reloading an older key moves it to the front without duplicating; favourites and recents survive a new `UserLists` on the same root; `existing` drops unknown keys and keeps order. `RandomPicker` (seeded): list of 30 → over 1000 picks no key repeats within any 10 consecutive picks; list of 5 → never the same twice in a row; list of 1 → always 0; empty → -1. Run, expect FAIL.
- [ ] **Step 2:** Implement. `RandomPicker` avoids the last `min(10, size-1)` picked keys.
- [ ] **Step 3:** Tests pass. Commit `feat(core): favourites, recents, random pick`.

### Task 12: Bank export as `.fxp`

**Files:**
- Create: `src/core/FxpExport.h/.cpp`, `tests/fxp_export_test.cpp`

**Interfaces:**
- Consumes: `BankLibrary`, `extractState`.
- Produces: `MemoryBlock shapershell::makeFxp(const MemoryBlock& blob, uint32 fxVersion)`; `uint32 shapershell::shaperBoxFxVersion(const File& componentBundle)` (`CFBundleShortVersionString` "3.6.3" → `0x030603` = 198147); `File shapershell::exportBank(const BankLibrary&, const String& bankId, const File& destParent, uint32 fxVersion)` returning the created folder.
- Layout (big-endian, from the user's 50 BIOSPHERE files): `"CcnK"`, uint32 byteSize (= file length − 8), `"FBCh"`, uint32 1, `"CGL3"`, uint32 fxVersion, uint32 1 (numPrograms), 128 zero bytes, uint32 chunkSize, chunk = state blob unchanged.

- [ ] **Step 1:** Tests: `makeFxp(extractState(f), 198147)` equals the bytes of each BIOSPHERE fixture `.fxp`; exporting a bank twice into the same parent creates `<name>` then `<name> 2`; every exported file re-extracts to its original blob; a preset named `A/B` exports as a safe file name; `[real]`: `shaperBoxFxVersion` of the installed component == 198147, and exporting the BIOSPHERE bank imported from the USB reproduces all 50 original files byte for byte (matched by content). Run, expect FAIL.
- [ ] **Step 2:** Implement.
- [ ] **Step 3:** Tests pass. Commit `feat(core): bank export as fxp`.

### Task 13: Plugin state, proxy parameters, preset loading, migration

**Files:**
- Create: `src/plugin/ProxyParameter.h/.cpp`, `src/plugin/ShaperShellState.h/.cpp`, `src/core/Migration.h/.cpp`, `tests/shell_state_test.cpp`, `tests/migration_test.cpp`
- Modify: `src/plugin/PluginProcessor.*`, `src/host/HostedShaperBox.*`

**Interfaces:**
- Consumes: `HostedShaperBox`, `BankLibrary`, `ShaperBoxLibrary`.
- Produces:
  - `MemoryBlock shapershell::ShaperShellState::pack(const MemoryBlock& sbState, const var& shellBlock)` / `bool unpack(const MemoryBlock&, MemoryBlock& sbState, var& shellBlock)`; format: magic `SPSH`, uint32 version 1, uint32 length + ShaperBox state, then JSON of the ShaperShell block (`presetId`, `presetName`, `panelOpen`, `lastSection`).
  - `PluginProcessor::loadPreset(const MemoryBlock& blob, const String& id, const String& name)`.
  - `int shapershell::migrateBanksPacks(const SbIndex&, BankLibrary&)`: creates one bank per `Banks@` pack, names without the trailing ` [BANK]`, in pack position order; writes `root/.migrated` and does nothing if it exists. Returns presets migrated.

- [ ] **Step 1:** Tests: pack/unpack round trip; unpack of a raw ShaperBox state (no `SPSH` magic, e.g. a project saved by Task 3's build) treats it all as ShaperBox state; migration of a fixture with 2 packs creates 2 banks with stripped names in position order, and a second call returns 0. Run, expect FAIL.
- [ ] **Step 2:** Implement `ShaperShellState`, `Migration`.
- [ ] **Step 3:** Proxy parameters: at construction, create one `ProxyParameter` per ShaperBox parameter (same name, same order, same default and normalized range), forwarding get/set to the hosted instance and listening for its changes (reported to the host with begin/end gesture). The list is created from a fresh ShaperBox instance; if ShaperBox fails to load, create the same number of placeholder parameters from a cached list at `~/Music/ShaperShell/params-<format>.json` written on the last successful load, so automation lanes survive.
- [ ] **Step 4:** ShaperBox-missing behaviour: if `load()` fails, `processBlock` passes audio through, `getStateInformation` returns the last unpacked state unchanged. Test: with a processor constructed with a fake loader that fails, set state X, get state → bytes equal X; process a buffer → output equals input.
- [ ] **Step 5:** `sbprobe nulltest` extended: also load the preset through `loadPreset` in ShaperShell (not via `setStateInformation`) for 3 bank presets, including one sidechain-triggered (feed a click track to the sidechain bus) and one MIDI-triggered (feed note-ons every beat). Expected: `peak diff <= 1e-6` each.
- [ ] **Step 6:** All tests pass. Commit `feat(plugin): state, proxy parameters, preset loading, migration`.

### Task 14: Browser UI

**Files:**
- Create: `src/ui/BrowserPanel.h/.cpp`, `src/ui/SectionView.h/.cpp` (wrapping chip rows), `src/ui/PresetList.h/.cpp`, `src/ui/ImportDialog.h/.cpp`, `src/ui/LookAndFeel.h/.cpp`, `tests/ui_layout_test.cpp`
- Modify: `src/plugin/PluginEditor.*`

**Interfaces:**
- Consumes: `BankLibrary`, `ShaperBoxLibrary::refresh()`, `importFolder`, `PluginProcessor::loadPreset`, `migrateBanksPacks`, `UserLists`, `RandomPicker`, `exportBank`, `shaperBoxFxVersion`.
- Produces: `int shapershell::ui::layoutChips(const StringArray& labels, int width, Array<Rectangle<int>>& out)` (returns total height; pure function for testing).

- [ ] **Step 1:** Make a static mockup (HTML in the visual companion, or a screenshot of a JUCE prototype window) of the browser beside ShaperBox: sections Favourites / Recently used / Banks / ShaperBox categories / Community / My Presets / All, search, preset list with module dots and a heart per row, dice button, collapse strip, Import button. Show it to the user and apply their changes before Step 2.
- [ ] **Step 2:** Test `layoutChips`: 8 bank labels in 300 px wrap onto ≥2 rows and no rectangle exceeds 300 px width; total height grows with rows; a single label longer than the width is truncated to the width. Run, expect FAIL; implement; pass.
- [ ] **Step 3:** Build the panel per the approved mockup: whole panel in a `Viewport` (scrolls); search filters every section by name; click loads, Up/Down and prev/next buttons step; drag-and-drop of folders and the Import button open `ImportDialog` (editable bank name prefilled with `cleanBankName`, then the `ImportReport` summary); bank context menu: Rename, Move up/down, Move to Trash (confirm first); "Save to bank…" saves the current ShaperBox state; Refresh button calls `refresh()` on a background thread; first open runs `migrateBanksPacks` once; Favourites and Recently used are the first two sections (via `UserLists::existing`, so deleted presets are hidden); every load calls `noteLoaded`; the dice button picks from the presets currently listed (search results when a search is active); bank menu "Export as .fxp…" asks for a destination and calls `exportBank`; collapse to a 24 px strip resizes the window.
- [ ] **Step 4:** Manual check with the user in Ableton: all 8 banks visible and reachable, SPACELOVE included; search finds a preset in each section; import BIOSPHERE's folder from the USB as a new bank while Ableton is open; ShaperBox's own Save still works; a favourite and the recent list survive an Ableton restart; the dice stays within the selected bank or search; an exported `.fxp` dragged onto ShaperBox loads. Record results in `docs/gate-results.md`.
- [ ] **Step 5:** Commit `feat(ui): preset browser and importer`.

### Task 15: Themes

**Files:**
- Create: `src/core/Theme.h/.cpp`, `src/ui/ThemeEditor.h/.cpp`, `resources/themes/Original.json`, `resources/themes/Light.json`, one more built-in theme JSON, `tests/theme_test.cpp`
- Modify: `src/ui/LookAndFeel.*`, `src/plugin/PluginEditor.*`

**Interfaces:**
- Consumes: `docs/shaperbox-palette.json` and the Task 4 result; `EditorRecolour`.
- Produces:
  ```cpp
  struct shapershell::ThemeSlot { String id; Colour original; std::optional<Colour> mapped; };
  struct shapershell::Theme { String name; Array<ThemeSlot> slots; };
  class shapershell::ThemeStore : public ChangeBroadcaster {   // one per process (SharedResourcePointer) so every instance follows
    explicit ThemeStore(File dir);                // default ~/Music/ShaperShell/Themes; active name in ~/Music/ShaperShell/settings.json
    Array<Theme> all() const; Theme active() const; void setActive(const String& name);
    bool save(const Theme&); bool rename(const String& from, const String& to); bool duplicate(const String& name); bool trash(const String& name);
  };
  MemoryBlock shapershell::buildCube(const Theme&, int size = 32);   // RGBA float, CIColorCube order
  ```

- [ ] **Step 1:** Tests: a theme mapping the background slot to white and the text slot to near-black makes the grey halfway between ShaperBox's background and text map to a grey halfway between white and near-black (within 3/255), i.e. no halos under a light theme; `buildCube(Original)` is the identity (every lattice point within 1/255); a slot's original colour maps to its target within 2/255; a colour far from every slot (distance > 0.3 in RGB) is unchanged within 2/255; the colour halfway between two slot originals maps between their two targets (each channel within the targets' range ± 2/255); built-in "Original" cannot be renamed or trashed; `setActive` notifies a second listener in the same process; the active theme persists across a new `ThemeStore`. Run, expect FAIL.
- [ ] **Step 2:** Implement. Cube algorithm, per lattice colour `c`:
  - Neutral part: the neutral slots (saturation < 0.15) sorted by lightness form a ramp, with implicit end points black → black and white → white unless a slot covers them. `n(c)` = the colour found by interpolating linearly between the two ramp slots whose originals bracket `c`'s lightness, using their mapped colours (an unmapped slot maps to its original).
  - Accent part: for saturated slots, `wᵢ = exp(−d(c, originalᵢ)² / (2·0.12²))` with `d` measured in hue/saturation (hue wraps), and `a(c) = Σ wᵢ·(mappedᵢ − originalᵢ)` scaled by `c`'s brightness relative to originalᵢ.
  - Output = mix of `n(c)` and `c + a(c)` by `c`'s saturation (0 → neutral part only, ≥ 0.4 → accent part only), clamped to [0,1].
- [ ] **Step 3:** Theme editor (opened from a palette button in the browser header): slot list with swatch, colour picker and "original" toggle, live preview, save / rename / duplicate / move to Trash (confirm). `LookAndFeel` draws the browser from the active theme. `PluginEditor` sets `EditorRecolour` from `buildCube(active)` unless Task 4 recorded "browser only".
- [ ] **Step 4:** Manual check with the user: switch themes with two ShaperShell instances open (both follow), edit a slot (live), reopen Ableton (theme kept), ShaperBox editing unaffected. Record.
- [ ] **Step 5:** Commit `feat(ui): themes`.

### Task 16: Final verification

**Files:**
- Modify: `docs/gate-results.md`

- [ ] **Step 1:** `ctest --test-dir build -C Release` (with `SHAPERSHELL_REAL_BANKS=1`). Expected: all pass, including 685/685 extraction.
- [ ] **Step 2:** Preset fidelity: for 20 presets spread across all 8 banks, `loadPreset` then `getState`, decode, compare to the source file's decoded ValueTree. Expected: 20/20 identical (ignoring the volatile properties listed in Task 2).
- [ ] **Step 3:** `auval -v aufx SpSh Seto` → `AU VALIDATION SUCCEEDED`.
- [ ] **Step 4:** Recall, with the user: an Ableton project with ShaperShell (a bank preset loaded, one automated ShaperBox parameter) saved, closed, reopened. Same preset name shown, same sound, automation plays back. Record.
- [ ] **Step 5:** `[real]` export of BIOSPHERE byte-identical (Task 12 test) passes in the Release build.
- [ ] **Step 6:** Commit `test: final verification`.
