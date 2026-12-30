#!/usr/bin/env python3
# made by Tangsang rai
"""SNAKE ROYALE music: an original title theme plus one loop per map.

Every track is written as chords + bass + arpeggio + melody + kit, with the tempo,
key, instrumentation and drum kit chosen to match the map's mood:

    0 Sunlit Meadow     bright C major, plucked arps, birds, 108 BPM
    1 Coral Reef        dreamy F major, sine pads with vibrato, droplets, 84 BPM
    2 Candy Cloudland   music-box bells, bouncy bass, claps, 124 BPM
    3 Magma Forge       D minor, saw bass, metallic hits, toms, 112 BPM
    4 Autumn Courtyard  A minor, warm plucks, rim clicks, 94 BPM
"""
import audio_synth as syn
from audio_synth import note, noise, kick, snare, hat, clap, tom, shaker, sweep, hz, reseed


class Song:
    def __init__(self, bpm, bars):
        self.beat = 60.0 / bpm
        self.bars = bars
        self.buf = [0.0] * int(round(bars * 4 * self.beat * syn.SR))

    def t(self, bar, beat=0.0):
        return (bar * 4.0 + beat) * self.beat


def arp(s, bar, chord, notes=8, amp=0.06, kind="tri", decay=9.0, octave=12, accent=0.0):
    """Repeats the chord tones through the bar as a plucky arpeggio."""
    seq = [chord[0], chord[1], chord[2], chord[1] + octave if octave else chord[1] + 12]
    step = 4.0 / notes
    for i in range(notes):
        a = amp + (accent if i % (notes // 4 or 1) == 0 else 0.0)
        note(s.buf, s.t(bar, i * step), s.beat * step * 0.92, hz(seq[i % 4]), a, kind,
             attack=0.004, decay=decay)


# --------------------------------------------------------------------------- #
#  Title theme — "Snake Royale" (D major, 100 BPM, 16 bars, classic melody)
# --------------------------------------------------------------------------- #
def title_theme():
    reseed(7)
    s = Song(100.0, 16)
    D, A, Bm, G = (62, 66, 69), (57, 61, 64), (59, 62, 66), (55, 59, 62)
    chords = [D, A, Bm, G, D, A, G, A, D, A, Bm, G, G, A, D, D]
    roots = [38, 33, 35, 43, 38, 33, 43, 33, 38, 33, 35, 43, 43, 33, 38, 38]

    melody = [
        (0, 0, 78, 1.0), (0, 1, 81, 0.5), (0, 1.5, 83, 0.5), (0, 2, 81, 1.0), (0, 3, 78, 1.0),
        (1, 0, 76, 1.5), (1, 1.5, 73, 0.5), (1, 2, 76, 1.0), (1, 3, 81, 1.0),
        (2, 0, 74, 1.0), (2, 1, 78, 1.0), (2, 2, 83, 1.5), (2, 3.5, 81, 0.5),
        (3, 0, 79, 1.0), (3, 1, 78, 1.0), (3, 2, 74, 2.0),
        (4, 0, 78, 1.0), (4, 1, 81, 0.5), (4, 1.5, 83, 0.5), (4, 2, 81, 1.0), (4, 3, 78, 1.0),
        (5, 0, 76, 1.0), (5, 1, 73, 1.0), (5, 2, 69, 2.0),
        (6, 0, 71, 1.0), (6, 1, 74, 1.0), (6, 2, 79, 1.5), (6, 3.5, 78, 0.5),
        (7, 0, 76, 2.0), (7, 2, 81, 1.0), (7, 3, 84, 1.0),
        # second half lifts an octave phrase higher
        (8, 0, 78, 1.0), (8, 1, 81, 0.5), (8, 1.5, 83, 0.5), (8, 2, 86, 1.0), (8, 3, 83, 1.0),
        (9, 0, 81, 1.5), (9, 1.5, 76, 0.5), (9, 2, 73, 1.0), (9, 3, 76, 1.0),
        (10, 0, 74, 1.0), (10, 1, 78, 1.0), (10, 2, 83, 1.5), (10, 3.5, 86, 0.5),
        (11, 0, 83, 1.0), (11, 1, 79, 1.0), (11, 2, 74, 2.0),
        (12, 0, 86, 1.0), (12, 1, 83, 1.0), (12, 2, 81, 1.0), (12, 3, 78, 1.0),
        (13, 0, 76, 1.0), (13, 1, 79, 1.0), (13, 2, 83, 2.0),
        (14, 0, 81, 1.0), (14, 1, 78, 1.0), (14, 2, 74, 1.0), (14, 3, 78, 1.0),
        (15, 0, 76, 2.0), (15, 2, 74, 1.0), (15, 3, 73, 1.0),
    ]

    for bar in range(16):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        # warm pad
        for n in chord:
            note(s.buf, t0, 4 * s.beat, hz(n - 12), 0.045, "soft", attack=0.30, decay=0.6, sustain=0.55)
        # bass: root, mid-bar answer, walk-up into the next bar
        note(s.buf, t0, 1.8 * s.beat, hz(root - 12), 0.24, "tri", attack=0.01, decay=1.4, sustain=0.35)
        note(s.buf, s.t(bar, 2), 1.4 * s.beat, hz(root - 12), 0.19, "tri", attack=0.01, decay=1.8, sustain=0.3)
        note(s.buf, s.t(bar, 3.5), 0.5 * s.beat, hz(root - 5), 0.13, "tri", attack=0.01, decay=3.0)
        # arpeggio + kit
        arp(s, bar, chord, notes=8, amp=0.052, kind="sine", decay=8.0)
        kick(s.buf, t0, 0.34)
        kick(s.buf, s.t(bar, 2), 0.24)
        snare(s.buf, s.t(bar, 1), 0.075)
        snare(s.buf, s.t(bar, 3), 0.075)
        for i in range(8):
            shaker(s.buf, s.t(bar, i * 0.5), 0.026 if i % 2 else 0.014)

    # the hook: a singing triangle lead doubled by a soft bell an octave up
    for bar, beat, midi, beats in melody:
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.98, hz(midi), 0.145, "tri",
             attack=0.012, decay=2.4, sustain=0.25, vib_hz=5.0, vib_depth=0.0025)
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.9, hz(midi + 12), 0.050, "bell",
             attack=0.006, decay=6.5)
    return s.buf


