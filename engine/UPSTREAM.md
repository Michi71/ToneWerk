# The sound engines

ToneWerk plays the instruments of four sound engines and keeps an MK8 effect chain. The Rhodes, reed, hybrid and MK8 engines
are copies of separate, non-public code bases; ToneWerk changes none of their sources and only builds them (`engine/CMakeLists.txt`).
The modal piano engine is [OpenPiano](https://github.com/jackhenrymillar-collab/OpenPianofull) (AGPLv3), kept in `engine/modal/`.

| Folder | Contents | Version | Instruments |
|---|---|---|---|
| `tines/src/core` | the Rhodes engine (without its C API) | `0023702e936c87ece7407f94f880bccb877b778b` (2026-12-01: E3 to G♯3 of the Mark I no longer click, hiss or pop when struck hard; before that 2026-11-23: the tonebar of the Sparkle Top dies away as fast as on its reference recordings from C4 up, so C4 and C♯4 no longer carry a lingering off-pitch tone; before that E1, F♯1 and G♯1 of the Mark II get less harsh when struck hard; before that its treble from D6 was evened out, it got the knock of its action from E4 up, the Mark 7 was fitted to harden with the velocity up to E7, and single hard keys were evened out in Mark V, Mark I, Sparkle Top and Mark 8) | Rhodes Mark I, Mark II, Mark V, Mark 7, Mark 8, Sparkle Top: physical models |
| `reeds/src/core` | the reed engine (without its C API) | `43f74778f6bf62ba5639624247978de6d9f88739` (2026-11-22: the Wurlitzer's bass notes set in as fast as on its reference recordings; D♯5, F♯5 and G♯5 no longer strike harder than their neighbours and are fitted against the same recordings) | Wurlitzer 200A, Hohner Pianet T: physical models |
| `hybrid/src/core` | the hybrid engine (without its C API and the generated `hybrid_*_bank.cpp`) | `58eecefba590aabd62899a586a11f2f5906d8738` (2026-11-22: the Upright's three-key groups ring more alike, its bank is rebuilt for that; before that C♯7 to E7 of the Splendid Grand no longer ring shorter than their neighbours, its bank is rebuilt for that; before that B♭5, E6, A6 and D♯7 of the Splendid Grand no longer ring shorter than their neighbours, its bank is rebuilt for that; before that the Splendid Grand is rebuilt from a mono mix that keeps the energy of recordings whose two channels are in opposite phase, so G4, G5, D6, G6 and others no longer sound thin beside their neighbours; before that D3, D♯3 and E3 of the Upright no longer strike harder than their neighbours, its bank is rebuilt for that; before that a key counts as sounding from its strike, not only once its modes have taken over from the sampled attack; the other banks are those of 2026-11-09) | Hohner Clavinet D6, Splendid Grand, Salamander Grand, Upright Piano KW: hybrid voices |
| `hybrid/banks` | the bank images of the hybrid engine | the images of that state (CRC-32 in the `hybrid_*_bank.h` headers: f08526e0, 2ef67e42, 794c1fb4, 0ec9521e) | the banks of the hybrid voices |
| `modal/` | OpenPiano modal piano engine (public, AGPLv3) — `engine/modal/src/` and `engine/modal/include/` | [OpenPianofull](https://github.com/jackhenrymillar-collab/OpenPianofull) fork, commit `23ee2ca` (2026-12) | Concert Grand, Soft Felt Grand, Bright Hammers, Gentle Touch Grand, Quick Dampers: full physical string model |
| `fx/src/core` | the MK8 preamp and effect chain: `mk8_fx.*`, `config.h`, `dsp.h` | `310b359c560ad5ef111e2add11675fa33c672dba` (2026-11-24: the mid peak as measured on the plugin, 1.29 x the setting at Q 2.85, and an input level with which ToneWerk tells the chain how far each instrument plays from the engine it is fitted to; before that `76be242e26a2a351988a5528013b5f5b01b3116e` of the same day: the compressor's threshold and the drive's gains follow the level of the engine above the Rhodes V8 Pro, 25.9 dB instead of 19.7 dB, so they engage 6 dB later; and the Envelope moves the centre of the mid peak up in octaves with the playing level, as measured on the plugin, instead of switching in a touch-wah, which needs Mid gain; before that `0201eccd890a6c8d6fc25689f123810c774fe0ca` of 2026-10-25) | the effect chain, the soft clip |

## How they are built

- **One namespace each.** All three engines call themselves `pmp::Engine` with their own `pmp::Params`, `pmp::KeyVoice`, ...
  Each is a static library of its own with the namespace renamed by the preprocessor (`-Dpmp=pmp_tines`, `pmp_reeds`,
  `pmp_hybrid`), so the copies stay untouched and their symbols cannot meet. The effect chain keeps `pmp`.
- **Adapters.** `adapters/*_engine.cpp` are ToneWerk's: they are compiled into the engine libraries (they see the renamed
  namespace) and offer the engines through `adapters/sound_engine.h`, which names none of them. The plugin includes only that
  header (and `core/mk8_fx.h`, `core/dsp.h` of the effect chain).
- **The hybrid banks.** The hybrid engine compiles its banks into itself as generated sources (`hybrid_*_bank.cpp`). As text
  they are 30–110 MB each, over GitHub's file limit. ToneWerk keeps the bank images (`hybrid/banks`, 37 MB) and generates the
  same arrays at build time with `tools/embed_bank.cpp`; the headers `hybrid_*_bank.h` are the engine's own. The banks are
  compiled into the binary at build time; removing the hybrid instruments removes that footprint.
- **The modal engine.** `engine/modal/` holds the OpenPiano sources unchanged (AGPLv3). `adapters/modal_engine.cpp` is
  ToneWerk's adapter. The modal engine uses its own `openpiano` namespace (no renaming needed) and is built as a separate
  static library. It renders stereo and runs at the host rate (capped at 48 kHz); it bypasses the plugin's resampler.
  `ModalPiano.cpp` is compiled with `-O3 -ffast-math` matching OpenPiano's own build flags; `SharedCode` does not use them.
- **Rates.** The Rhodes and reed engines run at 44.1 kHz, the rate their presets are calibrated and auto-voiced at; the
  plugin's resampler converts to the host rate. The hybrid engine runs at the host rate and resamples its banks itself.
  The modal engine runs at the host rate (capped at 48 kHz) and renders stereo directly.
- **No fast math** in `SharedCode`, `SYSTEM` headers, `-Wno-psabi`, `/bigobj` and `_CRT_SECURE_NO_WARNINGS` on Windows;
  `TONEWERK_FLOAT` builds every engine with `PMP_FLOAT`.

## Updating

**Private engines (Rhodes, reed, hybrid, MK8):** copy the engine's `src/core` (without its C API `capi*`; for the hybrid
engine without the generated `hybrid_*_bank.cpp`) over its folder here, for the hybrid engine also the bank images (check
them against the CRC-32 in the headers), and record the version in the table above. A new preset becomes an instrument by
a line in `instruments()` (`source/Parameters.cpp`), at the end of the list (the index is saved in projects). New source
files go into `engine/CMakeLists.txt`.

**Modal engine (OpenPiano):** the sources live in `engine/modal/` and are meant to track the
[OpenPianofull](https://github.com/jackhenrymillar-collab/OpenPianofull) fork (sourced at commit `23ee2ca`). To update:

```sh
# 1. Clone or pull the fork
git clone https://github.com/jackhenrymillar-collab/OpenPianofull.git /tmp/openpiano
# or: git -C /tmp/openpiano pull

# 2. Overwrite ToneWerk's copy (src and include only — do not touch adapters/)
#    Do NOT use --delete: it would remove the TW: begin/end fenced additions.
#    The fork lays out its sources as engine/src and engine/include.
rsync -a /tmp/openpiano/engine/src/     engine/modal/src/
rsync -a /tmp/openpiano/engine/include/ engine/modal/include/

# 3. Reapply any TW fences that the upstream changed — search for markers:
git diff engine/modal/ | grep -A5 -B5 "TW: begin\|TW: end"

# 4. Check for new source files that need adding to engine/CMakeLists.txt
git diff --name-status engine/modal/

# 5. Build and run tests
cmake -B Builds -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build Builds && ctest --test-dir Builds --output-on-failure
```

ToneWerk's additions to the OpenPiano sources are fenced with `// TW: begin` / `// TW: end` comments so they are easy to
reapply if the upstream changes the same lines. After updating, search for `TW: begin` to verify all fences are intact.

`engine/modal/src/piano/KeyLevels.h` is ToneWerk's own: a level correction for each key, because OpenPiano's keys differ by up to
14 dB within four semitones. It is fitted to the voicing of the recorded commit. After an update that changes the body, the strings or
the voicing, run the test "The modal piano's keys are even" and fit the table again (one round of subtracting each key's deviation
is enough).

Update the `modal/` version entry in the table above with the fork's commit SHA and a one-line summary of what changed.

Licences: GPL-3.0-or-later, every ToneWerk source with its SPDX header. `reeds/src/core/pickup_tables.h` holds the tables of
[openwurli](https://github.com/hal0zer0/openwurli) (GPL-3.0-or-later). `engine/modal/` is AGPLv3 (OpenPiano).
The banks are covered by the licences of their recordings ([docs/INSTRUMENTS.md](../docs/INSTRUMENTS.md)).
