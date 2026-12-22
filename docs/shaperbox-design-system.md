# ShaperBox 3 visual design system

**Measured (M)** denotes visible features, pixel samples and distances derived from the PNGs. **Inferred (I)** denotes likely design intent, font matches or fitted geometry. **Unknown (U)** denotes limits of the captures. A label applies to the whole paragraph, list item or indicated table column. All coordinates are in screenshot pixels from the upper left, x rightward and y downward. Approximate measurements include partially covered edges.

## Reference frames

| ID | M · Screenshot 2026-12-21, local filename time | M · PNG size | M · First full plugin surface pixel | M · View |
|---|---|---|---|---|
| C | 7.52.23 PM | 2624 × 1648 | 10,52 | Shapers & Tools |
| B | 7.52.44 PM | 2622 × 1640 | 10,46 | Presets, BIOSPHERE bank |
| E | 7.53.16 PM | 2626 × 1646 | 14,50 | Time editor, AZURE |

**M** Pillow was used to inspect embedded profiles, count colours in cropped regions, sample dot centres, scan runs of equal RGB across boundaries and measure glyph masks. The host title bar and desktop are excluded. The common interior spans 2596 px. To compare positions with E, shift C by (+4, −2) and B by (+4, +4).

**I** The organizing principle is a stable global header and module strip above a replaceable workspace. Colour identifies the module across views. Surface continuity identifies the open tab. Brightness and stroke weight distinguish editable data from background references.

## Semantic colour inventory

**M** Hex values below are stored 8-bit RGB in the PNGs’ embedded **Display** profile unless marked sRGB. The sRGB column uses Pillow ImageCms with the embedded source profile and an sRGB destination. Samples are flat interiors or representative composited pixels. Photographs, host chrome and incidental raster edge shades are excluded.

| M · C label, in reading order | M · C icon, Display | M · sRGB | M · B filter dot at y=479, Display | M · E tab, Display |
|---|---|---|---|---|
| Time | #8CC758 | #79C944 | #4C6931 | #8CC758 |
| Pitch | #CC48E7 | #DD3AEF | #6B297A | #8C389B |
| Drive | #EB5149 | #FF403F | #7A2D2B | — |
| Noise | #6C6EF6 | #6C6EFF | #3B3D81 | — |
| Filter | #63AAEF | #47ACF5 | #365B7E | — |
| Liquid | #6ED1BC | #3ED4BB | #3B6E64 | — |
| Crush | #9A56F6 | #A552FF | #523181 | — |
| Volume | #FAE258 | #FFE12F | #82772F | #BAA342 |
| Pan | #D76544 | #E85C38 | #713828 | #A24328 |
| Reverb | #76DF80 | #43E274 | #3F7546 | — |
| Width | #DA569E | #EC49A1 | #733055 | — |
| Compressor / Oscilloscope | #DD7E33 | #EC7811 | #74451C | — |

**M** Dashes indicate absent tabs. The B result dots repeat the bright C colours where present. AZURE at y=724 has green, magenta, yellow and red-orange dots. E displays Pitch, Volume, Time and Pan in that order.

**I** The twelve dot columns follow the chooser’s eleven shapers plus orange. Their positions encode identity independently of chain order. **U** The precise meaning of orange and whether both tools contribute are unresolved.