# --------------------------------------------------------------------------- #
#  Sunlit Meadow — bright C major, plucked arps, bird calls (108 BPM)
# --------------------------------------------------------------------------- #
def sunlit_meadow():
    reseed(11)
    s = Song(108.0, 8)
    C, G, Am, F = (60, 64, 67), (55, 59, 62), (57, 60, 64), (53, 57, 60)
    chords = [C, G, Am, F, C, G, F, G]
    roots = [36, 43, 45, 41, 36, 43, 41, 43]
    tune = [(0, 0, 76, 1.0), (0, 1.5, 79, 0.5), (0, 2, 81, 1.0), (0, 3, 79, 1.0),
            (1, 0, 76, 1.0), (1, 1, 74, 1.0), (1, 2, 71, 2.0),
            (2, 0, 72, 1.0), (2, 1, 76, 0.5), (2, 1.5, 79, 0.5), (2, 2, 76, 1.0), (2, 3, 72, 1.0),
            (3, 0, 69, 1.5), (3, 1.5, 72, 0.5), (3, 2, 77, 2.0),
            (4, 0, 76, 1.0), (4, 1.5, 79, 0.5), (4, 2, 84, 1.0), (4, 3, 81, 1.0),
            (5, 0, 79, 1.0), (5, 1, 76, 1.0), (5, 2, 74, 1.0), (5, 3, 71, 1.0),
            (6, 0, 72, 1.0), (6, 1, 77, 1.0), (6, 2, 81, 1.5), (6, 3.5, 79, 0.5),
            (7, 0, 74, 2.0), (7, 2, 71, 1.0), (7, 3, 74, 1.0)]

    for bar in range(8):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        for n in chord:
            note(s.buf, t0, 4 * s.beat, hz(n), 0.035, "soft", attack=0.25, decay=0.8, sustain=0.4)
        note(s.buf, t0, 1.5 * s.beat, hz(root), 0.22, "tri", attack=0.008, decay=2.2, sustain=0.3)
        note(s.buf, s.t(bar, 2), 1.0 * s.beat, hz(root + 7), 0.16, "tri", decay=3.0)
        note(s.buf, s.t(bar, 3), 0.9 * s.beat, hz(root), 0.14, "tri", decay=3.4)
        arp(s, bar, chord, notes=16, amp=0.040, kind="tri", decay=13.0, accent=0.016)
        kick(s.buf, t0, 0.28)
        kick(s.buf, s.t(bar, 2), 0.20)
        for i in range(8):
            shaker(s.buf, s.t(bar, i * 0.5), 0.020)

    for bar, beat, midi, beats in tune:
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.95, hz(midi), 0.13, "tri",
             attack=0.008, decay=2.6, sustain=0.2, vib_hz=5.4, vib_depth=0.002)
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.85, hz(midi + 12), 0.030, "bell", decay=9.0)

    # bird calls: quick two-note chirps sprinkled around the loop
    for bar in range(8):
        for beat in (1.25, 3.25):
            base = 88 + (bar * 3 + int(beat * 4)) % 7
            sweep(s.buf, s.t(bar, beat), 0.07, hz(base), hz(base + 4), 0.05, "sine", decay=24.0, wrap=True)
            sweep(s.buf, s.t(bar, beat + 0.12), 0.06, hz(base + 2), hz(base + 7), 0.038, "sine", decay=26.0, wrap=True)
    return s.buf


