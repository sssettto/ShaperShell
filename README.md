# Unbox

An AU/VST3 plugin for macOS that hosts your own installed copy of **ShaperBox 3** and puts a
better preset browser beside it.

ShaperBox's editor and sound are untouched: Unbox loads the real plugin and shows its
editor as-is. Next to it is a browser that:

- scrolls, and wraps bank names onto as many rows as they need
- can keep the banks and categories in place while the presets scroll (in the gear settings)
- imports banks by choosing or dragging in one or more folders (`.fst`, `.fxp`, `.vstpreset`, `.aupreset`),
  without changing the folders
- searches every preset at once: your banks, ShaperBox's categories, community and your own presets
- keeps favourites and recently used presets across all banks
- shuffles through each distinct preset in the current list once before repeating, without scrolling.
  Use the curved arrows beside the dice to revisit earlier picks or move forward again
- builds random chains: 2–6 Shapers, each from a random preset in
  the list you're viewing, or in the banks you tick from the arrow beside the button. It
  learns which Shapers your banks use, which go together and what order they go in, and a
  wildness setting, from Safe to Chaotic, decides how closely it sticks to that. Each gets a
  name like "Silent Glacier". Hover it to see where each Shaper came from; the curved arrows go
  back to earlier chains. History lasts for the plugin instance, including when you close and
  reopen the editor. Save a chain to a bank if you want to keep it across sessions. A project
  saves the current sound and its recipe.

  Choosing a different preset while the button says Building cancels the pending result.
  If you select banks, only those banks supply Shapers. Choose **The list I'm viewing** to
  return to using the current list. Wildness controls how closely the chain follows your banks'
  patterns. It doesn't limit the output level.
- exports a bank as a folder of `.fxp` files

Unbox needs ShaperBox 3 installed and licensed on the same Mac. It doesn't include or
change any part of ShaperBox. It reads ShaperBox's preset library but never writes to it.

**Not affiliated with or endorsed by Cableguys.** ShaperBox is a product of Cableguys.

## macOS installer

See [installation, updates and packaging](docs/distribution.md). The installer is in testing.

## Building

Requirements: macOS 13 or later on Apple silicon, Xcode, CMake 3.25 or later, ShaperBox 3.
JUCE and Catch2 are fetched by CMake.

```bash
cmake -B build -G Xcode
cmake --build build --target ShaperShell_AU ShaperShell_VST3
```

The plugins are copied to `~/Library/Audio/Plug-Ins/Components` and `~/Library/Audio/Plug-Ins/VST3`.

## Where things are kept

- Imported banks: `~/Music/Unbox/Banks`
- Favourites and recently used: `~/Music/Unbox/favourites.json`, `recent.json`

Unbox was first called ShaperShell. If you have `~/Music/ShaperShell` and no `~/Music/Unbox`, it
keeps using the old folder. The code and build targets still use the old name.

## Tests

```bash
cmake --build build --target shapershell_tests
ctest --test-dir build -C Debug
```

Tests tagged `[shaperbox]` load the installed ShaperBox. Some tests use presets from paid
banks, which aren't in this repo; they're skipped unless those files are in
`tests/fixtures/private`.

## Licence

Copyright © 2026 seto. All rights reserved. You're welcome to read the code, but please ask
before you reuse it.

Unbox is made with [JUCE](https://juce.com), under the JUCE Starter licence. The installed plugins
carry the notices for the other code JUCE includes, in `Contents/Resources`.

## Layout

- `src/core`: preset extraction, bank library, importer, export, ShaperBox library index
- `src/host`: hosting ShaperBox, the drawer's native view
- `src/plugin`: the plugin processor and editor
- `src/ui`: the browser
- `tools/sbprobe`: a command-line probe used for null tests and checks
- `docs/`: design, plan and gate results
