# Gate results

## Dependencies
- JUCE 9.0.7 (git tag), Catch2 v3.16.1 (git tag), via CMake FetchContent.


## Gate 1: state form ShaperBox accepts (2026-12-20) — PASSED

ShaperBox 3.6.3, loaded by `sbprobe` (JUCE 9.0.7 hosting), Ableton running at the same time.

**Host-side state forms** (what `getStateInformation` returns through JUCE hosting):
- AU: a binary property list (AU ClassInfo). Keys: `data` (AU parameter snapshot, 23660 bytes), `element-name`, `jucePluginState`, `manufacturer`, `name`, `subtype`, `type` (`aumf`), `version`. `jucePluginState` is exactly the preset blob (`#zip#\0` + zlib ValueTree).
- VST3: JUCE `copyXmlToBinary` form (`VC2!` + uint32 length + XML + NUL). XML `<VST3PluginState><IComponent>` holds JUCE base64 of the component state = preset blob + JUCE private-data trailer (int64 0, ValueTree `JUCEPrivateData{Bypass}`, int64 size, `"JUCEPrivateData"`).
- Wrapper (`src/host/StateWrap.mm`): AU → replace `jucePluginState` in the current ClassInfo plist; VST3 → replace the component state with blob + current trailer. Unit-tested.
- Volatile property between two reads with no change: `PluginState@timestamp` only.

**Round trips** (set preset, read back, compare decoded trees):

