"""Generate original 8-bit style sound effects for Trevor (square-wave chiptune blips).

Usage: python tools/make_sounds.py   -> writes .wav files into scripts/SillyCast/TrevorSounds/
"""
import math
import os
import random
import struct
import wave

RATE = 22050
OUT = os.path.join(os.path.dirname(__file__), "..", "scripts", "SillyCast", "TrevorSounds")


def square(freq, t, duty=0.5):
    return 1.0 if (t * freq) % 1.0 < duty else -1.0


def tone(f_start, f_end, dur, duty=0.5, vol=0.35, vibrato=0.0):
    n = int(RATE * dur)
    out = []
    for i in range(n):
        t = i / RATE
        k = i / max(n - 1, 1)
        f = f_start + (f_end - f_start) * k
        if vibrato:
            f *= 1 + vibrato * math.sin(2 * math.pi * 12 * t)
        env = min(1.0, (n - i) / (RATE * 0.02))  # short fade-out to avoid clicks
        out.append(square(f, t, duty) * vol * env)
    return out


def notes(seq, dur, duty=0.5):
    out = []
    for f in seq:
        out += tone(f, f, dur, duty)
    return out


def noise(dur, vol=0.3):
    n = int(RATE * dur)
    return [random.uniform(-1, 1) * vol * (1 - i / n) for i in range(n)]


SOUNDS = {
    "boing": tone(180, 900, 0.28, duty=0.25),
    "bling": notes([1320, 1760, 2093], 0.07, duty=0.25),
    "warp": tone(700, 90, 0.6, duty=0.5, vibrato=0.15),
    "levelup": notes([392, 523, 659, 784, 1046, 784, 1046], 0.06),
    "bonk": tone(220, 110, 0.12, duty=0.5) + noise(0.06),
    "pew": tone(1600, 300, 0.18, duty=0.125),
    "wahoo": tone(300, 700, 0.15, duty=0.5, vibrato=0.05) + tone(700, 500, 0.2, duty=0.5, vibrato=0.08),
    "oops": notes([523, 494, 466, 440], 0.12) + tone(440, 200, 0.3, vibrato=0.1),
}


def write(name, samples):
    path = os.path.join(OUT, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 32767)) for s in samples))
    print("wrote", os.path.normpath(path))


if __name__ == "__main__":
    random.seed(42)
    os.makedirs(OUT, exist_ok=True)
    for name, samples in SOUNDS.items():
        write(name, samples)