| M · Visible role | M · Display RGB |
|---|---|
| Common top and bottom bars, B close button | #38383B |
| Power disc and preset well / header buttons and Master Mix | #28282C / #46464A |
| Chain bed, C cards, E small grid, MIDI Switch well | #1E1E22 |
| Workspace floor in C, B list body and E graph | #0F0F12 |
| C tool divider / shortcut chips | #19191C / #2F2F32 |
| E open tab, parameters backing and palette / recessed fields, other tabs, tool and wave buttons | #2E2E32 / #141418 |
| B category shelf / filter area / chips / outlined chip interior | #202024 / #18181B / #38383C / #1F1F23 |
| B list heading gradient samples / search fill and edge | #0B0B0E through #0F0F12 / #000000 and #46464A |
| B empty dot / scrollbar thumb | #202023 / #555555 |
| Global logo, power, master level, bank outline and tool icons | #DD7E33 |
| Header heart on Init / on AZURE / B filter heart | #EB5149 / #3F3F43 / #652726 |
| E values, common icons and wave previews / parameter captions / Master Mix caption | #AFAFB2 / #7E7E82 / #919194 |
| E axis text / faint history arrows / settings gear | #3D3D41 / #38383B / #4E4E51 |
| C and B section titles / B group labels / chip labels / outlined chip text | #BABABE / #D0D0D0 / #C2C2C3 / #FFFFFF |
| B bank heading / result text / search hint | #F2F2F2 / #B2B2B2 / #89898D |
| E minor and intermediate grid / stronger horizontal at (1499,1144) | #1A1A1C and #29292A / #3D3D3E |
| E hatch / diagonal guide / faint gold trace | #19191C / #232325 / #1A1915 |
| E horizontal overlays at x=1500, y=796 and 970 | #3B393B / #362D2F |
| E node face and halo samples / miniature grid samples | #F1F1F1 and #060607 / #303033 and #353539 |
| C secondary arcs in Pan and Reverb / E secondary Pan arcs | #54322B and #3E6B46 / #3D221B |

**U** Exact foreground alpha, blend order, original design-space values and colours for unseen states cannot be recovered uniquely from the composites.

## Typography

**M** Ink bounds below use Pillow grayscale >85 for bright text and >55 for the axis and Basic. They include descenders where present. These are visible ink dimensions, independent of layout boxes.

| M · Role and sample | M · Ink W × H | I · Approximate font size and weight |
|---|---|---|
| C shaper names, Time / Pitch | 154 × 48 / 143 × 50 | 64 regular |
| C utility name, Compressor | 257 × 41 | 44 regular |
| C SHAPERS & TOOLS / B PRESETS | 450 × 33 / 210 × 33 | 44 bold |
| B BIOSPHERE heading | 376 × 45 | 59–60 bold |
| B BANKS / BIOSPHERE chip | 102 × 21 / 156 × 22 | 28 bold / 28 regular |
| B ASPEN [BIOSPHERE] | 299 × 27 | 29 regular |
| E Time tab / Basic category | 69 × 22 / 68 × 21 | 29 / 27–28 regular |
| E Time Range / As LFO Length | 133 × 21 / 221 × 31 | 23 / 31 regular |
| E 2/4 axis | 30 × 18 | 20 regular |

**I** Verdana Regular and Bold (roughly 400 and 700) are strong substitutes. The broad lowercase forms, crossbars on capital I and generous spacing support this match. Start with default tracking. The mixed-weight rounded ShaperBox wordmark and thin cableguys lettering appear custom.

**M** For comparison, local Pillow font bounds at 64 px give Time widths of 157 for Verdana, 142 for Arial and 140 for Tahoma. At 31 px, As LFO Length gives 224, 209 and 198 respectively. Font bounds include side bearings. E caption and value ink start at x=930, y=322 and 370. B results repeat at 67–68 px intervals.

**U** Actual family, hinting, kerning, tracking, em size, line boxes, baseline offsets and display scale are unconfirmed.

## Layout, spacing and density

### Shared shell

**M** In E the header occupies y=50–157 (108 px), chain y=158–277 (120), parameters y=278–582 (305), editor and actions y=583–1439 (857), palette y=1440–1570 (131) and footer about 60 px. C and B replace the area below the chain while retaining the footer. The header anchors power and branding left, controls centrally and the maker’s mark right.

| M · E component | M · Approximate geometry |
|---|---|
| Power, menu, help, circular arrows | 75 × 75, centre y=103, left edges 32, 805, 897, 1552 |
| Preset well | 548 × 75 at (989,65), heart left, two navigation chevrons right |
| Master Mix | 175 × 75 at (1645,65), vertical indicator 7–8 × 60 near right edge |
| Chain | 217–218 × 105 tiles at x≈20,245,470,695, y≈166, pitch 225, gap 7–8 |
| Open Time tab | Extends to y=278, filling the lower gap, plus sign centred near (1028,217) in the next slot |

**I** The most useful spacing increments are 7.5 px between compact buttons, 12.5–17.5 inside groups and 25 between panels. Alternating whole-pixel widths are consistent with fractional layout. **U** A universal base unit or conversion to logical points is unproven.

