The Rhodes Mark I no longer clicks on E3 to G♯3 when struck hard. The editor and the other instruments do not change.

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.5.1/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

This release fixes one instrument and has no new controls.

- **Rhodes Mark I, E3 to G♯3:** above velocity 100 these keys clicked on the strike, and the keys around them did not.
  The click had three parts, each now as quiet as on the neighbouring keys:
  - a high overtone of the tine (about 3.7 kHz on E3) that rang for 50 ms after the strike; it now dies away like on
    the neighbouring keys;
  - a hiss in the first milliseconds from a still higher overtone (6.7 to 8 kHz), which the Mark I no longer computes
    on E3 to G3;
  - a short pop on E3: the hard core of the hammer now sets in fully from F3, so E3 strikes a little softer.

  The tone, the bell and the decay of these keys stay as they were; measured against the reference recordings they fit
  as well as before.

## What changes for existing projects

Projects and user presets of 0.5.0 and earlier load unchanged; no control, instrument or preset moves. Projects with
the Mark I (and the factory presets built on it) sound different only on E3 to G♯3 above velocity 100, as described
above. The other instruments render exactly as in 0.5.0.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.5.1-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 11+ |
| `ToneWerk-0.5.1-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.5.1-Linux.zip` | VST3, CLAP, Standalone (x64) |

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