# --------------------------------------------------------------------------- #
#  Coral Reef — dreamy F major, sine pads, water droplets (84 BPM)
# --------------------------------------------------------------------------- #
def coral_reef():
    reseed(23)
    s = Song(84.0, 8)
    F, Dm, Bb, C = (53, 57, 60), (50, 53, 57), (46, 50, 53), (48, 52, 55)
    chords = [F, Dm, Bb, C, F, Dm, C, C]
    roots = [41, 38, 46, 36, 41, 38, 36, 36]
    tune = [(0, 0, 72, 2.0), (0, 2, 77, 1.0), (0, 3, 81, 1.0),
            (1, 0, 79, 1.5), (1, 1.5, 77, 0.5), (1, 2, 74, 2.0),
            (2, 0, 70, 1.0), (2, 1, 74, 1.0), (2, 2, 77, 2.0),
            (3, 0, 76, 1.5), (3, 1.5, 79, 0.5), (3, 2, 67, 2.0),
            (4, 0, 72, 2.0), (4, 2, 79, 1.0), (4, 3, 84, 1.0),
            (5, 0, 81, 1.5), (5, 1.5, 79, 0.5), (5, 2, 77, 2.0),
            (6, 0, 76, 1.0), (6, 1, 74, 1.0), (6, 2, 72, 2.0),
            (7, 0, 67, 2.0), (7, 2, 72, 1.0), (7, 3, 74, 1.0)]

    for bar in range(8):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        # long sine pad, gently detuned with a slow vibrato
        for n in chord:
            note(s.buf, t0, 4.1 * s.beat, hz(n), 0.062, "sine", attack=0.55, decay=0.25,
                 sustain=0.7, vib_hz=0.7, vib_depth=0.002)
            note(s.buf, t0, 4.1 * s.beat, hz(n + 12), 0.018, "sine", attack=0.7, decay=0.3, sustain=0.6)
        # deep sub bass, one long note per bar
        note(s.buf, t0, 3.9 * s.beat, hz(root - 12 if root > 40 else root), 0.20, "sine",
             attack=0.02, decay=0.7, sustain=0.55)
        # sparse water-drop arpeggio (bells, 4 per bar)
        for i in range(4):
            n = chord[i % 3] + (12 if i >= 3 else 0)
            note(s.buf, s.t(bar, i), 0.9, hz(n + 12), 0.055, "bell", attack=0.006, decay=9.0)
        # soft shaker "current"
        for i in range(8):
            shaker(s.buf, s.t(bar, i * 0.5 + 0.25), 0.012)

    for bar, beat, midi, beats in tune:
        note(s.buf, s.t(bar, beat), beats * s.beat, hz(midi), 0.125, "sine",
             attack=0.06, decay=1.1, sustain=0.4, vib_hz=4.2, vib_depth=0.0035)

    # bubbles: short rising blips scattered through the loop
    for bar in range(8):
        for beat, base in ((1.5, 96), (2.75, 103), (3.5, 91)):
            sweep(s.buf, s.t(bar, beat), 0.10, hz(base - 5), hz(base + 3), 0.035, "sine",
                  decay=18.0, wrap=True)
    return s.buf


