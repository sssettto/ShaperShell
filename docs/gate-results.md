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
