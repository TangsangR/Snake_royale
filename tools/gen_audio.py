#!/usr/bin/env python3
# made by Tangsang rai
"""Generates every SNAKE ROYALE sound (stdlib only, no deps, no downloads).

    python tools/gen_audio.py     ->  assets/audio/*.wav

Music loops come from audio_music.py (rendered at 22.05 kHz to keep the files small);
the sound effects are built here and softened with a gentle lowpass so nothing is harsh.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import audio_synth as syn
from audio_synth import note, noise, sweep, soften, save, reseed, hz
from audio_music import TRACKS as MUSIC

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "audio")


def blank(seconds):
    return [0.0] * int(seconds * syn.SR)


def bubble(buf, start, dur, f0, f1, amp, wobble=13.0, depth=0.06, decay=16.0, attack=0.012):
    """Soap-bubble tone: a soft sine that slides and wobbles."""
    sweep(buf, start, dur, f0, f1, amp, "sine", decay=decay, wrap=False,
          vib_hz=wobble, vib_depth=depth, attack=attack)


def air(buf, start, dur, amp, decay=22.0, lowpass=0.18, attack=0.02):
    """Breathy puff of air (lowpassed noise with a soft attack)."""
    noise(buf, start, dur, amp, decay=decay, wrap=False, lowpass=lowpass, attack=attack)


def sound_effects():
    out = {}

    # --- UI: chunky cartoon pop for clicks, bubbly air for hover -------------------------
    b = blank(0.14)
    sweep(b, 0.0, 0.09, 520.0, 230.0, 0.50, "sine", decay=17.0)
    air(b, 0.0, 0.05, 0.16, decay=60.0, lowpass=0.35)
    note(b, 0.0, 0.05, 900.0, 0.10, "sine", decay=40.0, wrap=False)
    out["click"] = b

    b = blank(0.20)
    bubble(b, 0.0, 0.14, 470.0, 780.0, 0.34, wobble=15.0, depth=0.07, decay=13.0, attack=0.02)
    air(b, 0.0, 0.16, 0.13, decay=20.0, lowpass=0.14, attack=0.03)
    out["hover"] = b

    b = blank(0.34)
    bubble(b, 0.0, 0.14, 880.0, 1080.0, 0.34, wobble=11.0, depth=0.04, decay=17.0)
    bubble(b, 0.09, 0.20, 1160.0, 1420.0, 0.34, wobble=11.0, depth=0.04, decay=14.0)
    out["confirm"] = b

    b = blank(0.32)
    bubble(b, 0.0, 0.13, 1020.0, 860.0, 0.32, wobble=11.0, depth=0.04, decay=17.0)
    bubble(b, 0.08, 0.20, 760.0, 620.0, 0.32, wobble=11.0, depth=0.04, decay=14.0)
    out["back"] = b

    b = blank(0.40)
    for k, f in enumerate((190.0, 150.0)):
        sweep(b, k * 0.17, 0.13, f, f * 0.9, 0.40, "tri", decay=12.0)
        note(b, k * 0.17, 0.12, f * 2.0, 0.12, "square", decay=16.0, wrap=False)
    out["error"] = b

    b = blank(0.38)
    for k, f in enumerate((700.0, 880.0, 1180.0)):
        bubble(b, k * 0.07, 0.20, f * 0.9, f * 1.15, 0.32, wobble=12.0, depth=0.05, decay=15.0)
    out["join"] = b

    b = blank(0.46)
    sweep(b, 0.0, 0.24, 300.0, 900.0, 0.26, "tri", decay=6.0)
    bubble(b, 0.16, 0.26, 900.0, 1040.0, 0.30, wobble=10.0, depth=0.03, decay=13.0)
    air(b, 0.14, 0.26, 0.10, decay=14.0, lowpass=0.2)
    out["create"] = b

    b = blank(0.95)
    sweep(b, 0.0, 0.36, 220.0, 1320.0, 0.26, "tri", decay=3.0)
    for k, n in enumerate((60, 67, 72, 76)):
        note(b, 0.26 + k * 0.025, 0.60, hz(n), 0.22, "soft", attack=0.012, decay=3.0, wrap=False)
    noise(b, 0.26, 0.30, 0.09, decay=11.0, wrap=False, lowpass=0.2)
    out["start"] = b

    # --- Pickups: three different bubbles so eating never repeats itself ------------------
    b = blank(0.16)
    bubble(b, 0.0, 0.12, 620.0, 1180.0, 0.42, wobble=14.0, depth=0.05, decay=20.0)
    out["eat1"] = b

    b = blank(0.20)
    bubble(b, 0.0, 0.07, 780.0, 980.0, 0.36, wobble=16.0, depth=0.04, decay=26.0)
    bubble(b, 0.055, 0.10, 880.0, 1280.0, 0.38, wobble=16.0, depth=0.04, decay=22.0)
    out["eat2"] = b

    b = blank(0.20)
    bubble(b, 0.0, 0.15, 430.0, 210.0, 0.44, wobble=9.0, depth=0.05, decay=17.0, attack=0.016)
    air(b, 0.0, 0.10, 0.12, decay=30.0, lowpass=0.2, attack=0.01)
    out["eat3"] = b

    # --- Match events ---------------------------------------------------------------------
    b = blank(0.78)
    sweep(b, 0.0, 0.66, 520.0, 62.0, 0.40, "saw", decay=3.2)
    air(b, 0.0, 0.46, 0.16, decay=7.0, lowpass=0.22)
    out["death"] = b

    b = blank(0.22)
    air(b, 0.0, 0.09, 0.22, decay=38.0, lowpass=0.5)
    bubble(b, 0.0, 0.14, 720.0, 900.0, 0.34, wobble=14.0, depth=0.05, decay=22.0)
    out["kill"] = b

    b = blank(0.16)
    bubble(b, 0.0, 0.11, 1000.0, 1120.0, 0.34, wobble=12.0, depth=0.03, decay=26.0)
    out["count"] = b

    b = blank(0.70)
    for k in range(2):
        sweep(b, k * 0.28, 0.24, hz(79), hz(79), 0.30, "tri", decay=9.0)
        sweep(b, k * 0.28 + 0.14, 0.12, hz(76), hz(76), 0.30, "tri", decay=11.0)
    out["zone"] = b

    b = blank(0.34)
    air(b, 0.0, 0.28, 0.24, decay=8.0, lowpass=0.11, attack=0.05)
    sweep(b, 0.0, 0.26, 300.0, 880.0, 0.14, "tri", decay=5.0)
    out["boost"] = b

    return out


def main():
    os.makedirs(OUT, exist_ok=True)
    reseed(20260214)

    # music at a lower sample rate keeps the loops under ~1.5 MB each
    syn.SR = 22050
    print("Music:")
    for name, peak, fn in MUSIC:
        secs, kb = save(os.path.join(OUT, name), fn(), peak)
        print("  %-18s %7.1f KB  %5.2fs" % (name, kb, secs))

    syn.SR = 32000
    print("Sound effects:")
    for name, buf in sound_effects().items():
        secs, kb = save(os.path.join(OUT, "sfx_%s.wav" % name), soften(buf, 0.45), 0.72)
        print("  %-18s %7.1f KB  %5.2fs" % ("sfx_%s.wav" % name, kb, secs))

    print("Wrote %s" % os.path.normpath(OUT))


if __name__ == "__main__":
    main()
