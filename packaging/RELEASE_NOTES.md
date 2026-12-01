A new editor: light panels on a picture of the instrument, an instrument browser, the effect chain as modules whose
controls open with a click, and the Inter font. The sound does not change.

![ToneWerk](https://github.com/Michi71/ToneWerk/raw/v0.5.0/docs/images/tonewerk.png)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes (recorded with 0.2.1, the old editor).

## What is new

- **Instrument browser** at the left, grouped by engine (tine pianos, reed pianos, hybrid voices), in place of the
  instrument choice. A click loads an instrument; with the browser focused (Tab) the arrow keys step through them.
- **The instrument's header**: name, family, a line about the model, the engine's status and a segmented output meter
  with the limiter light.
- **Voicing** in one row, the controls in groups (hammer, tine or reed, pickup, resonance or damper; attack, decay and
  tuning for the hybrid voices).
- **The effect chain as modules**, one per effect with its main value. A click opens all its controls in place of the
  performance row; a second click or Esc closes them. Active effects are white cards; *Off* (its own switch) and
  *Bypassed* (the chain off) are told apart.
- **Performance row**: Humanize, Velocity, Voices and Master; Transpose, Tune and these as value bars.
- **Delete** beside **Save**; a click on the name opens an about box with the version, the licence and the credits.
- **A window that scales** from 75 to 150 % in its proportions (100 % is 1320 × 920), with larger type and darker knobs
  for laptop screens. The editor takes the keyboard only while an effect's controls are open, so the host keeps its keys.

## What changes for existing projects

Projects and user presets of 0.4.x, 0.3.x and 0.2.x load and sound as before: no control, instrument or preset moves,
and no parameter changes its range. The editor opens larger than before (1320 × 920 instead of 1100 × 680); a host that
remembers the old size shows it scaled.

## Downloads

| File | Contents |
|---|---|
| `ToneWerk-0.5.0-macOS.zip` | VST3, AU, CLAP, Standalone – universal (Apple Silicon and Intel), macOS 11+ |
| `ToneWerk-0.5.0-Windows.zip` | VST3, CLAP, Standalone (x64) |
| `ToneWerk-0.5.0-Linux.zip` | VST3, CLAP, Standalone (x64) |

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
