# ShaperShell browser fidelity audit

**The browser feels like a separate application because it breaks the horizontal structure of ShaperBox, draws a bright boundary around itself and introduces its own toolbar, navigation and save bar.** Inside that frame, small bright text and capsule buttons give almost every item equal prominence. Correct the frame and the reading order before tuning individual colours.

## Evidence and scope

- Compared the supplied ShaperShell crop (675 × 1649, filename ending `990d34e1030d.png`) with [the measured design system](shaperbox-design-system.md), primarily **B** (original preset browser). **C** supplies the module colours and **E** the icon and editor comparisons. Source references are relative to `src/` at `0dbb95e`.
- The shell shows **All, 8158** over the module chooser. B shows **BIOSPHERE, 50**. These are different collections and the crop shows only the left edge of the underlying plugin. Comparisons concern layout and presentation. They do not assume identical names, counts or scroll positions.
- Pillow samples of flat fills, ink bounds at grayscale >85 and visible edges are in screenshot pixels. A 22-unit chip renders at 44 px and a 24-unit row repeats every 48 px, supporting **2 px per JUCE unit in this capture**. Treat reference sizes as visual targets at matching scale. Font height in JUCE does not equal ink height.
- Shell PNG profile is Display P3. Neutral hex values describe screenshot samples. Module comparisons use sRGB source constants against the reference’s converted sRGB values. Exact original fonts and unpictured interactions remain uncertain. This is a screenshot and source review, without a running-host test.

## Ranked discrepancies

Critical findings affect the full composition. High findings recur across groups or rows. Medium findings affect individual controls. Low findings are local or require another capture. Recommendations describe future work only.

### 1 · Critical — Full-height overlay breaks the shared shell

**Current.** The browser starts at y≈50 immediately below the host title bar and runs to the bottom. Its 600 px body and 32 px handle cover the left ends of the plugin header, chain and workspace. The browser’s first divider at y≈136 cuts across the original header.

**Reference.** B preserves the 108 px global header and 120 px chain, begins browsing at y=274 and returns to a common footer near y=1567. The browser is one workspace within the plugin.

**Source.** `ui/DrawerLogic.h:15,29–34` fixes width and travel. `ui/Drawer.cpp:27–28,54–58` places the overlay at y=0 with window height. `plugin/PluginEditor.cpp:22–27,53–56` reserves the handle and positions the hosted editor.

**Correction.** Align the open browser to the hosted content area below the chain. Preserve the global controls and lower band. Derive bounds from editor scale and verify both drawer sides. Keep the separate native overlay required by the hosted view (`ui/Drawer.h:8–12`), with mouse interception limited to its visible area.

### 2 · Critical — Filters push results halfway down the window

**Current.** Quick, Banks and ShaperBox consume ten chip rows before the first result at y≈912. Sections, title and results scroll together. The results title and category context can disappear together.

**Reference.** B devotes about 58% to discovery and 42% to results. Names begin at y≈589 alongside Banks. The search field and module keys sit above the results column.

**Source.** `ui/BrowserPanel.cpp:70–82,402–423,1119–1120` stacks components in one viewport. `ui/SectionView.cpp:8–21,40–49` wraps each group to the available width. `ui/DrawerLogic.h:15` caps the body at 300 units.

**Correction.** Prefer a wider, two-pane browser when the host allows it. Keep results and search together with independent list scrolling. At 300 units, expose the current source and a compact filter disclosure above the list. Preserve filter selections and scroll position. Enlarging all controls inside the current stack would further reduce visible results.

### 3 · Critical — The orange rail and Import button dominate the selection

**Current.** A 6 px orange stripe spans the plugin height beside a 32 × 160 px orange pull tab. A filled 120 × 56 px Import button is the brightest object in the toolbar. The active All chip has only a thin outline. The handle repeats navigation already present in the footer.

**Reference.** B uses orange sparingly on the selected bank perimeter and shared brand controls. Its pane boundary is dark. There is no persistent orange partition.

