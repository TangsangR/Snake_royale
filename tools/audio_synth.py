#!/usr/bin/env python3
# made by Tangsang rai
"""Tiny software synth used to generate every SNAKE ROYALE sound (stdlib only).

SR is a module global on purpose: the generator lowers it to 22.05 kHz while
rendering music loops (smaller files) and keeps 32 kHz for sound effects.
"""
import array
import math
import os
import wave

SR = 32000
TAU = 2.0 * math.pi


def hz(note):
    """MIDI note number -> frequency in Hz."""
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def _wave(kind, phase):
    if kind == "sine":
        return math.sin(phase)
    if kind == "tri":
        return 2.0 / math.pi * math.asin(math.sin(phase))
    if kind == "saw":
        return 2.0 * ((phase / TAU) % 1.0) - 1.0
    if kind == "square":
        return 1.0 if math.sin(phase) > 0.0 else -1.0
    if kind == "soft":  # mellow organ-ish: fundamental + 2nd + 3rd partial
        return math.sin(phase) + 0.32 * math.sin(2.0 * phase) + 0.12 * math.sin(3.0 * phase)
    if kind == "bell":  # music box / glockenspiel partials
        return math.sin(phase) + 0.45 * math.sin(2.76 * phase) * 0.6 + 0.25 * math.sin(5.4 * phase) * 0.35
    return math.sin(phase)


def note(buf, start, dur, freq, amp, kind="sine", attack=0.004, decay=6.0,
         sustain=0.0, vib_hz=0.0, vib_depth=0.0, wrap=True, release=0.006):
    """One enveloped tone. wrap=True folds the tail back to the loop start."""
    n = max(1, int(dur * SR))
    i0 = int(start * SR)
    size = len(buf)
    phase = 0.0
    rel = max(8, int(release * SR))
    for i in range(n):
        t = i / SR
        f = freq
        if vib_depth:
            f *= 1.0 + vib_depth * math.sin(TAU * vib_hz * t)
        phase += TAU * f / SR
        env = min(1.0, t / attack) * (sustain + (1.0 - sustain) * math.exp(-decay * t))
        if i < rel:  # soft attack ramp so nothing clicks
            env *= i / rel
        if i > n - rel:
            env *= (n - i) / rel
        j = i0 + i
        if wrap:
            j %= size
        elif j >= size:
            break
        buf[j] += amp * env * _wave(kind, phase)


def noise(buf, start, dur, amp, decay=30.0, wrap=True, lowpass=0.0, attack=0.001):
    """White-noise burst (hats, snares, air, whooshes). lowpass 0..1 = duller."""
    n = max(1, int(dur * SR))
    i0 = int(start * SR)
    size = len(buf)
    prev = 0.0
    att = max(8, int(attack * SR))
    rel = max(8, int(0.004 * SR))
    for i in range(n):
        t = i / SR
        env = math.exp(-decay * t)
        if i < att:
            env *= i / att
        if i > n - rel:
            env *= (n - i) / rel
        s = random_sym()
        if lowpass > 0.0:
            prev += lowpass * (s - prev)
            s = prev
        j = i0 + i
        if wrap:
            j %= size
        elif j >= size:
            break
        buf[j] += amp * env * s


_TWIDDLE = 22222


def random_sym():
    """Deterministic cheap noise sample in [-1, 1] (xorshift, seedable)."""
    global _TWIDDLE
    x = _TWIDDLE
    x ^= (x << 13) & 0xFFFFFFFF
    x ^= x >> 17
    x ^= (x << 5) & 0xFFFFFFFF
    _TWIDDLE = x & 0xFFFFFFFF
    return (_TWIDDLE / 2147483647.5) - 1.0


def reseed(seed):
    global _TWIDDLE
    _TWIDDLE = (seed * 2654435761) & 0xFFFFFFFF or 22222


def sweep(buf, start, dur, f0, f1, amp, kind="sine", decay=4.0, wrap=False,
          vib_hz=0.0, vib_depth=0.0, attack=0.004):
    """Gliding tone (f0 -> f1) with an optional wobble."""
    n = max(1, int(dur * SR))
    i0 = int(start * SR)
    size = len(buf)
    phase = 0.0
    rel = max(8, int(0.006 * SR))
    for i in range(n):
        t = i / SR
        k = i / n
        f = f0 + (f1 - f0) * k
        if vib_depth:
            f *= 1.0 + vib_depth * math.sin(TAU * vib_hz * t)
        phase += TAU * f / SR
        env = math.exp(-decay * t) * min(1.0, t / max(attack, 1e-4))
        if i > n - rel:
            env *= (n - i) / rel
        j = i0 + i
        if wrap:
            j %= size
        elif j >= size:
            break
        buf[j] += amp * env * _wave(kind, phase)


# --- drum kit -------------------------------------------------------------------------------
def kick(buf, start, amp=0.5, wrap=True, f0=140.0, f1=46.0, dur=0.22, decay=15.0):
    sweep(buf, start, dur, f0, f1, amp, "sine", decay=decay, wrap=wrap)


def snare(buf, start, amp=0.2, wrap=True):
    noise(buf, start, 0.15, amp, decay=26.0, wrap=wrap, lowpass=0.55)
    note(buf, start, 0.09, 190.0, amp * 0.4, "tri", decay=34.0, wrap=wrap)


def hat(buf, start, amp=0.05, wrap=True, decay=70.0):
    noise(buf, start, 0.05, amp, decay=decay, wrap=wrap, lowpass=0.7)


def clap(buf, start, amp=0.16, wrap=True):
    """Three micro-bursts: the classic cartoon clap."""
    for k in range(3):
        noise(buf, start + k * 0.011, 0.05, amp * (1.0 - 0.2 * k), decay=48.0, wrap=wrap, lowpass=0.6)


def tom(buf, start, amp=0.35, wrap=True, f=92.0):
    sweep(buf, start, 0.30, f * 1.5, f * 0.75, amp, "sine", decay=9.0, wrap=wrap)


def shaker(buf, start, amp=0.03, wrap=True):
    noise(buf, start, 0.07, amp, decay=40.0, wrap=wrap, lowpass=0.3, attack=0.012)


# --- post ---------------------------------------------------------------------------------
def normalise(buf, peak=0.86):
    top = max(1e-9, max(abs(v) for v in buf))
    k = peak / top
    return [v * k for v in buf]


def soften(buf, alpha=0.4, fade=0.012):
    """One-pole lowpass + short fade: takes the digital edge off a sound effect."""
    out = []
    prev = 0.0
    for v in buf:
        prev += alpha * (v - prev)
        out.append(prev)
    n = len(out)
    k = min(n // 2, max(1, int(fade * SR)))
    for i in range(k):
        g = i / k
        out[i] *= g
        out[n - 1 - i] *= g
    return out


def mix(*bufs):
    """Sums same-length buffers (for layering variants)."""
    out = [0.0] * max(len(b) for b in bufs)
    for b in bufs:
        for i, v in enumerate(b):
            out[i] += v
    return out


def save(path, buf, peak=0.86):
    buf = normalise(buf, peak)
    data = array.array("h")
    for v in buf:
        s = max(-1.0, min(1.0, v))
        data.append(int(s * 32767.0))
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(data.tobytes())
    return len(buf) / SR, os.path.getsize(path) / 1024.0
