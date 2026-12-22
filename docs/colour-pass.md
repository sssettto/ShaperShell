# Pass 2 · Colours and surfaces

Compared the installed-plugin Presets capture B with the actual ShaperShell editor browser rendered off-screen at 1× and 2× using sbprobe uisnap in editor mode. ShaperBox VST3 was loaded at 1316 × 793 including the drawer handle. The reference sheet uses crops of B at native resolution and half size. The colour checks use B at original resolution converted from embedded Display to sRGB with Pillow ImageCms, avoiding downsampling artefacts.

## Measured

All 15 colours below occurred in the corresponding reference and editor regions at both raster scales. The samples cover solid pixels, not a whole-image match.

| Region | sRGB |
|---|---|
| Search fill, edge, placeholder | #000000, #46464A, #89898D |
| Filter surface, chip, group label, chip label | #18181B, #38383C, #D0D0D0, #C2C2C3 |
| Selection fill, perimeter, label | #1F1F23, #EC7811, #FFFFFF |
| Collection heading | #F2F2F2 |
| Results surface and text | #0F0F12, #B2B2B2 |
| Scroll thumb and footer | #555555, #38383B |

The results heading transitions from #0B0B0E to the list surface. The Studio fixture confirms the dark fill continues through empty space. All 13 chip rows in All have unchanged horizontal spans at their centre lines compared with pass 1 at both scales. Wrapping and truncation remain for geometry review.

## Derived

The drawer uses the chain bed and header control colours for its rail and tab. Import and save actions use the neutral header control surface. Disabled commands lose the filled background. Origin metadata uses the search hint colour. The favourite uses the red header heart and module colours follow chooser C. The All capture contains no active row favourite. The measurements do not establish hover, focus or pressed behaviour. No live DAW test was performed.
