# The instruments

ToneWerk plays the presets of five sound engines (versions and build: [engine/UPSTREAM.md](../engine/UPSTREAM.md)). The index in the
instrument choice is saved in projects and presets; new instruments go at the end of `instruments()` in
`source/Parameters.cpp`.

| # | Instrument | Engine preset | Engine | Voice | Keys | Rate |
|---|---|---|---|---|---|---|
| 0 | Rhodes Mark I | `mark1` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 1 | Rhodes Mark II | `mark2` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 2 | Rhodes Mark V | `mark5` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 3 | Rhodes Mark 7 | `mark7` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 4 | Rhodes Mark 8 | `mark8` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 5 | Rhodes Sparkle Top | `sparkletop` | Rhodes | physical model | E1–E7 | 44.1 kHz |
| 6 | Wurlitzer 200A | `wurli` | reed pianos | physical model | A1–C7 | 44.1 kHz |
| 7 | Hohner Pianet T | `pianet` | reed pianos | physical model | F1–E6 | 44.1 kHz |
| 8 | Hohner Clavinet D6 | `clavinet` | hybrid | hybrid | E1–E7 | host rate (bank 44.1 kHz) |
| 9 | Splendid Grand Piano | `splendid_hybrid` | hybrid | hybrid | A0–C8 | host rate (bank 22.05 kHz) |
| 10 | Salamander Grand Piano | `salamander` | hybrid | hybrid | A0–C8 | host rate (bank 44.1 kHz) |
| 11 | Upright Piano KW | `upright` | hybrid | hybrid | A0–C8 | host rate (bank 22.05 kHz) |
| 12 | Concert Grand | `concert-grand` | modal | physical model (stereo) | A0–C8 | host rate (capped 48 kHz) |
| 13 | Soft Felt Grand | `soft-felt` | modal | physical model (stereo) | A0–C8 | host rate (capped 48 kHz) |
| 14 | Bright Hammers | `bright-hammers` | modal | physical model (stereo) | A0–C8 | host rate (capped 48 kHz) |
| 15 | Gentle Touch Grand | `gentle-touch` | modal | physical model (stereo) | A0–C8 | host rate (capped 48 kHz) |
| 16 | Quick Dampers | `quick-dampers` | modal | physical model (stereo) | A0–C8 | host rate (capped 48 kHz) |
| 17 | LA Piano | `la_piano` | LA | sampled attack + synthesis | A0–C8 | twice the host rate (host rate from 88.2 kHz) |

