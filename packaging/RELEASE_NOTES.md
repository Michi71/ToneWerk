A digital piano of the late 80s, a warning light for the computing time, and plugins for 64-bit ARM Linux. The warning light and the ARM and LV2 builds were contributed by [jhordies](https://github.com/jhordies). Thank you!

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.7.0/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

- **LA Piano:** the digital piano sound of the late 80s, a short sampled hammer over a synthesised body, with the voices of
  [Donald D500](https://github.com/Michi71/Donald_D500). Hardness, Decay, Unison and Stretch shape it. The factory preset
  *LA Piano 80s*, at the end of the list, adds chorus and reverb.
- **CPU light** below LIM in the output meter: it lights red for about a second when a block takes longer to compute than it
  lasts. If it comes on, choose a lower quality for the modal pianos or limit **Voices**. It stays dark while the host
  renders offline.
- **Raspberry Pi and other 64-bit ARM Linux:** VST3, CLAP and LV2 in addition to the standalone app.
- **LV2 on Linux**, on x64 as well.
- The demo song *Demo* now ends with the LA Piano.

## What changes for existing projects

Projects and user presets of 0.6.0 and earlier load as before, and the existing instruments sound the same.

One exception: if a project **automates the Instrument parameter**, check it. The list has grown from 17 to 18 instruments (from 12
in 0.5.4 and earlier), so the same automation value can now select a different one. The instrument saved with a project or a
preset is not affected.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.7.0-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 10.15+ |
| `ToneWerk-0.7.0-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.7.0-Linux.zip` | VST3, CLAP, LV2, Standalone (x64) |
| `ToneWerk-0.7.0-Linux-aarch64.zip` | VST3, CLAP, LV2, Standalone (64-bit ARM, for example Raspberry Pi 4 and 5), built on Ubuntu 22.04 (glibc 2.35) |

Each zip contains the licence (`LICENSE.txt`) and the credits (`CREDITS.md`): OpenPiano, Donald D500, the recordings the hybrid
voices and the LA Piano are built from, the Inter font (SIL Open Font License 1.1) and the background picture.

## Installation

Copy the plugin formats to the usual folders: macOS `~/Library/Audio/Plug-Ins/VST3`, `…/Components`, `…/CLAP`; Windows
`C:\Program Files\Common Files\VST3` and `…\CLAP`; Linux `~/.vst3`, `~/.clap`, `~/.lv2`. The standalone app runs from anywhere.

## Known limitations

- **The modal pianos need far more computing time** than the other instruments: at Medium about 35 % of one core of an Apple M4 Max
  for eight held keys, and about 75 % with all 88 keys held by the pedal. If the sound crackles, choose Economy or Low, or limit
  **Voices**.
- The **LA Piano** knows the sustain pedal only as on or off, not half pressed.
- The plugins for 64-bit ARM are built and pass the unit tests, but not pluginval, which has no version for it.
- The demo song *Demo* loads presets while it plays. Save your own settings first.
- The Windows builds are **not signed**; SmartScreen asks for confirmation. (The macOS builds are signed with a Developer ID and
  notarized by Apple.)
- While notes ring out after a voicing change, two instruments compute. A further change in that time fades the ringing
  notes out, and switching the instrument fades as before.
- A change of **Tune** rebuilds the instrument like a voicing control, and the decay times change with the pitch (by 6 %
  at most).

## Licence

GPL-3.0-or-later; JUCE, OpenPiano (the engine of the modal pianos) and Donald D500 (the voices of the LA Piano) under the AGPLv3.
The banks of the hybrid voices are covered by the licences of their recordings (public domain, CC0, CC BY 3.0; `CREDITS.md`), the
hammer recordings of the LA Piano by the MIT License, the Inter font by the SIL Open Font License 1.1.
