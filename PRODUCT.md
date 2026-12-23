# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

Design work covers the website in `site/`. The plugin is the product the site describes. Its own interface is native (JUCE) and follows the design docs in `docs/`, not this file.

## Users

Music producers who already own ShaperBox 3, have collected preset packs, and are tired of digging through them. They arrive wanting to know quickly what Unbox is, that it needs ShaperBox 3, what it looks like, and where to get it for their system.

The site is not aimed at producers who don't own ShaperBox.

## Product Purpose

Unbox is an AU/VST3 plugin that opens the user's own installed copy of ShaperBox 3 and adds a drawer for browsing presets. The owner's main reason for making it was to make importing preset banks easier: ShaperBox 3 has no folder import, so each preset has to be loaded and saved one at a time. Formats are the other problem: some banks come only as FL Studio `.fst` presets, which are little use without FL Studio. Unbox reads those directly. It does not read `.flp` project files.

The site succeeds when a ShaperBox owner understands it quickly and downloads the installer, once one is ready.

## Positioning

Unbox hosts the real ShaperBox 3 instead of replacing or imitating it. ShaperBox's editor and sound are unchanged, and the drawer slides over its right edge by default, or its left.

## Operating Context

- Used inside a DAW, while auditioning sounds against a playing track. Tested by the owner in Ableton Live 12.
- Preset packs arrive as folders of `.fst`, `.fxp`, `.vstpreset` or `.aupreset` files.
- The site is plain HTML, CSS and JavaScript with no build step, intended for GitHub Pages.

## Capabilities and Constraints

What the plugin does:

- Imports a folder of presets as a bank without changing the original folder.
- Searches all banks and ShaperBox's own presets at once.
- Keeps favourites and recently used presets across banks.
- Shuffles through a list without repeats, with steps back and forward.
- Builds random chains of 2–6 Shapers taken from different presets, with a wildness setting from Safe to Chaotic. Some combinations work better than others.
- Exports a bank as `.fxp` files.
- Reads ShaperBox's preset library but never writes to it. On Mac, imported banks live in `~/Music/Unbox`.

Facts the site must keep true:

- ShaperBox 3 is required, installed and activated, and sold separately by Cableguys.
- Mac: macOS 13 or later, Apple silicon, AU and VST3.
- Windows: VST3 only, experimental, and not yet tested with ShaperBox on a Windows PC.
- Neither installer is ready. The page must not suggest otherwise. Download links go in the `downloads` line at the top of `site/app.js`, and both the "Not ready yet" and the download-button states need designing.
- The code is public to read, but all rights are reserved, so never call the project open source. JUCE is used under its free Starter licence: under $20,000 a year from Unbox, donations included.

Terminology: drawer, bank, preset, Shaper, Random Chain, favourites. Say "Shapers", not "modules" or "effects": it is ShaperBox's own word. The code still says modules.

Undecided: release date, price, and whether the Google Fonts are hosted with the site.

## Brand Commitments

- **Name:** Unbox, chosen on 23 December 2026. It was ShaperShell before, which sounded like a Cableguys product. The code still uses the old name. A free DJ app is also called Unbox (github.com/erikrichardlarson/unbox), so keep "for ShaperBox 3" close to the name.
- **Voice:** plain, short, personal, first person. Confirmed by the owner. The current sentences are not final and may be rewritten with the owner's approval.
- **Not wanted:** the owner rejected the first draft because it "felt like an AI slop product page that you see all over the internet now". It had a marketing headline, feature grid, frosted cards, chrome pill buttons, an interactive demo and an FAQ.
- **Asked for:** something simpler and more down-to-earth, with smooth animation.
- **Decided on 23 December 2026:** no landscape or other decorative animation. The owner found the animated hills too flashy. The drawer opening is the page's only movement.
- **Owner's reference for taste, not a request for effects:** spectralHaze, their own tool for foggy spectrogram videos (`docs/website-review/spectralhaze-reference.jpg`).
- **Cableguys:** the site must say it isn't affiliated with Cableguys and credit ShaperBox to them. The owner approved showing ShaperBox's real interface on 23 December 2026.

## Evidence on Hand

- `site/drawer.webp`: the real drawer docked on the right, 948 wide, for the main picture. `site/banks.webp`, `site/search.webp` and `site/chain.webp`: 900-wide close-ups of the real drawer, showing its banks, a search for "lo" and a generated chain. Every bank and preset name in them is invented.
- `site/shaperbox.webp`: ShaperBox's real editor, 2600 × 1586, with the same invented preset loaded.
- `docs/website-review/`: screenshots of the current page.
- `docs/website-handoff-2.md`: history of the site, known weaknesses, and how to retake the pictures safely.
- `docs/gate-results.md`: technical test results, including a zero-difference sound comparison against ShaperBox with its random Noise module off.

There are no testimonials, user numbers, press or audio demos. Don't invent any. Bank and preset names in pictures must be invented, because the owner's real ones come from paid packs.

## Product Principles

1. **ShaperBox stays itself.** Never blur which part is Unbox and which part belongs to Cableguys.
2. **Say the requirement early.** Nobody should reach a download without knowing they need ShaperBox 3.
3. **Be honest about readiness.** Untested, experimental and unfinished things are described that way.
4. **Show the real thing.** Real captures of the plugin explain it better than claims about it.
5. **Keep it personal and brief.** It should read as one person sharing a tool they made.

## Accessibility & Inclusion

- Text stays readable over any background, including moving ones.
- Everything works by keyboard, with visible focus.
- Reduced-motion preferences are respected.

No formal standard, such as a WCAG level, has been chosen.