- **Physical models** (the Rhodes and reed engines): every key is a physical system of hammer (or the Pianet's pad), tine or reed and
  pickup; no samples. The presets are calibrated key by key against recordings at 44.1 kHz. The Pianet has no sustain pedal (the
  pad is the damper); CC1 moves the pickups live (the "bark").
- **Hybrid voices** (the hybrid engine): a short PCM attack from the bank crossfades into 48 computed modes per key; decay, damper,
  half pedal and the sympathetic strings (the grands and the upright) are computed. The banks are compiled into the binary
  at build time; removing the hybrid instruments removes that footprint entirely.
- **Modal piano** (the OpenPiano engine): full physical string model — stiff-string wave equation, Hunt-Crossley hammer,
  soundboard radiation, stereo bridge output. No samples. Runs at the host rate (capped at 48 kHz). CPU cost scales with
  the quality profile; Economy runs on a Pi 4 at moderate polyphony, High matches a desktop.
- **LA piano** (the voices of Donald D500): each key plays four partials. The hammer is one of seven recordings of hard
  strikes (the two highest are softer ones), taken from a key about 14 semitones lower and played faster, which makes it shorter and
  brighter than the piano it comes from. Under it lie, much softer, a pulse and a saw, six cents apart, whose low-pass
  filters close as they decay, and above them a sine an octave up. The velocity opens the filters. The sustain pedal is on or off; a key struck
  again takes over its own voice. The level of every key is fitted so that all keys are about equally loud.

## Voicing

The controls act on top of the calibrated preset; all at 0 is the preset as calibrated. The panel shows the controls of the
instrument's engine.

| Control | Parameter | Rhodes | Wurlitzer, Pianet | Hybrid voices | LA piano |
|---|---|---|---|---|---|
| Hardness | `voicing_hardness` | hammer tip, +100 % = half the contact time | felt, or the pad's tear time | timbre of 32 velocity steps harder per +100 % | the filters open one octave further per +100 % |
| Mass | `voicing_hammer_mass` | hammer weight | hammer weight, or the pad's adhesion | – | – |
| Strike Point | `voicing_strike_point` | contact point on the tine | contact point on the reed | – | – |
| Tine/Reed Gauge | `voicing_gauge` | tine diameter (re-tuned) | reed thickness (re-tuned) | – | – |
| Pickup Gap | `voicing_pickup_gap` | field width, wider = softer | slot or field width | – | – |
| Pickup Offset | `voicing_pickup_offset` | offset x₀/w added to the preset | the same | – | – |
| Tonebar | `voicing_tonebar_detune` | tonebar tuning [cent] | – | – | – |
| Damper | `voicing_damper_release` | decay time with the damper on | the same | – | – |
| Decay | `voicing_decay` | – | – | T60 of every mode × 2^(decay/100) | decay of the body × 2^(decay/100) |
| Unison | `voicing_unison` | – | – | spread of the modes of one partial | detuning of pulse and saw |
| Stretch | `voicing_stretch` | – | – | stretch about C4 [cent/octave] | the same |

The modal piano has its own controls. They are offsets from the preset, and all at 0 is the preset itself.

| Control | Parameter | Modal piano |
|---|---|---|
| Hammer | `voicing_modal_hammer` | hardness of the felt: brighter above 0, softer below |
| Dynamics | `voicing_modal_dynamics` | from velocity to hammer speed: above 0 a light touch plays softer, below 0 louder |
| Damper | `voicing_modal_damper` | how quickly a released note is damped, higher = faster |
| Age | `voicing_modal_age` | wear: 0 = new, 100 = old, with drift, inharmonicity and mechanical noise |
| Room | `voicing_modal_room` | early reflections of the room, added to the preset's |
| Action | `voicing_modal_action` | noises of the keys, hammers and dampers: −100 = silent |

## Licences

The code of the engines is GPL-3.0-or-later, except the modal piano (`engine/modal`, OpenPiano: AGPLv3) and the
voices of the LA piano (`engine/la/include`, Donald D500: AGPL-3.0-or-later); `engine/reeds/src/core/pickup_tables.h` holds the tables of
[openwurli](https://github.com/hal0zer0/openwurli) (GPL-3.0-or-later). The physical models carry no recordings; they were
calibrated against recordings that stay outside the repositories.

The banks of the hybrid voices (`engine/hybrid/banks`) are built from free recordings and are covered by their licences, not by the GPL:

| Bank | Recording | Licence |
|---|---|---|
| `splendid.bank` | Splendid Grand Piano (AKAI, SFZ mapping by kinwie, [sfzinstruments](https://sfzinstruments.github.io/pianos/splendid_grand_piano)) | public domain |
| `clav.bank` | "Lith's Realistic Clavinet" by Lithalean/Mike77154 (musical-artifacts) | CC BY 3.0 |
| `upright.bank` | "Upright Piano KW" by Gonzalo/Roberto for [FreePats](http://freepats.zenvoid.org/Piano/acoustic-grand-piano.html#UprightKW) | CC0 |
| `salamander.bank` | Salamander Grand Piano V3 by Alexander Holm ([FreePats](https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html)) | CC BY 3.0 |

The attacks of the LA piano (`engine/la/attacks.inc`) are cut from the grand piano of MuseScore_General.sf2 v0.2 (MIT; notices in
[packaging/CREDITS.md](../packaging/CREDITS.md)). Its list of sources names the public domain Splendid Grand Piano as the recording.

A distributed binary contains these banks; the CC BY ones require the attribution above to go with it.
