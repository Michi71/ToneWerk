#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Michi71
# make_blues_demo.py - generates ToneWerk-Demo.mid: a 12-bar jazzy blues in C
# showcasing bass, syncopated comping, melody licks and a dramatic ending.
#
#   python3 demo/make_blues_demo.py          # writes demo/ToneWerk-Demo.mid
import random
import mido
from mido import Message, MidiFile, MidiTrack, MetaMessage
import os

random.seed(42)

TICKS_PER_BEAT = 480
BPM = 92
SWING_RATIO = 0.62  # Laid-back triplet-ish swing (0.50 = straight, 0.66 = hard triplet)
LATE_OFFSET = 18    # ticks behind the beat — the pocket feel (~14 ms at 92 BPM)

def beat_to_tick(beat: float) -> int:
    whole = int(beat)
    frac = beat - whole
    if 0.45 <= frac <= 0.55:
        frac = SWING_RATIO
    return int((whole + frac) * TICKS_PER_BEAT)

def humanize_tick(tick: int, max_jitter: int = 22) -> int:
    # Skew late: random in [-max_jitter//3 .. max_jitter] so the pocket leans back
    return max(0, tick + LATE_OFFSET + random.randint(-max_jitter // 3, max_jitter))

def humanize_vel(vel: int, spread: int = 8) -> int:
    return max(20, min(127, vel + random.randint(-spread, spread)))

events = []

def add_note(start_beat: float, duration_beats: float, pitch: int, vel: int, jitter: int = 10):
    t_on = humanize_tick(beat_to_tick(start_beat), jitter)
    t_off = max(t_on + 20, humanize_tick(beat_to_tick(start_beat + duration_beats), jitter // 2))
    events.append((t_on, 2, Message('note_on', note=pitch, velocity=humanize_vel(vel))))
    events.append((t_off, 1, Message('note_off', note=pitch, velocity=0)))

def add_chord(start_beat: float, duration_beats: float, pitches: list, vel: int, strum_ticks: int = 14):
    base_on = humanize_tick(beat_to_tick(start_beat), 18)
    base_off = max(base_on + 40, beat_to_tick(start_beat + duration_beats))
    for i, pitch in enumerate(pitches):
        t_on = base_on + i * random.randint(6, strum_ticks + 6)
        v = vel + (8 if i == len(pitches) - 1 else 0)
        events.append((t_on, 2, Message('note_on', note=pitch, velocity=humanize_vel(v, 5))))
        events.append((base_off + random.randint(-8, 18), 1, Message('note_off', note=pitch, velocity=0)))

def add_pedal(start_beat: float, end_beat: float):
    t_on = beat_to_tick(start_beat) + 15
    t_off = max(t_on + 30, beat_to_tick(end_beat) - 15)
    events.append((t_on, 0, Message('control_change', control=64, value=127)))
    events.append((t_off, 0, Message('control_change', control=64, value=0)))

# 12-bar jazzy blues progression in C (4 beats per bar = 48 beats total)
progression = [
    (36, 41, [52, 58, 62, 67]),  # Bar 1:  C9
    (41, 39, [51, 57, 62, 67]),  # Bar 2:  F13
    (36, 43, [52, 58, 62, 67]),  # Bar 3:  C9
    (36, 40, [52, 58, 63, 69]),  # Bar 4:  C13 (alt tension to IV)
    (41, 46, [51, 57, 60, 67]),  # Bar 5:  F9
    (42, 43, [51, 57, 60, 66]),  # Bar 6:  F#dim7
    (36, 40, [52, 58, 62, 67]),  # Bar 7:  C9
    (33, 38, [49, 55, 60, 64]),  # Bar 8:  A7#9
    (38, 43, [53, 57, 60, 64]),  # Bar 9:  Dm9
    (43, 41, [53, 59, 64, 69]),  # Bar 10: G13
    (36, 33, [52, 58, 62, 67]),  # Bar 11: C9 -> A7b9
    (38, 43, [53, 57, 60, 64]),  # Bar 12: Dm9 -> G7#5#9 turnaround
]

for bar_idx, (root, approach, voicing) in enumerate(progression):
    b = bar_idx * 4.0

    # Left hand: pocket blues bass
    add_note(b + 0.0, 0.9,  root,      92)
    add_note(b + 1.5, 0.35, root + 7,  46)
    add_note(b + 2.0, 0.75, root + 12, 74)
    add_note(b + 3.0, 0.45, root + 10, 64)
    add_note(b + 3.5, 0.45, approach,  72)

    # Right hand: syncopated comping with light sustain
    add_pedal(b + 0.0, b + 3.4)
    if bar_idx % 2 == 0:
        add_chord(b + 1.0, 0.6,  voicing, 62)
        add_chord(b + 2.5, 0.4,  voicing, 88)
        add_chord(b + 3.5, 0.35, [n + 12 if i == 0 else n for i, n in enumerate(voicing)], 102)
    else:
        add_chord(b + 0.5, 0.5,  voicing, 96)
        add_chord(b + 1.5, 0.35, voicing, 54)
        add_chord(b + 2.0, 1.1,  voicing, 78)

# Melody licks
licks = [
    # Bar 2 turnaround lick
    (5.5,  0.2,  72, 78),  (5.75, 0.25, 74, 88),  (6.0, 0.5,  75, 108), (6.5,  0.9,  72, 92),
    # Bar 4 blue-note slide
    (13.5, 0.2,  75, 74),  (13.75, 0.25, 74, 82), (14.0, 0.4, 72, 96),  (14.5, 0.8,  70, 88),
    # Bar 6 climbing tension
    (21.0, 0.4,  72, 84),  (21.5, 0.4,  75, 92),  (22.0, 0.4, 78, 104), (22.5, 1.0,  79, 114),
    # Bars 7-8: high-pitched shimmering blues lick (C6–G6)
    (26.5, 0.2,  84, 82),  (26.75, 0.2, 87, 94),  (27.0, 0.25, 90, 106), (27.25, 0.2, 91, 118),
    (27.5, 0.4,  87, 96),  (28.0, 0.25, 84, 88),  (28.25, 0.2, 82, 76),  (28.5, 1.2,  84, 102),
    # Bar 10 resolution lick over G13
    (37.5, 0.25, 77, 86),  (38.0, 0.4,  75, 96),  (38.5, 0.4,  74, 88), (39.0, 0.8,  72, 100),
]
for start, dur, note, vel in licks:
    add_note(start, dur, note, vel, jitter=6)

# Bar 13: dramatic low C1+C2 anchor with wide ascending chord roll
add_pedal(48.0, 54.0)
add_note(48.0,  6.0, 24, 106, jitter=4)
add_note(48.04, 6.0, 36,  98, jitter=4)
add_chord(48.12, 5.8, [52, 58, 62, 67, 74, 84], 88, strum_ticks=32)

# Build MIDI file
mid = MidiFile(ticks_per_beat=TICKS_PER_BEAT)
track = MidiTrack()
mid.tracks.append(track)

track.append(MetaMessage('track_name', name='Rhodes Blues Demo', time=0))
track.append(MetaMessage('set_tempo', tempo=mido.bpm2tempo(BPM), time=0))
track.append(Message('program_change', program=4, time=0))

events.sort(key=lambda e: (e[0], e[1]))
last_tick = 0
for tick, _, msg in events:
    delta = tick - last_tick
    track.append(msg.copy(time=delta))
    last_tick = tick

track.append(MetaMessage('end_of_track', time=480))

out = os.path.join(os.path.dirname(__file__), "ToneWerk-Demo.mid")
mid.save(out)
print(f"Saved {out} ({BPM} BPM, {len(events)} MIDI events)")