**Source.** `ui/Drawer.cpp:61–96` draws the rail, arrows and tab. `ui/BrowserPanel.cpp:39–40,1096–1104` emphasises Import. `ui/SectionView.cpp:71–75` draws selection.

**Correction.** Replace the continuous stripe with a neutral seam and one subdued edge affordance. Maintain the hit area. Move Import into bank actions or use a neutral button. Reserve sustained orange for selection and use brief emphasis for drag targets.

### 4 · High — Typeface, weight and heading hierarchy flatten the browser

**Current.** Narrow, heavy-looking letters recur at similar sizes. Quick measures roughly 18 px high, Favourites 17, the first result 18 and the whole results title 22. The code requests height-only fonts, with no explicit bold for the main headings. The apparent weight is also affected by contrast.

**Reference.** B separates a 45 px bold bank heading, 33 px PRESETS heading, 21 px bold uppercase group headings, 22 px regular chip ink and 27 px result ink including brackets. The small count sits beside the large bank name.

**Source.** `ui/SectionView.cpp:6,52–64`, `ui/PresetList.cpp:70–80`, `ui/BrowserPanel.cpp:30,107,145,350–352` and `ui/LookAndFeel.h:7–14` use 11–13 unit defaults. The title combines name and count in one label.

**Correction.** Define explicit regular and bold faces by role. Test Verdana first, the closest measured substitute, and compare identical strings such as BIOSPHERE and BANKS. Separate the count from the title. Use bold uppercase for group labels and regular mixed case for controls. Measure chip widths with the same face used to paint them. Calibrate by ink and baseline, allowing for descenders and different strings.

### 5 · High — Preset names shift, truncate and compete with origin labels

**Current.** BLACKBIRD starts around x=84 and the five-dot CANT BREATHE row around x=138. Several names end in ellipses while AUDiOTRAUMA repeats at the right. Space remains reserved for contextual actions. Row pitch is 48 px, about 29% tighter than B. Only 13 row centres are visible despite the tighter pitch.

**Reference.** B shows 15 evenly spaced rows at 67–68 px pitch with a shared left edge at x≈1613. The bank suffix follows the name inline. Rows have no horizontal rules, a feature the shell already matches.

**Source.** `ui/PresetList.h:12,19–27` and `ui/PresetList.cpp:57–80` reserve action space, variable dot width and up to 110 units for origin. `ui/BrowserPanel.cpp:301–333` hides origin in bank view, so this particular space penalty applies to mixed results.

**Correction.** Give names a fixed leading edge and first claim on width. Append origin as a secondary suffix where it fits. In compact mode provide full metadata on disclosure. Keep hit areas clear of text. After reclaiming vertical space in finding 2, target about 34 units per row at this scale and update scrolling, hit testing and insertion geometry together.

### 6 · High — Capsules and permanent outlines change the control family

**Current.** Every chip is 44 px tall with 22 px radius, 18 px horizontal padding and 10 px gaps. The ShaperBox group has permanent outlines. Selection changes the border without changing the label or fill.

**Reference.** B chips are 62–63 px tall with approximately 7–8 px corners, 25 px padding and 12–13 px gaps. Plain chips use #38383C and #C2C2C3 text. The selected chip has #1F1F23 interior, white text and a 2–3 px orange outline.

**Source.** `ui/SectionView.h:6,40`, `ui/SectionView.cpp:65–77` and `ui/BrowserPanel.cpp:382`. The half-height radius and outlined category treatment are custom drawing.

**Correction.** Use a fixed 3.5–4 unit radius at this scale. Target 31–32 unit height, 12–13 unit padding and 6 unit gaps in the expanded layout. Remove persistent category outlines. Give selection its own fill and text colour. In the narrow layout preserve the corner shape even if height must shrink.

### 7 · High — Results and filters share one surface and nearly white text

**Current.** The same #18181C continues from Quick through the last result. Chips and result names use #F5F5F5 while origin drops to #656568. Thin #38383B lines frame the toolbar and footer. The strongest contrast goes to routine text.