# --------------------------------------------------------------------------- #
#  Candy Cloudland — music-box bells + bouncy bass (124 BPM)
# --------------------------------------------------------------------------- #
def candy_cloudland():
    reseed(31)
    s = Song(124.0, 8)
    G, Em, C, D = (55, 59, 62), (52, 55, 59), (48, 52, 55), (50, 54, 57)
    chords = [G, Em, C, D, G, Em, C, D]
    roots = [43, 40, 36, 38, 43, 40, 36, 38]
    tune = [(0, 0, 79, 0.5), (0, 0.5, 83, 0.5), (0, 1, 86, 0.5), (0, 2, 83, 0.5), (0, 2.5, 79, 0.5), (0, 3, 83, 0.5),
            (1, 0, 88, 0.5), (1, 1, 86, 0.5), (1, 1.5, 83, 0.5), (1, 2, 79, 1.0),
            (2, 0, 84, 0.5), (2, 0.5, 88, 0.5), (2, 1, 91, 0.5), (2, 2, 88, 0.5),
            (3, 0, 86, 0.5), (3, 1, 83, 0.5), (3, 2, 81, 0.5), (3, 3, 78, 0.5),
            (4, 0, 83, 1.0), (4, 1.5, 86, 0.5), (4, 2, 91, 1.0),
            (5, 0, 88, 1.0), (5, 1.5, 86, 0.5), (5, 2, 83, 1.0),
            (6, 0, 84, 0.5), (6, 0.5, 86, 0.5), (6, 1, 88, 0.5), (6, 2, 84, 1.0),
            (7, 0, 86, 0.5), (7, 1, 90, 0.5), (7, 2, 86, 1.0)]

    for bar in range(8):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        # bouncy staccato bass
        for i in (0, 1.5, 2, 3.5):
            note(s.buf, s.t(bar, i), 0.34 * s.beat, hz(root), 0.22, "tri", decay=16.0)
        # music-box sparkle arp
        arp(s, bar, chord, notes=16, amp=0.034, kind="bell", decay=18.0, octave=24, accent=0.012)
        kick(s.buf, t0, 0.34)
        kick(s.buf, s.t(bar, 1), 0.22)
        kick(s.buf, s.t(bar, 2), 0.30)
        kick(s.buf, s.t(bar, 3), 0.22)
        clap(s.buf, s.t(bar, 1), 0.13)
        clap(s.buf, s.t(bar, 3), 0.13)
        for i in range(8):
            hat(s.buf, s.t(bar, i * 0.5), 0.032, decay=60.0)

    for bar, beat, midi, beats in tune:
        note(s.buf, s.t(bar, beat), min(beats * s.beat * 0.9, 0.42), hz(midi), 0.15, "bell",
             attack=0.003, decay=11.0)
    return s.buf


# --------------------------------------------------------------------------- #
#  Magma Forge — D minor, saw bass, metallic hits, toms (112 BPM)
# --------------------------------------------------------------------------- #
def magma_forge():
    reseed(41)
    s = Song(112.0, 8)
    Dm, Bb, Gm, A = (62, 65, 69), (58, 62, 65), (55, 58, 62), (57, 61, 64)
    chords = [Dm, Bb, Gm, A, Dm, Bb, Gm, A]
    roots = [38, 34, 43, 45, 38, 34, 43, 45]

    for bar in range(8):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        # thick saw bass on 8ths with an octave kick-up on the last 8th
        for i in range(8):
            n = root - 12 + (12 if i == 7 else 0)
            note(s.buf, s.t(bar, i * 0.5), 0.42 * s.beat, hz(n), 0.21, "saw",
                 attack=0.006, decay=8.0, sustain=0.2)
        # dark pad
        for n in chord:
            note(s.buf, t0, 4 * s.beat, hz(n - 12), 0.045, "saw", attack=0.35, decay=0.5, sustain=0.5)
        # metallic anvil hits + syncopated minor arp
        for i in range(8):
            n = chord[i % 3]
            note(s.buf, s.t(bar, i * 0.5 + 0.25), 0.3 * s.beat, hz(n), 0.05, "square", decay=20.0)
        if bar % 2 == 0:
            noise(s.buf, s.t(bar, 2.5), 0.22, 0.10, decay=16.0, wrap=True, lowpass=0.85)
        # kit: heavy 1 + 3, tom fills on the last bar
        kick(s.buf, t0, 0.50, f0=110.0, f1=38.0, dur=0.30, decay=11.0)
        kick(s.buf, s.t(bar, 1.5), 0.30, f0=110.0, f1=40.0, dur=0.24, decay=13.0)
        kick(s.buf, s.t(bar, 2), 0.44, f0=110.0, f1=38.0, dur=0.28, decay=12.0)
        snare(s.buf, s.t(bar, 1), 0.13)
        snare(s.buf, s.t(bar, 3), 0.12)
        if bar == 7:
            tom(s.buf, s.t(bar, 3.0), 0.30, f=98.0)
            tom(s.buf, s.t(bar, 3.5), 0.34, f=78.0)
        for i in range(8):
            hat(s.buf, s.t(bar, i * 0.5), 0.030, decay=48.0)

    # low brass-like stabs answering each other
    for bar in range(8):
        chord = chords[bar]
        for beat, dur in ((0.0, 0.8), (2.5, 0.6)):
            for n in chord:
                note(s.buf, s.t(bar, beat), dur * s.beat, hz(n - 12), 0.085, "saw",
                     attack=0.02, decay=4.0, sustain=0.2)
    return s.buf


