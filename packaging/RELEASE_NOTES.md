ToneWerk is now built for macOS 10.15 Catalina and later. The sound, the editor and the instruments do not change.

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.5.2/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

- **macOS 10.15 Catalina:** the plugins and the app are now built for macOS 10.15 and later. Until now they required
  macOS 11 Big Sur, and on Catalina they did not load reliably
  ([issue #1 of Donald SH1010](https://github.com/Michi71/Donald_SH1010/issues/1)).

## What changes for existing projects

Nothing: projects and user presets of 0.5.1 and earlier load and sound exactly as before.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.5.2-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 10.15+ |
| `ToneWerk-0.5.2-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.5.2-Linux.zip` | VST3, CLAP, Standalone (x64) |

Each zip contains the licence (`LICENSE.txt`) and the credits (`CREDITS.md`): the recordings the hybrid voices are built
from, the Inter font (SIL Open Font License 1.1) and the background picture.

## Installation

Copy the plugin formats to the usual folders: macOS `~/Library/Audio/Plug-Ins/VST3`, `…/Components`, `…/CLAP`; Windows
`C:\Program Files\Common Files\VST3` and `…\CLAP`; Linux `~/.vst3`, `~/.clap`. The standalone app runs from anywhere.

## Known limitations

- The builds are **not signed**. macOS: `xattr -dr com.apple.quarantine <plugin or app>`; Windows SmartScreen asks for
  confirmation.
- While notes ring out after a voicing change, two instruments compute. A further change in that time fades the ringing
  notes out, and switching the instrument fades as before.
- A change of **Tune** rebuilds the instrument like a voicing control, and the decay times change with the pitch (by 6 %
  at most).

## Licence

GPL-3.0-or-later; JUCE under the AGPLv3. The banks of the hybrid voices are covered by the licences of their recordings
(public domain, CC0, CC BY 3.0; `CREDITS.md`); the Inter font by the SIL Open Font License 1.1.