**Reference.** B separates the #202024 banner shelf, #18181B filters and #0F0F12 results well. Names use #B2B2B2, group labels #D0D0D0 and the primary heading #F2F2F2. Large fill changes establish groups.

**Source.** `ui/Palette.h:8–11`, `ui/BrowserPanel.cpp:1079–1090`, `ui/SectionView.cpp:55–77` and `ui/PresetList.cpp:73–80`. The list inherits the panel behind it.

**Correction.** Give results a dedicated dark surface, including empty space, and assign separate heading, group, name, origin and selection colours. Reduce repeated rules where adjacent fills already define boundaries. The one-channel difference in the filter background is negligible.

### 8 · High — Module dots lose their column meaning

**Current.** Up to six present modules appear as 12 px circles at 18 px pitch on the left. Missing modules leave no slot. A colour can move between columns. There is no aligned filter key.

**Reference.** B places twelve 20 px dots at 32.5 px pitch to the right, with #202023 empty slots and a subdued key above. Fixed positions allow vertical comparison. The exact orange tool mapping is unconfirmed.

**Source.** `ui/PresetList.cpp:61–68` loops over the first six entries. `ui/BrowserPanel.cpp:414–422` provides title and actions only.

**Correction.** In the wider view render a fixed presence matrix aligned to its key. Confirm tool mapping before assigning orange. In compact mode use a constant-width trailing summary with overflow disclosure. The reference matrix alone spans about 378 px, so a full-size copy inside the 600 px drawer would crowd out names.

### 9 · High — Discovery and bank administration look alike

**Current.** Counts follow each bank in the same style. Import a bank and New bank wrap among bank names. All 8158 repeats as “All presets · 8158 presets”. Categories are another set of text buttons, with subgroups visible only after selection.

**Reference.** B uses three 450 × 118 image banners and 112 px square category images. Subfilters align under uppercase category headings. Bank names are clean labels and the count belongs beside the active title.

**Source.** `ui/BrowserPanel.cpp:19,350–399` builds the strings and conditional sections. `ui/SectionView.cpp:52–79` paints only labels and shapes.

**Correction.** Separate management actions from browsing. Show the current count once. In wide mode add a discovery shelf and aligned category thumbnails using available licensed or original artwork. For compact mode use grouped headings with small identifying symbols and reveal subfilters on demand.

### 10 · Medium — Search reads as a generic toolbar input

**Current.** Search all presets occupies a square-cornered 262 × 56 px box at (36,66), next to refresh, Import, settings and collapse. The border is #38383B, fill #0F0F12 and hint #AEAEB2.

**Reference.** B groups a roughly 520 × 65 px rounded black field, #46464A edge and #89898D Search hint with the favourite and module filters. The field aligns closely with the names below.

**Source.** `ui/BrowserPanel.cpp:26–30,1092–1104`, `ui/LookAndFeel.cpp:26–30` and `ui/LookAndFeel.h:7–14`. TextEditor colours are customised while outline geometry remains inherited.

**Correction.** Put search above the names with matching text inset. Give it the available row width and a small rounded perimeter. Move utilities out of that row. Retain a visible keyboard focus indicator pending a focused reference capture.

### 11 · Medium — Permanent save bar creates a second command centre

**Current.** The bottom 128 px contains previous/next, No preset loaded and three equal outlined buttons. Two are disabled yet retain large filled backgrounds. The footer duplicates functions visually associated with the hosted preset header.

**Reference.** B retains preset navigation in the shared top bar and ends in a quiet roughly 60 px band. No equivalent save workflow is pictured.

**Source.** `ui/BrowserPanel.cpp:16,532–546,1086–1089,1106–1117` and `ui/LookAndFeel.cpp:46–55`. The custom button background handles hover and down without branching on enabled state.

**Correction.** Keep current-preset status compact and expose relevant save actions contextually. Preserve access to Save as, undo and unsaved-state information. Reduce background contrast for disabled actions. Consolidate repeated navigation where the underlying functions agree.

