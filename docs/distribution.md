# Installing ShaperShell: findings

**Status: undecided. Nothing here has been built.** Findings from 22 December 2026.

The goal is an install with no dragging files into plugin folders. The expected audience is strangers who find ShaperShell online.

## Recommendation

1. **Free beta.** Offer a Terminal line and an unapproved installer with instructions for getting past the macOS warning.
2. **V1.** Join the Apple Developer Program and make an Apple-approved (signed and notarized) installer the main download. Keep the Terminal line as an extra.

The beta shows whether people want ShaperShell, and whether it works on other Macs, before any money is spent. The installer carries over: V1 adds signing and notarization.

## Options

| | What users do | Cost | Main problem |
|---|---|---|---|
| Terminal line | Paste one line | Free | Strangers are right to distrust pasted commands |
| Unapproved installer (`.pkg`) | Get past a macOS warning, then click through | Free | The warning looks like malware |
| Approved installer (`.pkg`) | Double-click and click through | $99 a year | The signer's name is public |
| Homebrew | Run one command | Free | Needs Homebrew, and its rules exclude unapproved software |

### Terminal line

A script would check for ShaperBox 3, download the latest release, copy the AU and VST3 into `~/Library/Audio/Plug-Ins`, and confirm the result. Running it again would update. An uninstall option would leave `~/Music/ShaperShell` alone.

It needs no password, because it installs for the current user only. Files downloaded with `curl` don't get the quarantine mark that triggers the macOS warning.

### Unapproved installer

Building a `.pkg` is free. macOS blocks it when it is downloaded in a browser. The user has to try to open it, then go to System Settings > Privacy & Security, click **Open Anyway** and authenticate. The button is available for [about an hour](https://support.apple.com/en-us/102445) after the attempt. This repeats for each new version downloaded.

macOS 15 [removed the Control-click shortcut](https://developer.apple.com/news/?id=saqachfa) that used to skip this. A disk image or a small installer app would be blocked in the same way.

### Approved installer

This needs a paid Apple Developer Program membership.

- [Fee waivers](https://developer.apple.com/help/account/membership/fee-waivers/) are only for nonprofits, accredited schools and government bodies. Individuals and single-person businesses don't qualify.
- An individual [enrols under their legal name](https://developer.apple.com/help/account/membership/program-enrollment/), and the signature on the installer carries that name.
- Showing a company name means enrolling as an organisation. That needs a legal entity, such as an LLC, and a D-U-N-S number. Sole proprietors enrol as individuals.

### Homebrew

Homebrew planned to [disable casks that fail Gatekeeper in September 2026](https://brew.sh/2026/06/11/homebrew-6.0.0/). An unapproved ShaperShell would need its own tap and a workaround, so this isn't worth doing before V1.

## Needed for any option

- **A licence.** The repo has none. JUCE is available under the AGPLv3 or JUCE's commercial licence. AGPLv3 fits a public repo and requires sharing the source under the same terms.
- **A Release build.** Development so far has used Debug builds. Release needs the full tests, Audio Unit validation and a check in Ableton.
- **A decision on Intel Macs.** The build is Apple silicon only. A universal build is possible, but there is no Intel Mac to test on.
- **The feature branch merged into `main`,** so a download link and the released version match.
- **A trial on a Mac that has never had ShaperShell,** including one without ShaperBox 3.

## Open questions

- Is it acceptable for the signer's legal name to be public? If not, the choices are an organisation account or staying with the free options.
- Which licence?
- Support Intel Macs, and label them untested?

## Check before relying on this

- Apple's enrolment pages describe the name shown in the App Store. That a Developer ID signature also shows the legal name is from general knowledge, not a page checked here.
- The `curl` behaviour hasn't been tried with ShaperShell on another Mac.
- Fees and macOS rules change. Check Apple's pages again before V1.