### C · Choosing a module

**M** Eleven shapers occupy a 4 + 4 + 3 grid. The two utility cards form a separate column. Title ink starts at (55,329). Cards start at x≈43,566,1088,1611 and y≈413,795,1178. Each is about 497.5 × 357.5 with 25 px gutters. The 358 px square utilities start at x≈2215. A rounded 12–13 px vertical rule at x≈2155 runs the full grid height with 47 px clear on each side.

**M** Time ink starts roughly 50 px in from the top and left. Its icon is centred near (293,610). Half-time is about 182 × 65, inset 17–18 from left and bottom. Sidechain and Trim share this bottom alignment with a 15 px gap. Empty card space remains where shortcuts are absent.

**I** Large coloured names and silhouettes support quick recognition. Repeated card heights keep the optional actions secondary without shifting the symbol.

### B · Browsing presets

**M** The left pane spans x≈10–1520 (58% of interior), with the list taking the remaining 42%. A dark 7–8 px band bounds the left content above and below. The shelf ends at y≈556. Three image banners start at x≈55,525,995, y=419, each 450 × 118 with 20 px gaps. Lower-left bold labels sit over darkened images.

**M** Filter thumbnails are about 112–113 square at x≈55. Text and chips align to x=198, leaving 30 px after each image. Groups repeat every 132–133 vertically. Chip rows start at y≈647,779,912,1044. Chips are 62–63 high with about 25 px horizontal padding and 12–13 px gaps. BIOSPHERE spans x≈463–670. The bank row clips at the pane boundary.

**M** List heading and results align near x=1613. The 75 px close square sits at (2495,309). Search is about 520 × 65 at (1605,444), with a heart to its left. Fifteen results fit from ASPEN to GLACIER. Each row has twelve 20 px dots at x≈2175.5 + 32.5 × column (zero-based), matching the filter row above. Row centres follow y≈589 + 67.5 × row. The scrollbar thumb is about 20 × 288 at (2585,559), with semicircular ends. There are no visible horizontal row rules.

**I** Fixed indicator columns make configurations comparable despite variable name lengths. The browser gives the bank title the strongest contrast, then groups filters with uppercase labels and imagery.

### E · Editing Time

| M · Component | M · Geometry and alignment |
|---|---|
| Bands | (37,303), 850 × 255. Green line 11 high at y=495–505, end handles clipped at panel edges |
| Time Range and Step Mode | (912,303), 375 × 115 and (1312,303), 312–313 × 115. Left inset ≈18, paired arrows near top right |
| Mini grid | (912,443), 713 × 115. Same outside edges as the two fields together. Five vertical marks at ≈171 px pitch and one horizontal centre line |
| Mix | (2394,303), 193 × 255. Centre x≈2491, thumb ≈23 diameter, track 12–13 wide from y≈364 to 503, value below |
| Drawing tools | Six ≈77–78 square buttons at x≈39, y≈686,771,856,1003,1088,1173. Gap ≈7–8 within groups and 70 between groups |
| Plot | x≈148–2581, y≈624–1319, about 2433 × 695. Time labels above and offsets left |
| Timing and mode strip | x≈142–907, y≈1345–1423, segmented by ≈5 px dark gaps. Expand button ≈43 square centred under tool column |
| Action row | Eight ≈67–68 square buttons from x≈1150 to 1792, centre y≈1384. Tighter gaps within pairs. Status flush with plot right |
| Palette | Ten category labels above nine previews and nine empty slots. Wells ≈127–128 × 57–58 at y≈1496 with 135 px pitch. Groups begin at x≈30 and 1387 |

**M** The upper controls share 25 px top, bottom and inter-panel gaps. Two 115 px rows plus one gap equal the 255 px Bands and Mix height. A wide empty region separates Step Mode from Mix. Plot labels 0, 2/4, 4/4, 6/4, 8/4 span four equal divisions of about 608 px. The fine grid has 64 columns and 16 rows, averaging 38 × 43.4. Intermediate verticals recur about every 152 px. The first low plateau spans about one such interval from x≈299 to 451.

**I** The graph dominates editing. Bright handles and the saturated curve carry the highest visual priority. Grid, hatch, secondary traces and axes recede in that order of purpose. The palette preserves equal slot sizes for populated and empty content.

