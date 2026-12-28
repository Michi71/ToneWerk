Five new grand pianos, computed from hammer to soundboard, a demo player in the editor and a build for the Raspberry Pi. The modal piano, the demo player and the Raspberry Pi build were contributed by [jhordies](https://github.com/jhordies). Thank you!

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.6.0/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

- **Five modal pianos:** Concert Grand, Soft Felt Grand, Bright Hammers, Gentle Touch Grand and Quick Dampers. They are full
  physical models of the strings, the hammers and the soundboard, in stereo and without samples, based on
  [OpenPiano](https://github.com/jackhenrymillar-collab/OpenPianofull). Each has a factory preset at the end of the list.
- **Their own voicing:** Hammer, Dynamics, Damper, Age, Room and Action (the noises of the mechanism).
- **Quality profiles** for the modal pianos: Economy, Low, Medium (the default), High and Custom, behind the ⚙ in the
  browser's MODAL PIANOS header. They trade accuracy for computing time.
- **Demo player**, to the left of the keyboard: *Demo* plays nineteen factory presets one after the other in about four minutes,
  *Blues* plays on the instrument you have selected. A click on the bar jumps to that position.
- **Raspberry Pi and other 64-bit ARM Linux:** a zip with the standalone app.

## What changes for existing projects

Projects and user presets of 0.5.4 and earlier load as before, and the twelve existing instruments sound the same.

One exception: if a project **automates the Instrument parameter**, check it. The list has grown from 12 to 17 instruments, so the
same automation value can now select a different one. The instrument saved with a project or a preset is not affected.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.6.0-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 10.15+ |
| `ToneWerk-0.6.0-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.6.0-Linux.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.6.0-Linux-aarch64.zip` | Standalone only (64-bit ARM, for example Raspberry Pi 4 and 5), built on Ubuntu 22.04 (glibc 2.35) |

Each zip contains the licence (`LICENSE.txt`) and the credits (`CREDITS.md`): OpenPiano, the recordings the hybrid voices are
built from, the Inter font (SIL Open Font License 1.1) and the background picture.

## Installation

Copy the plugin formats to the usual folders: macOS `~/Library/Audio/Plug-Ins/VST3`, `…/Components`, `…/CLAP`; Windows
`C:\Program Files\Common Files\VST3` and `…\CLAP`; Linux `~/.vst3`, `~/.clap`. The standalone app runs from anywhere.

## Known limitations

- **The modal pianos need far more computing time** than the other instruments: at Medium about 35 % of one core of an Apple M4 Max
  for eight held keys, and about 75 % with all 88 keys held by the pedal. If the sound crackles, choose Economy or Low, or limit
  **Voices**.
- The demo song *Demo* loads presets while it plays. Save your own settings first.
- The Windows builds are **not signed**; SmartScreen asks for confirmation. (The macOS builds are signed with a Developer ID and
  notarized by Apple.)
- While notes ring out after a voicing change, two instruments compute. A further change in that time fades the ringing
  notes out, and switching the instrument fades as before.
- A change of **Tune** rebuilds the instrument like a voicing control, and the decay times change with the pitch (by 6 %
  at most).

## Licence

GPL-3.0-or-later; JUCE and OpenPiano, the engine of the modal pianos, under the AGPLv3. The banks of the hybrid voices are covered by
the licences of their recordings (public domain, CC0, CC BY 3.0; `CREDITS.md`); the Inter font by the SIL Open Font License 1.1.