# --------------------------------------------------------------------------- #
#  Autumn Courtyard — warm A minor plucks, rim clicks (94 BPM)
# --------------------------------------------------------------------------- #
def autumn_courtyard():
    reseed(53)
    s = Song(94.0, 8)
    Am, F, C, G = (57, 60, 64), (53, 57, 60), (48, 52, 55), (55, 59, 62)
    chords = [Am, F, C, G, Am, F, G, G]
    roots = [45, 41, 36, 43, 45, 41, 43, 43]
    tune = [(0, 0, 72, 1.5), (0, 1.5, 76, 0.5), (0, 2, 79, 1.0), (0, 3, 76, 1.0),
            (1, 0, 77, 1.0), (1, 1, 76, 1.0), (1, 2, 72, 2.0),
            (2, 0, 76, 1.0), (2, 1, 79, 1.0), (2, 2, 84, 1.0), (2, 3, 79, 1.0),
            (3, 0, 81, 1.5), (3, 1.5, 79, 0.5), (3, 2, 76, 2.0),
            (4, 0, 72, 1.0), (4, 1, 76, 1.0), (4, 2, 72, 1.0), (4, 3, 69, 1.0),
            (5, 0, 72, 1.5), (5, 1.5, 77, 0.5), (5, 2, 76, 2.0),
            (6, 0, 74, 1.0), (6, 1, 79, 1.0), (6, 2, 83, 1.5), (6, 3.5, 81, 0.5),
            (7, 0, 79, 2.0), (7, 2, 74, 1.0), (7, 3, 71, 1.0)]

    for bar in range(8):
        chord, root = chords[bar], roots[bar]
        t0 = s.t(bar)
        for n in chord:
            note(s.buf, t0, 4.05 * s.beat, hz(n - 12), 0.040, "soft", attack=0.3, decay=0.7, sustain=0.5)
        note(s.buf, t0, 2.0 * s.beat, hz(root), 0.22, "tri", attack=0.01, decay=1.8, sustain=0.35)
        note(s.buf, s.t(bar, 2.5), 1.4 * s.beat, hz(root + 7), 0.15, "tri", decay=3.0)
        # finger-picked arp: 8ths, slightly swung feel via the second 8th
        arp(s, bar, chord, notes=8, amp=0.052, kind="tri", decay=10.0, accent=0.010)
        kick(s.buf, t0, 0.26)
        kick(s.buf, s.t(bar, 2.5), 0.18)
        # rim click
        noise(s.buf, s.t(bar, 1), 0.05, 0.055, decay=60.0, wrap=True, lowpass=0.6)
        noise(s.buf, s.t(bar, 3), 0.05, 0.050, decay=60.0, wrap=True, lowpass=0.6)
        for i in range(8):
            shaker(s.buf, s.t(bar, i * 0.5), 0.016)

    for bar, beat, midi, beats in tune:
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.96, hz(midi), 0.125, "tri",
             attack=0.01, decay=2.2, sustain=0.22, vib_hz=4.6, vib_depth=0.002)
        note(s.buf, s.t(bar, beat), beats * s.beat * 0.85, hz(midi - 12), 0.035, "soft", decay=4.0)
    return s.buf


TRACKS = [
    ("music_menu.wav", 0.80, title_theme),
    ("music_map_0.wav", 0.80, sunlit_meadow),
    ("music_map_1.wav", 0.78, coral_reef),
    ("music_map_2.wav", 0.82, candy_cloudland),
    ("music_map_3.wav", 0.84, magma_forge),
    ("music_map_4.wav", 0.80, autumn_courtyard),
]
