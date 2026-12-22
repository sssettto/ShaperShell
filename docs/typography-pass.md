# Pass 1 · Browser typography

## Before implementation

HEAD 0dbb95e matches the [14 recorded discrepancies](ui-fidelity-audit.md). The [design system](shaperbox-design-system.md) supplies the measurement tables. Rechecked the three original Display PNGs with Pillow. In B, thresholding grayscale above 85 gives these ink bounds, measured from the upper left.

| Sample | x, y | Width × height |
|---|---|---|
| BANKS | 200, 612 | 102 × 21 |
| BIOSPHERE selector | 489, 668 | 156 × 22 |
| BIOSPHERE including 50 | 1616, 370 | 452 × 45 |
| Search | 1625, 463 | 95 × 22 |
| ASPEN [BIOSPHERE] | 1613, 577 | 299 × 27 |

B shows the orange outlined bank and white label, a black search field, #18181B filters and #0F0F12 list. The 12 indicator columns repeat at about 32.5 px and rows at 67.5 px. The close X spans about 33 px. C and E show different heart fills. Hover, focus, press and drag cannot be distinguished in these stills. Font family, antialiasing, zoom and exact vector construction are inferred or unknown.

## JUCE review

- BrowserPanel uses one 13-unit label for title and count. SectionView uses 11 for groups and 12 for selectors. PresetList uses 12.5 for results and 11 for origin. No role chooses a family. Test Verdana against B at an inferred two pixels per unit. Use the title and adjacent smaller number as the model for collection counts. Preserve the case of library data.
- Palette and paint code retain bright body text, shared surfaces, oversized orange areas, mismatched module and heart colours, selection fill and scrollbar differences (audit 3, 6–8, 13–14).
- Drawer, SectionView and PresetList retain full-height coverage, stacked scrolling, capsule corners, tight pitch, shifting names, packed dots and reserved origin width (1–2, 5–6, 8).
- BrowserPanel and LookAndFeel retain duplicate import actions, crowded search, mixed command sizes, missing discovery imagery and prominent disabled save controls (9–12). Keep audition, undo, wrapping and window footprint intact while reviewing later passes.

The [commercial review](commercial-ui-review.md) calls for title hierarchy and stable scanning. The [workflow evaluation](production-workflow-ux-review.md) prioritises visible results on laptops. Record any extra wrapping from new metrics separately from later layout work.

## Results

Verdana is an approximation. The title uses the available width beside the bank actions with a separate bold count. The smaller search size preserves “Search all presets”. Library names keep their original case. Colour and geometry remain unchanged.

| Grayscale >85, 2× | B | Before | After |
|---|---|---|---|
| Search prefix | 95 × 22 | 67 × 18 | 87 × 20 |
| Banks group | 102 × 21 | 51 × 15 | 102 × 21 |
| BIOSPHERE selector | 156 × 22 | 105 × 17 | 155 × 23 |
| BIOSPHERE title alone | 376 × 45 | 111 × 18 | 217 × 27 |
| ASPEN [BIOSPHERE] | 299 × 27 | 194 × 20 | 298 × 29 |

Pillow comparison uses crops from B and JUCE renders of a temporary three-entry Studio copy with matching strings. The B reference at 1× is downsampled. The 1× BANKS and result measures are 51 × 11 and 149 × 15 versus 51 × 11 and 149 × 14. These scales test rasterisation at fixed logical bounds. No second native zoom was available.

The All view wraps onto three additional chip lines, shifting the first result down 81 logical units and increasing truncation. This is the main open tradeoff for layout review. Selector counts still share the name style. The compact title does not reach reference size for long names.

For an editor capture run `SHAPERSHELL_SNAPSHOT_SCALE=2 sbprobe uisnap /tmp/editor.png 300 790 editor` and repeat at 1. The real editor supplies its dimensions (1316 × 793 here). The installed VST3 loaded and its enclosing ShaperShell browser matched the 300 × 790 All render through y=725 logical at both scales. The footer starts three units lower. The separate native editorwin probe exited 139 on window presentation with both plugin formats. Live host appearance and behaviour remain unverified.
