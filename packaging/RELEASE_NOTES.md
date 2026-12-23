The macOS CLAP and the standalone app now carry a valid signature, as the VST3 and the AU did. The sound, the editor and the instruments do not change.

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.5.3/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

- **macOS signatures:** the CLAP and the standalone app went out without a signature of their bundle. All four macOS bundles
  are now signed ad hoc when they are complete, and every build checks the signatures. They are still not notarized by Apple
  (see *Known limitations*).

## What changes for existing projects

Nothing: projects and user presets of 0.5.2 and earlier load and sound exactly as before.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.5.3-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 10.15+ |
| `ToneWerk-0.5.3-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.5.3-Linux.zip` | VST3, CLAP, Standalone (x64) |

Each zip contains the licence (`LICENSE.txt`) and the credits (`CREDITS.md`): the recordings the hybrid voices are built
from, the Inter font (SIL Open Font License 1.1) and the background picture.

## Installation

Copy the plugin formats to the usual folders: macOS `~/Library/Audio/Plug-Ins/VST3`, `…/Components`, `…/CLAP`; Windows
`C:\Program Files\Common Files\VST3` and `…\CLAP`; Linux `~/.vst3`, `~/.clap`. The standalone app runs from anywhere.

## Known limitations

- The macOS builds are signed ad hoc, **not notarized**: if macOS blocks them, allow them under System Settings > Privacy &
  Security, or run `xattr -dr com.apple.quarantine <plugin or app>`. The Windows builds are not signed; SmartScreen asks for
  confirmation.
- While notes ring out after a voicing change, two instruments compute. A further change in that time fades the ringing
  notes out, and switching the instrument fades as before.
- A change of **Tune** rebuilds the instrument like a voicing control, and the decay times change with the pitch (by 6 %
  at most).

## Licence

GPL-3.0-or-later; JUCE under the AGPLv3. The banks of the hybrid voices are covered by the licences of their recordings
(public domain, CC0, CC BY 3.0; `CREDITS.md`); the Inter font by the SIL Open Font License 1.1.
