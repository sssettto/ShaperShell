# Pass 5 · Interaction states

Browser capture B shows the outlined BIOSPHERE selector, red favourite and resting toolbar. Editor E shows a grey heart and subdued commands. These stills do not isolate movement, button-down, focus, selection of a result or dragging. Only the resting controls and selected bank can be compared directly in the sheets. Other treatments are approximations from the measured palette.

- Chips brighten on hover, darken on press and retain the orange selection outline. Menu, favourite and name targets are independent. Moving to a different target before release cancels activation.
- Current rows use white names and the existing orange marker. Empty module slots change shade with the row to maintain contrast. A heart under the pointer has a red outline. Saved favourites retain a solid heart.
- Active settings and focused buttons use the bank outline. Search retains a visible focus stroke. Empty lists disable random and navigation. Folder drag shows a temporary perimeter. Bank and reorder targets use the accent.
- The stacked layout and drawer timing remain unchanged.

## Verification

Run sbprobe uisnap with SHAPERSHELL_SNAPSHOT_STATES=1 and SHAPERSHELL_SNAPSHOT_SCALE set to 1 or 2, using editor or bank:BIOSPHERE with a temporary fixture. The editor hosted ShaperBox VST3 off-screen. The bank fixture used a copy of the installed bank with ASPEN favourited. The probe drives JUCE handlers and button states, substitutes the first row ID for the current-row illustration and commits no loads or drops. It does not test audio, native pointer routing or keyboard focus in a DAW.

At both scales the resting All and BIOSPHERE renders matched pass 4 pixel for pixel, including after clearing simulated states. The 1× reference uses downsampled original captures. Chip and row press-cancellation tests passed. No matched ShaperBox hover or drag frames were available.
