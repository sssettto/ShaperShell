# Pass 4 · Controls and iconography

The control sheet compares crops from the installed plugin's browser B and editor E with off-screen JUCE browser renders. The 1× reference is downsampled from 2×. All uses ShaperShell's editor hosting the installed VST3. The bank actions and favourite are shown using a temporary copy of BIOSPHERE with ASPEN marked as a favourite. Pass 3 had no active favourite in that capture.

## Visible ink at 2×

| Control | Reference px | Pass 4 px |
|---|---|---|
| Refresh | 35 × 36 | 36 × 36 |
| Gear | 28 × 28 | 28 × 28 |
| Close | 34 × 35 | 34 × 34 |
| Random | 33 × 33 | 34 × 34 |
| Bank actions | 42 × 7 | 42 × 8 |
| Previous and next, each | 10 × 20 | 11 × 20 |
| Favourite | 33 × 30 | 34 × 29 |

Pillow bounding boxes use grayscale above 90, except the low-contrast reference gear above 60. Small differences depend on antialiasing and pixel alignment. Measurements cover ink bounds only.

## Decisions and checks

- Used new JUCE paths. The browser close control uses B’s X. Directional opening and closing remains on the handle. The gear follows E’s silhouette with the higher contrast of an enabled header action.
- The 38-unit toolbar buttons follow the global controls. The 34-unit bank and random actions follow E’s tool squares. The existing refresh command retains its tooltip. The duplicate toolbar Import was removed. Import a bank and folder drop remain.
- The filter stack in All was identical pixel for pixel to pass 3 at both scales. No live host or pointer-state verification was performed.