| Preset | Format version | AU | VST3 |
|---|---|---|---|
| `fixtures/state.dat` (user's own) | 75 | IDENTICAL | IDENTICAL |
| BIOSPHERE `ASPEN (jasper).fxp` | 75 | IDENTICAL | IDENTICAL |
| SPACELOVE `CTRL_SHIFT_ESC` `.fst` | 59 | upgraded to 75 | upgraded to 75 |
| GOXAN `Wave.fst` | 56 | upgraded to 75 | upgraded to 75 |

Older presets are upgraded by ShaperBox itself on load (new modules and settings added, `version`/metadata rewritten, unused modules such as Reverb/Delay/Noise rebuilt to the new structure, saved-wave list restructured, UI selection `selectedWaveButton` reset). This is ShaperBox's own load path, the same one any host restore uses. For both old presets:
- AU result == VST3 result (decoded trees equal, `timestamp` aside);
- loading the upgraded state again returns it IDENTICAL (stable).

Sound-level equivalence with ShaperBox loaded directly is checked by the Gate 2 null test and the user's Ableton check.

## Gate 2: ShaperShell hosts ShaperBox (2026-12-20)

### Automated (PASSED)
- `HostedShaperBox` loads ShaperBox AU (`AudioUnit:Effects/aumf,CGL3,Cabl`) and VST3; 4 inputs (main + sidechain), 2 outputs. Unit-tested (`[shaperbox]`).
- ShaperShell AU (`aumf SpSh Seto`) and VST3 built, ad-hoc signed, installed to `~/Library/Audio/Plug-Ins`. `auval -v aumf SpSh Seto`: AU VALIDATION SUCCEEDED.
- Null test (`sbprobe nulltest`, 10 s seeded noise, 120 BPM play head, 44.1 kHz / 512): ShaperBox direct vs. through ShaperShell, same preset.

| Preset | AU peak diff | VST3 peak diff |
|---|---|---|
| user's test preset (v75) | 0 | 0 |
| BIOSPHERE ASPEN (v75) | 0 | 0 |
| SPACELOVE CTRL_SHIFT_ESC (v59) | 0 | 0 |
| test, + sidechain clicks + MIDI note per beat | 0 | 0 |
| SPACELOVE, + sidechain clicks + MIDI note per beat | 0 | 0 |

ShaperBox vs. a second ShaperBox instance also gives 0 for presets without the Noise module.

**Trigger presets** (audio-triggered from the sidechain: SPACELOVE HEADPHONE, DEC0DER, RULE34), each run twice with sidechain clicks every 0.5 s and a MIDI note per beat, plus the three presets above: **peak diff 0 in all 24 runs (AU and VST3)**.
- HEADPHONE and DEC0DER use the Noise module, which is random: ShaperBox differs from *itself* run to run (peak diff ≈ 0.2–0.3). With Noise switched off in the preset (`nonoise`), ShaperBox vs ShaperBox and ShaperBox vs ShaperShell are both bit-exact. So the only differences come from ShaperBox's own random noise.
- Harness finding: VST3 ignores enabling the sidechain bus after `prepareToPlay`; `sbprobe` now enables buses first (ShaperShell's `HostedShaperBox` already did).
- Test-harness finding: ShaperShell's own host-side state nests ShaperBox's host-side state one level down (AU: plist inside `jucePluginState`; VST3: inside the component state).

### In Ableton, with the user (PASSED)
2026-12-20: the user tested ShaperShell in Ableton Live 12 (editor and licence, shape editing, sidechain-triggered HEADPHONE preset, MIDI triggering, window following ShaperBox's scale, VST3 version) and reported: "seems to work!".

## Gate 3: theming check (2026-12-20) — PASSED

- `EditorRecolour` attaches a `CIColorCube` filter (`layerUsesCoreImageFilters`) to every native subview of ShaperShell's editor peer, i.e. ShaperBox's editor view.
- With the test cube (all hues rotated 180°), the user opened ShaperShell in Ableton and sent a screenshot: ShaperBox's editor was recoloured (orange logo → cyan, Time green → purple, greys unchanged). User: "looks like it worked". Editing and animation were not reported on separately; Task 15's manual check covers them again.
- Palette measured from two user screenshots (browser and Time editor) with `tools/palette.py`: `docs/shaperbox-palette.json` (21 slots).
- Result: theming applies to ShaperBox's editor (not browser-only).

## Task 14: browser in Ableton (2026-12-20)

- User opened ShaperShell in Ableton after the update: "seems to work!" Screenshot shows all
  8 banks wrapped onto rows, BIOSPHERE selected with its 50 presets, ASPEN loaded in ShaperBox,
  Recently used = 16 (presets were loaded from the browser).
- Not separately reported yet: import while Ableton is open, Trash, dice, ShaperBox's own Save,
  .fxp export drag-in, favourites surviving a restart.
- Issue raised: the browser makes the window wider, pushing ShaperBox's editor off the screen.

## Drawer workflows

The Debug AU and VST3 builds installed successfully. CTest passed 93 tests with three optional real-library checks skipped. Apple Audio Unit validation passed for `aumf SpSh Seto`.

The drawer snapshots used a temporary sample bank. They show the handle arrows, bank header, and two-row footer. The preset probe found only the root timestamp changed in three public fixture round-trips. The processor integration test verified that a ShaperBox master mix change marks the sound edited.

The first New preset action captures the default sound on the message thread because plug-in creation can depend on it. The button displays Preparing before the capture. Subsequent uses load the cached state.

The Ableton interaction check is pending. Check closed-handle navigation, edited state and Revert, Save as into a new bank, Save in place, protected imported-bank Save, Undo, preset and bank menus, New preset, and drag copy and reorder.

## Random chain

`sbprobe chains <n> [au|vst3]` builds chains from the installed library, loads each into ShaperBox and checks that the modules, order and settings survive. 800 chains (400 AU, 400 VST3) all did. Before the fix, 25 of 720 lost a drawn shape: shapes linked to a preset's user wave slots reload from the slot, so chains unlink them. A chain took about 220 ms with four probes running at once.

The release candidate checks below include Ableton.

## Random chain release candidate checks

Release build on Apple silicon with ShaperBox 3.6.3. All 124 tests passed with
`SHAPERSHELL_REAL_BANKS=1`, including the USB and live library fixtures. Both installed
bundles matched the Release output, verified with codesign, and opened in the test host.
AU validation passed. Three seconds of seeded input with MIDI, sidechain and Noise
disabled gave zero peak difference for both installed wrappers against ShaperBox.

Run `SHAPERSHELL_STRESS_AUDIO=1 sbprobe chains 100 au` and repeat with `vst3`.
The probe sends seeded noise, sidechain clicks and MIDI into ShaperBox for two seconds
per generated chain at 44.1 kHz, 512 samples per block, 120 BPM. It pumps messages
for 250 ms before rendering to allow asynchronous resources to load.

| Format | State mismatches | Silent | Nonfinite | Peaks above 0 dBFS | Highest peak | Mean build |
|---|---:|---:|---:|---:|---:|---:|
| AU | 0 | 0 | 0 | 11/100 | 2.595 | 136 ms |
| VST3 | 0 | 0 | 0 | 10/100 | 2.595 | 118 ms |

Build times measure the synchronous workshop under concurrent probe load. The UI
runs planning, file reads, validation and assembly on the worker and yields between
hosted conversions. Times above do not measure UI stalls. Both 1× and 2× captures
completed for the isolated drawer and hosted editor.

An earlier unseeded run without a settling interval had two silent renders out of
100, both using send reverbs. The different samples do not establish the cause.
Allow headroom when auditioning. No gain adjustment or output limiter was added.

Fresh Ableton Live 12.4.17, installed VST3, 44.1 kHz, 120 BPM. A temporary
JUCE drawer probe generated two chains for disposable Live sets. With a
−40.8 dB pulse and the track muted downstream, Live measured −36.3 dB
for the DynVerb SEND chain and −28.2 dB for Motionverb SEND. Both saved
sets retained the original chain ID, name, recipe and baseline. Live reported
the DynVerb editor opening and closing during playback. Reopening the saved
DynVerb set reproduced the −36.3 dB peak. These are meter checks only.

Still pending in Live's floating editor during looping playback: generate a
chain, inspect its recipe, edit it, generate again and Undo to recover the edit.
Repeat after closing and reopening the editor and after saving and reopening
the set. The automation could only interact with Live's main window.

## Delay compensation

ShaperBox adds a delay that depends on the preset. In a sample of 127 bank presets (VST3,
44.1 kHz) it was 16 samples for 117 and 1,074 to 2,644 samples for the other ten. ShaperShell
used to report none, so tracks using it played late. It now follows ShaperBox's figure as it
changes, and delays bypassed audio to match. Tested in both hosted formats, not yet in Live.

This is ShaperBox's processing delay, not the delays a Time wave makes on purpose. With only
Time left on, all 136 sampled presets that use it reported 16 samples, whatever their wave. The larger
figures came mostly from Pitch: all nine sampled presets using it were high, and switching it off
brought them back to 16. The other two were a Reverb preset and one with no single cause.