### 12 · Medium — Icon sizes and button surfaces vary by available bounds

**Current.** Bare refresh, cog and double chevron share the header. The upright die floats beside results. Paths scale from each button’s smaller dimension and the common stroke is about 3.2 px. The drawer adds another chevron.

**Reference.** B has a single fine X inside a 75 px square. Global actions use consistent wells. E shows a tilted die inside a 67–68 px action square, fine 2–3 px strokes and navigation chevrons around 10 × 20 px.

**Source.** `ui/LookAndFeel.cpp:59–134`, `ui/BrowserPanel.cpp:418–420,1096–1104` and `ui/Drawer.cpp:74–96`.

**Correction.** Set common optical bounds and stroke widths by icon role. Align centres to the surrounding row. Use a single collapse cue, keep a directional chevron if it slides the drawer, and give randomise the tilted die and neutral action surface. The refresh symbol should still convey its actual function.

### 13 · Medium — Several module hues and the favourite colour drift

**Current.** The source uses more blue for Crush and more green for Liquid. Favourites use the same orange as import and selection. The favourite paint is code evidence, unseen in this zero-favourites crop.

**Reference.** B shows a red filled header heart and darker red filter heart. Original row-heart behaviour is unknown. The largest module differences follow, in sRGB.

| Module | Shell source | Reference |
|---|---|---|
| Liquid | #3EC98A | #3ED4BB |
| Width | #E03D7A | #EC49A1 |
| Noise | #4A6CF2 | #6C6EFF |
| Crush | #7A5CFF | #A552FF |
| Pitch | #C64AE0 | #DD3AEF |
| Drive | #F0453A | #FF403F |

**Source.** `ui/LookAndFeel.cpp:11–18` and `ui/PresetList.cpp:82–85`.

**Correction.** Use the converted module palette and a separate red favourite token. Verify with a colour-managed capture. Time, Volume and Filter are already close. Changing global orange from #EC7A12 to #EC7811 would matter much less than reducing its area.

### 14 · Low — Scrollbar lacks separation from the drawer edge

**Current.** A roughly 12 px wide #38383B thumb sits beside the rail, starting near y=140. Its short length reflects the very large result set and shared viewport.

**Reference.** B has a roughly 20 px wide #555555 rounded thumb at the result edge. Its 288 px length corresponds to a much smaller collection.

**Source.** `ui/BrowserPanel.cpp:16,70–71,404` and `ui/LookAndFeel.cpp:43` set thickness and colour, leaving thumb geometry to JUCE.

**Correction.** Separate the scrollbar from the pull handle. Match visible width and contrast at equivalent zoom, preserving proportional length and usable hit area. Compare the same bank before tuning minimum length.

## Where JUCE styling actually enters

`ShellLookAndFeel` derives from `LookAndFeel_V4` and is attached in `ui/BrowserPanel.cpp:26`. It overrides button and popup font sizes and button backgrounds. The typeface choice, editor perimeter, scrollbar painting and parts of button text rendering still depend on JUCE. Popup and alert colours are registered in `ui/LookAndFeel.cpp:36–42`. Their final appearance and look-and-feel inheritance need an open-menu or dialog capture. The capsules, shifting names, orange rail and icon paths are explicit ShaperShell decisions. A global theme change alone would leave all four intact.

## Verification order for a future revision

1. Capture the full host with the drawer closed and open on both sides at two zoom levels. Check that header, chain and footer edges continue across the seam and remain interactive.
2. Open BIOSPHERE in both browsers at the same scale. Compare heading and count, first result position, visible rows, chip corners and the shared name edge. Check AZURE against the reference module columns.
3. Return to All with long names and varying module counts. Check truncation, origin access, action hit targets and scrolling with filters expanded and collapsed.
4. Capture focused search, hover, loaded and edited presets, favourites, disabled controls, drag insertion, popup menus and import dialogs. Treat the current orange row stripe and translucent hover fill in `ui/PresetList.cpp:50–55` as unverified until matching reference states are available.
