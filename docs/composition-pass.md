# Pass 6 · Browser composition

The browser overlay spans the workspace. At the installed editor’s 1316 × 793 logical size, the upper 114 units and bottom 30 remain exposed. These offsets are inferred from the reference header, chain and shared footer. They scale with editor height. The existing 16-unit handle and host window dimensions are unchanged.

## Comparison

| Measure | Installed browser B | Pass 6 |
|---|---:|---:|
| Workspace, logical units at assumed 2× | ≈1298 × 647 | 1300 × 649 |
| Discovery / results width | 58% / 42% | 54% / 46% |
| Complete results at the reference size | 15 | 15 |
| First row centre relative to workspace top | 157.5 | 156 |
| Row pitch | 33.75 | 34 |
| Module indicator columns | 12 | 12 |

Results retain 52 extra units for ShaperShell’s heart and menu. This preserves the names that clipped at the exact reference width. BIOSPHERE shows its name above the results. Row origins are still reserved for mixed collections. The management actions and save controls remain available. The collection sheet and category thumbnails are original generated artwork, embedded with JUCE BinaryData. The shelf and filters scroll independently of the result viewport. On smaller editors banners can stack within the discovery pane and the name column takes priority over the origin.

## Verification

The Debug sbprobe hosted the installed ShaperBox VST3. The actual ShaperShell editor browser rendered off-screen at 1× and 2× using the real All and BIOSPHERE collections. These are two raster scales at one logical size. Additional isolated layouts used 812 × 406 and 520 × 393 browser sizes. The composition overview uses the scaled workspace image saved before the temporary original disappeared. The earlier lossless sRGB results crop from the original screenshot supplied the pixel comparison.

- All 15 rows from ASPEN through GLACIER were fully visible. All 180 indicator centres matched B at each raster scale.
- Scrolling filters changed pixels only in the left pane. Scrolling results changed pixels only below the right header. Clearing the simulated interaction states restored the original image exactly at both scales.
- The All collection showed 15 complete rows with no clipped names in the initial view. Longer names elsewhere may still ellipsise. Small editors show fewer rows.
- The build succeeded. 99 tests passed and three external-data tests were skipped. No live DAW test was performed. Native overlay positioning, host focus and pointer routing still require an in-host check.

To reproduce the editor render, run `SHAPERSHELL_SNAPSHOT_SCALE=2 sbprobe uisnap /tmp/biosphere.png 1300 649 editor:bank:BIOSPHERE` and repeat at 1. The editor supplies its actual bounds. Set `SHAPERSHELL_SNAPSHOT_STATES=1` for the scroll and pointer checks.
