# ToneWerk

[![ToneWerk: preset bar, instrument browser, the instrument's header and voicing, the MK8 effect chain, the performance row and the keyboard – click for the video](docs/images/tonewerk.png)](https://youtu.be/U0xUk3iMI5s)

▶ [Watch the video](https://youtu.be/U0xUk3iMI5s): the first fourteen factory presets one after the other, three minutes.

Electric and acoustic keyboards as a plugin and standalone app, with an MK8 effect chain: the Rhodes Mark I, Mark II, Mark V,
Mark 7, Mark 8 and Sparkle Top and the Wurlitzer 200A and Hohner Pianet T (physical models), the Hohner Clavinet D6, the
Splendid and Salamander grands and an upright piano (hybrid voices: a sampled attack that turns into computed modes), five
modal grand pianos (a full physical string model, based on OpenPiano), and an LA piano, the digital piano of the late 80s (a sampled
attack over a synthesised body, from [Donald D500](https://github.com/Michi71/Donald_D500)). The list, the voicing controls and the licences are in [docs/INSTRUMENTS.md](docs/INSTRUMENTS.md). Built with [JUCE](https://juce.com) on the [Pamplejuce](https://github.com/sudara/pamplejuce)
template for **macOS, Linux and Windows** as **VST3, AU (macOS), CLAP, LV2 (Linux) and Standalone**.

## Download

The [latest release](https://github.com/Michi71/ToneWerk/releases/latest) has a zip for macOS, Windows and Linux.

On macOS, [Homebrew](https://brew.sh) installs the AU, VST3, CLAP and standalone app with one line:

```bash
brew install --cask michi71/tap/tonewerk
```

`brew upgrade` updates them. If you copied the plugin into place by hand before, add `--force`.

On Linux, unpack the zip and run `./install.sh` in it (in releases after 0.7.0). It copies the plugins to
`~/.vst3`, `~/.clap` and `~/.lv2`, without root; run it again with a newer zip to update.

## Repository layout

| Folder | Contents |
|---|---|
| `engine/` | the five sound engines (Rhodes, reed pianos, hybrid voices with their banks, modal piano, LA piano) and the MK8 effect chain; versions and build in [engine/UPSTREAM.md](engine/UPSTREAM.md) |
| `source/` | the plugin: processor, loader, resampler, presets, user interface |
| `tests/` | Catch2 tests (`Tests`) |
| `JUCE/`, `cmake/`, `modules/clap-juce-extensions/` | submodules (JUCE `develop`, Pamplejuce CMake helpers, CLAP) |

## Building

```bash
git clone --recursive https://github.com/Michi71/ToneWerk.git
cd ToneWerk
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds
ctest --test-dir Builds --output-on-failure
```

Requirements: CMake ≥ 3.25, Ninja, a C++20 compiler (Xcode/Clang, clang-cl or MSVC, GCC/Clang on Linux) and, on Linux, the
JUCE dependencies (`libasound2-dev libjack-jackd2-dev libx11-dev libxinerama-dev libxext-dev libxrandr-dev libxcursor-dev
libfreetype6-dev libfontconfig1-dev`). The results are in `Builds/ToneWerk_artefacts/Release/`; on the Mac the build copies
VST3, AU and CLAP to `~/Library/Audio/Plug-Ins/`.

CMake options:

- `TONEWERK_FLOAT` (off): the engines compute in single precision (`PMP_FLOAT`).
- `TONEWERK_LTO` (on): link-time optimisation of the plugin binaries. The CI turns it off except for releases.

## Instruments

| Engine | Instruments | Voice |
|---|---|---|
| Rhodes | Rhodes Mark I, Mark II, Mark V, Mark 7, Mark 8, Sparkle Top | physical model: hammer, tine with tonebar, pickup; calibrated key by key |
| Reed pianos | Wurlitzer 200A, Hohner Pianet T | physical model: hammer or pad, reed, electrostatic or magnetic pickup |
| Hybrid | Hohner Clavinet D6, Splendid Grand Piano, Salamander Grand Piano, Upright Piano KW | hybrid: a short PCM attack crossfades into 48 computed modes per key |
| Modal (OpenPiano) | Concert Grand, Soft Felt Grand, Bright Hammers, Gentle Touch Grand, Quick Dampers | full physical string model: stiff-string wave equation, Hunt-Crossley hammer, stereo soundboard |
| LA (Donald D500) | LA Piano | a sampled hammer, played faster than recorded, over a soft synthesised body: pulse and saw through closing low-pass filters, and a sine |

Nothing has to be installed besides the plugin: the physical models and the modal piano compute everything. The hybrid voice
banks (37 MB) are compiled into the binary; removing the hybrid instruments removes that
footprint. The attacks of the LA piano (seven, 0.3 MB) are compiled in too. The engines render mono; the modal piano is stereo. The effect chain and reverb make the stereo image.

## Usage

- **Window**: 1320 × 920 at 100 %, resizable from 75 to 150 % in its proportions. A click on the name **TONEWERK** opens
  the about box (version, licence, credits).
- **Instrument**: the presets of the five engines, in the browser at the left grouped by engine; a click loads one, and with
  the browser focused (Tab) the arrow keys step through them. Switching builds the new instrument in the background (the physical models
  design and voice their keys, ~0.1–0.5 s); the previous instrument fades out in 30 ms.
- **Master** (volume, −48 … +12 dB) after the effect chain, followed by a peak limiter (attack 0.1 ms, release 120 ms, no lookahead)
  and the soft clip as the last safeguard: full chords are turned down instead of distorted. Per-instrument trims level the
  instruments at C4 velocity 100 (`instruments()` in `source/Parameters.cpp`, measured with `./Builds/Tests "[.levels]"`).
- **Level meter** (in the instrument's header): the output peak of each channel after the limiter and the soft clip, in
  segments from −48 to 0 dBFS; segments over the limiter's threshold (−1.4 dBFS) light red, and **LIM** lights while the
  limiter holds a peak back: then Master, or the preset's level, is higher than the output can carry cleanly.
  **CPU** below it lights for about a second when a block takes longer to compute than it lasts: then choose a lower quality for
  the modal pianos or fewer **Voices**. It stays dark while the host renders offline.
- **Value bars** (Transpose, Tune, Humanize, Velocity, Master): drag sideways, double-click for the default.
- **Humanize** (0–100 %, default 50 %): every strike scatters a little, so no two notes are bit for bit the same. The velocity
  is multiplied by a random factor exp(σ g); 50 % is the physical presets' hammer-speed scatter (`human.speed` 0.05) carried
  over to the velocity (σ 0.038 of ln velocity), 100 % twice that. Level and timbre move: at 100 % the level of repeated
  strikes scatters by about 1 dB. Applies to every instrument; the physical models are built without their own speed scatter
  (they keep the scatter of the felt, `human.contact`). At 0 % the hybrid voices repeat a strike bit for bit (at the bank's
  rate).
- **Velocity** (−100 … +100 %, default 0 %): fits the plugin to the keyboard. A power curve bends the velocity of every
  note-on before the strike variation: positive values make a light touch play louder (velocity 64 plays as 90 at +100 %),
  negative ones make it softer (64 plays as 32 at −100 %); the softest and the hardest strike stay where they are.
  Presets store it like every other control.
- **Transpose** (−12 … +12 semitones) and **Tune** (−100 … +100 cents), in the header: Transpose shifts the keys (the
  keyboard shows the keys that play; a held key releases the note it struck even when the value changes meanwhile). Tune
  moves the pitch of the whole instrument, to a band's or a recording's reference: the rate conversion plays the engine's
  output that much faster or slower, so the decay times change with it by 6 % at most, and a hybrid voice passes the
  resampler too while Tune is not 0. A change of Tune rebuilds the instrument like a voicing control (sounding notes ring
  out at the old pitch). Presets store both.
- **Performance** (⚙ in the browser's MODAL PIANOS header): quality profiles for the modal piano engine. Economy and Low run on a Raspberry Pi 4;
  Medium on a Pi 5 (default); High on a desktop or fast laptop. Custom exposes the individual parameters: board frequency top,
  string frequency maximum, oversampling, horizontal/longitudinal/duplex coupling and far-end impedance. Selecting a profile
  copies its values into the Custom controls as a starting point.
- **Voices** (polyphony): *All* (default) or a limit of 64 … 8 keys for slower computers. Over the limit a new key makes the
  quietest voice fade out in 20–30 ms (the LA piano in 3 ms) without a click (a released key before a held one). Changing it rebuilds the instrument.
  Measured on an Apple M4 Max at 48 kHz with the effect chain and the reverb on, every key held with the pedal costs 4–9 % of
  one core (the Salamander the most), with 16 voices 2–4 %. The modal piano needs far more: at Medium 36 % for eight keys,
  74–78 % for every key and 30 % with 16 voices. The LA piano lies between: 5 % for eight keys, 40 % for every key and 8 % with
  16 voices. A ten-year-old laptop needs about three to four times as much
  (`./Builds/Tests "[.cpu]"` measures it).
- **Voicing**: the controls of the instrument's engine on top of its calibration. The physical models take the technician's
  controls (hardness, hammer mass, strike point, tine or reed gauge, pickup gap and offset, the Rhodes' tonebar, damper), the
  hybrid voices hardness, decay, unison and stretch on their poles, the LA piano the same four on its filters, body and
  oscillators, the modal piano hammer, dynamics, damper, age, room and action ([docs/INSTRUMENTS.md](docs/INSTRUMENTS.md)). Every change
  rebuilds the instrument (after 250 ms without further changes). Sounding notes ring out with the voicing they were struck
  with, pedal and key releases included, while every new strike plays the new voicing; for that time two instruments compute.
  A further change while notes still ring out fades them in 30 ms (two instruments at most). A harder or heavier hammer or a thinner
  tine or reed integrates the hammer contact with 32 sub-steps instead of 2, and hammer mass (+100 %) and gauge (−30 %) stop
  short of where combined extremes ran away. The settings stay when the instrument
  changes, and extremes carry over: **Reset to calibrated** sets every control back to the instrument as calibrated.
- **Effects**: the MK8 chain in the units of the Rhodes V8 Pro – preamp (drive, envelope, level), equalizer, Vari-Pan,
  compressor, chorus, phaser, delay, one module each with its main value. A click on a module opens all its controls in place
  of the performance row (a second click or Esc closes them). An active effect is a white card with a blue edge; one switched
  off shows *Off*, and while the chain's switch is off its effects show *Bypassed* and their switches are locked (a right
  click still reaches MIDI learn). The chain's switch bypasses the whole chain; like the reverb switch it cross-fades over
  20 ms, so switching while playing does not click. On a mono output the chain and the reverb run in stereo and the two
  channels are summed: the Vari-Pan then acts as a tremolo, and at full depth the sum is about 12 dB quieter (measured with
  the square wave).
- **Reverb** at the end, on its own switch (independent of **FX**, so the grands get a room without the MK8 preamp): mix, size,
  decay (RT60 0.3–10 s), damping (how much faster the highs die away), pre-delay (0–200 ms), width. The grand presets have it on;
  Steinway and Grandpa's with less, their recordings carry some room already.
- **Presets**: factory and user presets in one list; **Save** stores the current settings as
  `~/Documents/ToneWerk/Presets/<name>.twpreset` (XML), **Delete** moves a user preset to the trash, `<`/`>` step through the list.
  The host saves the state, including the preset name, with the project.
- **Keyboard**: the keys of the instrument (E1–E7 for the Rhodes and the clavinet, A1–C7 Wurlitzer, F1–E6 Pianet, A0–C8 the
  pianos), playable with the mouse; incoming MIDI notes light up.
- **Demo** (left of the keyboard): plays one of two songs in a loop; the button beside ▶ switches between them, a click on the
  bar jumps to that position. *Demo* loads twenty factory presets one after the other (settings that are not saved are lost),
  *Blues* plays on the current instrument.
- **MIDI**: note on/off with velocity, CC64 (half pedal; on or off for the LA piano; the Pianet has none), CC1 (pickup offset of the physical models), CC7
  (the hybrid voices' volume), CC120/123.
- **MIDI learn**: right-click a knob, switch or choice box (the instrument too) for **MIDI Learn**: the next controller that
  arrives is assigned to it, and from then on its value 0–127 spans the parameter's range (a switch turns on above 63). A
  control has at most one CC and a CC at most one control: learning again moves the assignment. **Forget CC n** removes the
  control's assignment, **Clear all** every one. An assigned control shows its CC in a small tag (a dot on the section
  switches) and in its tooltip; while learning it is outlined. CC64 and the channel mode messages (CC120–127) cannot be
  learned; CC1 and CC7 can, and then no longer reach the instrument. The assignments are saved with the project and in user
  presets: loading a user preset that carries assignments replaces the current ones, factory presets keep them. Works
  without a host (Standalone); in a host the parameter changes reach its automation. The parameters are set on the message
  thread a few milliseconds after the CC (`source/MidiLearn.*`).
- **Program change**: a MIDI program change loads the factory preset of that number in the order of the list (program 0 is the
  first), also when it is the current one (back to its saved state). Bank select is ignored. The plugin offers the host no
  program list (a VST3 host's own program list loaded presets over the restored state): in the standalone app and AU hosts
  program changes arrive as MIDI; VST3 hosts may not pass them on.

## How it works

- The physical models run at **44.1 kHz**, the rate their presets are calibrated at. A short Kaiser-windowed sinc resampler
  (`source/Resampler.*`, 48 taps) converts to the host rate; at 44.1 kHz it is bypassed. Its only delay is the lookahead of 24
  input samples (0.54 ms); passband flat to ±0.03 dB up to 18 kHz, 83–97 dB signal-to-noise (`tests/ResamplerTests.cpp`). The
  hybrid voices run at the host rate and resample their banks themselves. The modal piano runs at the host rate (capped at
  48 kHz) and renders stereo directly; it bypasses the resampler. The LA piano runs at
  twice the host rate (at the host rate from 88.2 kHz up), which keeps the aliases of its oscillators down, and the resampler brings it
  back. `./Builds/Tests "[.latency]"` measures the time from note-on to the attack for
  every instrument.
- **Latency:** the plugin reports one latency to the host, the same for every instrument and tuning: the resampler's
  lookahead at its lowest ratio (a physical model tuned 100 cents down), 26 frames at 44.1 kHz, 28 at 48 kHz, about
  0.58 ms. A voice with less delay of its own (a hybrid voice, a physical model at 44.1 kHz) delays its output by the
  rest, so the host's compensation is right for all of them and need not change when the instrument does.
- The screenshot above is rendered by a hidden test: `TONEWERK_SNAPSHOT=$PWD/docs/images/tonewerk.png ./Builds/Tests "[.snapshot]"`.
- The Rhodes, reed and hybrid engines all call themselves `pmp::Engine`; each is built as its own library with the namespace
  renamed. The modal and the LA engine have namespaces of their own. All five are reached through one interface (`engine/adapters/sound_engine.h`, [engine/UPSTREAM.md](engine/UPSTREAM.md)).
- A loader thread builds instruments (designs the keys, prepares the engine) and hands them over through an atomic pointer; the
  audio thread adopts them, fades the old one out and hands it back for deletion. Nothing is allocated or freed on the audio thread.
- The effect chain (`pmp::Mk8Effects`) runs in the plugin at the host rate; the engines have none.
- The reverb (`source/Reverb.*`) is a feedback delay network: pre-delay, early reflections, four allpass diffusers per channel,
  eight delay lines mixed by a Hadamard matrix, each with a one-pole absorption filter set from the RT60 at low frequencies and
  at Nyquist. Slow modulation of the line lengths (read through a first-order allpass, which keeps the RT60 exact) prevents
  metallic ringing. Measured in `tests/ReverbTests.cpp`: RT60 within 8 % of the setting for every size, stable at the extremes,
  bit-transparent at mix 0; about 0.3 % of one core.
- The engines are built without fast math (their own targets); the template's default `-Ofast` is deliberately not used.

## CI

`.github/workflows/build.yml` builds and tests on macOS (universal), Linux (x64 and 64-bit ARM) and Windows, validates the
VST3 with pluginval (strictness 10; not on ARM, for which it has no binary) and uploads one zip per platform. The compiles come from sccache (GitHub's cache); link-time optimisation, whose
links cannot be cached and took most of a build, is on only for a `v*` tag, which creates a release with the four zips (each with `LICENSE` and
`packaging/CREDITS.md`); its text is `packaging/RELEASE_NOTES.md`, so update that file and `VERSION` before tagging. A tag with a hyphen (`v0.3.0-beta1`) makes a pre-release. On a tag, and on a
run started by hand, the macOS bundles are signed with a Developer ID and notarized by Apple ([docs/signing.md](docs/signing.md)); all other
builds are signed ad hoc. The Windows builds are not signed:
SmartScreen reports them as unidentified.

## Licence

GPL-3.0-or-later (`LICENSE`). JUCE is licensed under the AGPLv3 or the JUCE
licence; a distributed binary is therefore subject to the terms of the AGPLv3. The modal piano engine is based on
[OpenPiano](https://github.com/jackhenrymillar-collab/OpenPianofull) by Michele Perrone and contributors (AGPLv3), the LA piano on
[Donald D500](https://github.com/Michi71/Donald_D500) (AGPLv3), with attacks from MuseScore_General (MIT, [packaging/CREDITS.md](packaging/CREDITS.md)).
The banks of the hybrid voices are covered by the licences
of the free recordings they are built from (public domain, CC0, CC BY 3.0; [docs/INSTRUMENTS.md](docs/INSTRUMENTS.md)).

