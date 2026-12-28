# ToneWerk – credits and licences

ToneWerk is free software under the GNU General Public License, version 3 or later (`LICENSE`). It is built with
[JUCE](https://juce.com) (AGPLv3 or the JUCE licence; this build uses the AGPLv3) on the
[Pamplejuce](https://github.com/sudara/pamplejuce) template (MIT). The source code is available from the author.

The editor's background picture (`assets/background.jpg`) was generated with Nano Banana 2.1 in Figma.
The editor's font is [Inter](https://github.com/rsms/inter) by Rasmus Andersson (SIL Open Font License 1.1, `assets/fonts/OFL.txt`).

The modal piano engine is based on [OpenPiano](https://github.com/jackhenrymillar-collab/OpenPianofull) by Michele Perrone and contributors
(GNU Affero General Public License v3 or later). ToneWerk uses the OpenPianofull fork.

The LA piano plays the voices of [Donald D500](https://github.com/Michi71/Donald_D500) by Michi71 (GNU Affero General Public License v3 or
later). Its attacks are cut from MuseScore_General.sf2 (MIT License, notices at the end).

The Wurlitzer's pickup uses the capacitance tables of [openwurli](https://github.com/hal0zer0/openwurli) (GPL-3.0-or-later).

The Rhodes, Wurlitzer and Pianet are physical models and contain no recordings. The hybrid voices start from banks built from
free recordings, which are covered by their own licences:

| Instrument | Recording | Licence |
|---|---|---|
| Hohner Clavinet D6 | "Lith's Realistic Clavinet" by Lithalean/Mike77154 (musical-artifacts) | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) |
| Salamander Grand Piano | Salamander Grand Piano V3 by Alexander Holm ([FreePats](https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html)) | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) |
| Splendid Grand Piano | Splendid Grand Piano (AKAI), SFZ mapping by kinwie ([sfzinstruments](https://sfzinstruments.github.io/pianos/splendid_grand_piano)) | public domain |
| Upright Piano KW | "Upright Piano KW" by Gonzalo/Roberto for [FreePats](http://freepats.zenvoid.org/Piano/acoustic-grand-piano.html#UprightKW) | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |

The banks are derived from these recordings (a short attack per key and fitted modes for the decay); they are not the
original samples.

## MuseScore_General.sf2 v0.2

The attacks of the LA piano are cut from its grand piano, which its list of sources gives as the public domain Splendid Grand Piano.

- FluidR3 (original version) by Frank Wen, Copyright (c) 2000-2002, 2008
- Mono conversion (FluidR3Mono) by Michael Cowgill, Copyright (c) 2014-17
- Adaptation for MuseScore_General.sf2 by S. Christian Collins, Copyright (c) 2018-19
- Temple Blocks instrument provided by Ethan Winer, Copyright (c) 2002
- Drumline Cymbals provided by Michael Schorsch, Copyright (c) 2016

```
Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation
files (the "Software"), to deal in the Software without
restriction, including without limitation the rights to use,
copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the
Software is furnished to do so, subject to the following
conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES
OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR
OTHER DEALINGS IN THE SOFTWARE.
```
