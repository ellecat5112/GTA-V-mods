"""Generate original 8-bit style sound effects for the mods (square-wave chiptune blips).

Usage: python tools/make_sounds.py
  -> release/SillyTrainer/SillyTrainer/Trevor/Sounds/*.wav
  -> release/SillyTrainer/SillyTrainer/Kachow/Sounds/*.wav
  -> release/SillyTrainer/SillyTrainer/MysteryMachine/Sounds/*.wav
"""
import math
import os
import random
import struct
import wave

RATE = 22050
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "release", "SillyTrainer", "SillyTrainer")
TREVOR_OUT = os.path.join(ROOT, "Trevor", "Sounds")
random.seed(42)  # before the tables below are built, so output is repeatable
KACHOW_OUT = os.path.join(ROOT, "Kachow", "Sounds")
MYSTERY_OUT = os.path.join(ROOT, "MysteryMachine", "Sounds")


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
        out += [0.0] * int(RATE * dur) if f == 0 else tone(f, f, dur, duty)
    return out


def sine(f_start, f_end, dur, vol=0.4, vibrato=0.0, vib_rate=6.0):
    """Smooth sine sweep with optional wobble (theremin-style)."""
    n = int(RATE * dur)
    out, phase = [], 0.0
    for i in range(n):
        t = i / RATE
        k = i / max(n - 1, 1)
        f = (f_start + (f_end - f_start) * k) * (1 + vibrato * math.sin(2 * math.pi * vib_rate * t))
        phase += 2 * math.pi * f / RATE
        env = min(1.0, i / (RATE * 0.03), (n - i) / (RATE * 0.05))
        out.append(math.sin(phase) * vol * env)
    return out


def noise(dur, vol=0.3):
    n = int(RATE * dur)
    return [random.uniform(-1, 1) * vol * (1 - i / n) for i in range(n)]


def mix(*layers):
    n = max(len(l) for l in layers)
    return [sum(l[i] for l in layers if i < len(l)) / len(layers) * 1.6 for i in range(n)]


TREVOR = {
    "boing": tone(180, 900, 0.28, duty=0.25),
    "bling": notes([1320, 1760, 2093], 0.07, duty=0.25),
    "warp": tone(700, 90, 0.6, duty=0.5, vibrato=0.15),
    "levelup": notes([392, 523, 659, 784, 1046, 784, 1046], 0.06),
    "bonk": tone(220, 110, 0.12, duty=0.5) + noise(0.06),
    "pew": tone(1600, 300, 0.18, duty=0.125),
    "wahoo": tone(300, 700, 0.15, duty=0.5, vibrato=0.05) + tone(700, 500, 0.2, duty=0.5, vibrato=0.08),
    "oops": notes([523, 494, 466, 440], 0.12) + tone(440, 200, 0.3, vibrato=0.1),
}


KACHOW = {
    "kachow_zap": noise(0.05, 0.4) + tone(2400, 600, 0.35, duty=0.125, vibrato=0.2),
    "zoom": tone(220, 520, 0.45, duty=0.5, vibrato=0.03) + tone(520, 160, 0.5, duty=0.5, vibrato=0.03),
    "honk": mix(notes([440, 0, 440], 0.12), notes([554, 0, 554], 0.12)),
    "sparkle": notes([1568, 2093, 2637, 3136, 2637, 3136], 0.05, duty=0.125),
}


MYSTERY = {
    "theremin": sine(400, 900, 0.6, vibrato=0.04) + sine(900, 300, 0.9, vibrato=0.06),
    "ghost_woo": sine(220, 480, 0.5, vol=0.35, vibrato=0.03, vib_rate=4) + sine(480, 180, 0.8, vol=0.35, vibrato=0.05, vib_rate=4),
    "creak": [s * (0.6 + 0.4 * math.sin(i / 300)) for i, s in enumerate(tone(140, 90, 0.7, duty=0.08, vol=0.25, vibrato=0.08))],
    "run_away": notes([523, 659, 523, 659, 523, 659, 784, 0, 784, 880, 988, 1175], 0.06, duty=0.25),
}


def write(out, name, samples):
    path = os.path.join(out, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1, min(1, s)) * 32767)) for s in samples))
    print("wrote", os.path.normpath(path))


if __name__ == "__main__":
    random.seed(42)
    for out, sounds in ((TREVOR_OUT, TREVOR), (KACHOW_OUT, KACHOW), (MYSTERY_OUT, MYSTERY)):
        os.makedirs(out, exist_ok=True)
        for name, samples in sounds.items():
            write(out, name, samples)
