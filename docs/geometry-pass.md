# Pass 3 · Geometry, spacing and alignment

Compared browser screenshot B with 1× and 2× off-screen JUCE captures. All uses the actual editor hosting the installed VST3 at 1316 × 793. The isolated BIOSPHERE browser uses a temporary copy of the installed 50-preset bank. The 1× reference is a half-size rendering of B. These are raster scales at fixed logical size.

| Dimension in 2× pixels | Reference B | Pass 3 |
|---|---:|---:|
| Chip height | 62–63 | 62 |
| Horizontal padding | ≈25 | 24 |
| Chip gap | 12–13 | 12 |
| Corner radius (estimated in B) | 7–8 | 7.5 |
| Result pitch | 67–68 | 68 |
| Dot diameter / column pitch | 20 / 32.5 | 20 / 32.5 |
| Scrollbar thumb width | 20 | 20 |
| Search height | 65 | 64 |

The browser width is capped at 595 logical units, comprising the measured 543-unit results pane and 52 for menu and favourite actions. The wider overlay covers more of the hosted editor without changing its size. The header, group labels, collection title and result names use a common text inset. The drawer travel and close boundary use the available width on either side.

All shows six chip rows instead of thirteen. All nine complete results fit by name, including DANCEBABYDANCE 15DOPPELGANGER. Origins appear inline only when the whole suffix fits. Long entries can still ellipsise, with the full name and origin available by tooltip. The 12 fixed indicator columns retain empty slots. All 144 centre samples across ASPEN through ELIXIR matched the converted reference at each scale.

The isolated BIOSPHERE capture fits twelve complete results compared with fifteen in B. The full library shows nine complete results because filters still stack above the list. Search placement, duplicate actions, footer and overall layout remain for later review. The native DAW window and live pointer behaviour were not tested.