## Edges and icon construction

**M** Most panels meet by fill contrast or exposed gutter. C card and E field corners reach full fill about 7–8 px down the left edge. B selected bank at y=675 has two solid orange pixels at x=463–464 plus a blended pixel at 465. Search has a thin grey perimeter about 1–2 px wide. The chain and parameter areas meet without a line under Time.

**I** Fit a 7–8 px radius to cards, fields, chips, tool buttons and wave wells, about 2.5 px for the bank outline thickness. Keep connected tab bottoms square. Power, dots and handles use circular geometry. **U** Exact path radii, stroke placement and vector corner smoothing are unavailable.

| M · Detail | M · Construction |
|---|---|
| Module marks | Time 368 × 131 in C versus 122 × 45 in E. C Filter horizontal stroke has 17 solid rows plus antialiasing. E module strokes have about 5–6 solid pixels |
| Shape vocabulary | Time joins a clock to steps. Pitch terminates in a filled note. Noise and Crush break into squares. Volume pairs a curve with five bars. Pan and Width use nested arcs. Pan and Reverb use darker echoes |
| Global actions | Menu has three ≈35 × 2–3 horizontal strokes about 12–13 apart. Help is a ≈35 diameter ring. Chevrons are open ≈10 × 20, close is a ≈33 square X. Plus is ≈28 square with 7–8 thick arms |
| Editing tools | Pointer and transport triangles are solid. Line tools use fine ≈2–3 strokes and hollow circular endpoints. Dashed marquee surrounds a filled rectangle. Wave previews use ≈3 px lines with angular joins |
| Graph | Green plateau at x=1535 has six solid rows plus edge pixels. Nodes have ≈20 px light discs in ≈29 px dark halos. Grid lines have ≈2 solid pixels plus fractional edges. Bands side guides show ≈10 px dashes and 12–13 px gaps |

**I** Module symbols scale to about one third in the chain, retaining their distinctive silhouettes. Rounded oscillations and arc ends coexist with squared step corners and flat bar ends. The interface uses thinner strokes for commands than for the data being edited.

## State evidence

| M · Visible contrast | I · Likely meaning | U · Unresolved |
|---|---|---|
| E Time joins its panel and retains full green. Pitch, Volume and Pan remain darker on isolated wells | Current module versus other loaded modules | Bypass appearance for an individual module |
| E pointer, Sync, Rev, Mix fill, band line, curve and stopped-playback text share green | Selected tool, mode and family inherit module hue | Hover, pressed and playing variants |
| B BIOSPHERE has orange perimeter and white text. Same name appears above results | Selected bank | Multi-select and keyboard focus |
| B bright and empty dots align with subdued header dots | Presence per result and available filters | Filter on, excluded and unavailable states |
| Init heart is red in C and B. AZURE heart is grey in E | Favourite on and off | Hover and pressed feedback |
| E left parameter arrows, history arrows and gear are faint compared with adjacent commands | Possibly disabled or unavailable | Whether each accepts input |
| E shows “Bypassed while playback is stopped” while global power remains orange | Playback-dependent bypass is communicated in text | Manual power-off styling |

**U** No matched pair isolates hover, pointer-down, keyboard focus or drag. Colour alone cannot establish interactivity. The asterisk after AZURE has no confirmed meaning here.

## Additional evidence needed

| U · Question | Requested capture or supporting evidence |
|---|---|
| Hover, pressed, focus and disabled styling | Same scene and cursor target at rest, hovered, held and released. Include keyboard focus on Search, a selected result, and undo before and after one edit |
| Active editing and playback | Same curve stopped and playing, then a selected point, dragged point, marquee and partially filled Mix. Include a split band and headphone solo |
| Accent propagation and bypass | Select Pitch, Volume and Pan in the same chain. Toggle individual bypass and global power separately. Compare saved and edited presets |
| Dot mapping and favourites | Browser with active filters, the same favourite toggled, and known single-module presets including Noise, Liquid and each orange tool separately |
| Scaling, typography and source colours | Lossless captures at two named plugin zooms with display scale and profile recorded. Include a large mixed-case and numeric sample. Exact font identity, vector paths and source alpha require font or design metadata beyond screenshots |
