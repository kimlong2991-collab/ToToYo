#!/usr/bin/env python3
"""Builds app/src/main/assets/sounds.bin. Every sound is calculated here, nothing is recorded.

Run it only after changing a sound:  python3 tools/build_sounds.py
Needs: pip install numpy
Add a folder name to also get .wav files for listening.
"""
import struct
import sys
import wave
from pathlib import Path

import numpy as np

OUT = Path(__file__).parent.parent / "app/src/main/assets/sounds.bin"
RATE = 24000
chance = np.random.default_rng(7)


def seconds(length):
    return np.arange(int(length * RATE)) / RATE


def noise(length):
    return chance.uniform(-1, 1, int(length * RATE))


def band(sound, low, high, soft=0.35):
    """Keeps the frequencies from low to high."""
    spectrum = np.fft.rfft(sound)
    f = np.fft.rfftfreq(len(sound), 1 / RATE)
    octaves_low = np.log2(np.maximum(f, 1) / max(low, 1)) / soft
    octaves_high = np.log2(max(high, 1) / np.maximum(f, 1)) / soft
    keep = 1 / (1 + np.exp(-4 * octaves_low)) / (1 + np.exp(-4 * octaves_high))
    return np.fft.irfft(spectrum * keep, len(sound))


def fade(length, fall, rise=0.001):
    t = seconds(length)
    return np.minimum(1, t / rise) * np.exp(-t / fall)


def tone(length, start, end=None, shape=0.0):
    """A sine that slides from one pitch to another. shape adds overtones."""
    t = seconds(length)
    end = end or start
    pitch = start * (end / start) ** (t / length)
    phase = 2 * np.pi * np.cumsum(pitch) / RATE
    return np.sin(phase) + shape * (np.sin(2 * phase) * 0.5 + np.sin(3 * phase) * 0.33)


def layers(length, *parts):
    """Adds (start, volume, sound) together."""
    out = np.zeros(int(length * RATE))
    for start, volume, sound in parts:
        i = int(start * RATE)
        n = min(len(sound), len(out) - i)
        out[i:i + n] += volume * sound[:n]
    return out


def press(sound, amount):
    """Makes quiet parts louder, like a loud sound on a small speaker."""
    return np.tanh(sound / np.max(np.abs(sound)) * amount) / np.tanh(amount)


def echo(sound, length, gaps=((0.061, 0.30), (0.113, 0.20), (0.190, 0.13), (0.310, 0.08))):
    dull = band(np.concatenate([sound, np.zeros(int(length * RATE))]), 80, 1800)
    out = np.concatenate([sound, np.zeros(int(length * RATE))])
    for gap, volume in gaps:
        i = int(gap * RATE)
        out[i:] += dull[:-i] * volume
    return out


def chord(notes, length, gap, fall, shape=0.35):
    total = gap * (len(notes) - 1) + length
    return layers(total, *[(i * gap, 1, tone(length, n, shape=shape) * fade(length, fall, 0.004))
                           for i, n in enumerate(notes)])


def shot(crack, body, tail, pitch):
    sound = layers(0.42,
                   (0, 1.0, band(noise(0.10), 900, 9500) * fade(0.10, crack)),
                   (0, 1.1, band(noise(0.30), 140, 1600) * fade(0.30, body)),
                   (0, 1.3, tone(0.20, pitch, pitch * 0.32) * fade(0.20, body * 0.9)),
                   (0.01, 0.35, band(noise(0.40), 200, 2600) * fade(0.40, tail)))
    return echo(press(sound, 3.2), 0.45)


def metal(length, pitches, fall):
    return sum(tone(length, p) * fade(length, fall * (1 - 0.12 * i)) for i, p in enumerate(pitches))


def click(length=0.05, low=1500, high=8000, fall=0.006):
    return band(noise(length), low, high) * fade(length, fall)


def step(low, high, fall, thump):
    grains = band(noise(0.17), low, high) * fade(0.17, fall, 0.012)
    return layers(0.17, (0, 1.0, grains), (0.045, 0.5, band(noise(0.12), low, high) * fade(0.12, fall, 0.01)),
                  (0, thump, tone(0.09, 120, 60) * fade(0.09, 0.02)))


def splash():
    out = band(noise(0.45), 350, 3800) * fade(0.45, 0.10, 0.03)
    for i in range(9):
        start = 0.03 + 0.035 * i
        pitch = chance.uniform(500, 1300)
        out += layers(0.45, (start, 0.16, tone(0.05, pitch, pitch * 1.7) * fade(0.05, 0.014)))
    return out


def loop(sound, overlap=0.5):
    """Blends the end into the start, so it repeats without a gap."""
    n = int(overlap * RATE)
    out = sound[:-n].copy()
    t = np.linspace(0, np.pi / 2, n)
    out[:n] = out[:n] * np.sin(t) + sound[-n:] * np.cos(t)
    return out


def wind(low, high, wave_speed):
    length = 4.5
    t = seconds(length)
    swell = 0.75 + 0.25 * np.sin(2 * np.pi * t * wave_speed / 4.0)
    return loop(band(noise(length), low, high, 0.8) * swell)


def engines():
    length = 3.5
    t = seconds(length)
    hum = sum(np.sin(2 * np.pi * f * t + f) / (1 + i * 0.7) for i, f in enumerate((62, 93, 124, 186, 248, 310)))
    beat = 0.8 + 0.2 * np.sin(2 * np.pi * 6 * t)
    air = band(noise(length), 180, 1500, 0.8)
    return loop(hum / 3 * beat + air / np.max(np.abs(air)) * 0.55)


def explosion():
    sound = layers(1.3,
                   (0, 1.0, band(noise(0.30), 700, 7000) * fade(0.30, 0.05)),
                   (0, 1.6, band(noise(1.3), 40, 700) * fade(1.3, 0.26, 0.004)),
                   (0, 1.5, tone(0.8, 95, 26) * fade(0.8, 0.20)),
                   (0.10, 0.4, band(noise(1.1), 300, 2600) * fade(1.1, 0.30, 0.05)))
    return echo(press(sound, 2.6), 0.4)


def reload_out():
    return layers(0.34, (0, 0.8, click(0.05, 1200, 6000)), (0, 0.35, metal(0.10, (1900, 2750), 0.02)),
                  (0.10, 0.5, band(noise(0.16), 900, 4200) * fade(0.16, 0.05, 0.03)),
                  (0.25, 0.6, click(0.06, 500, 3000, 0.012)))


def reload_in():
    return layers(0.42, (0, 1.0, click(0.06, 600, 4200, 0.012)), (0, 0.5, tone(0.06, 210, 120) * fade(0.06, 0.015)),
                  (0.17, 0.7, click(0.05, 1500, 7500)), (0.17, 0.35, metal(0.12, (1650, 2480, 3300), 0.022)),
                  (0.27, 0.9, click(0.06, 1200, 7000, 0.009)), (0.27, 0.4, metal(0.12, (1450, 2210), 0.025)))


def target_down():
    return layers(0.55, (0, 0.8, band(noise(0.20), 300, 2600) * fade(0.20, 0.03)),
                  (0, 0.7, tone(0.14, 300, 170) * fade(0.14, 0.04)),
                  (0.27, 1.0, band(noise(0.24), 120, 1400) * fade(0.24, 0.05)),
                  (0.27, 0.9, tone(0.2, 130, 70) * fade(0.2, 0.05)))


def parachute():
    return layers(0.9, (0, 0.8, band(noise(0.5), 400, 3500) * fade(0.5, 0.14, 0.12)),
                  (0.16, 1.2, band(noise(0.5), 90, 900) * fade(0.5, 0.09, 0.01)),
                  (0.30, 0.35, band(noise(0.6), 300, 1800) * fade(0.6, 0.18, 0.1)))


# Name, sound, loudness, repeats. Same order as enum Sound in audio/sounds.h.
SOUNDS = [
    ("click", layers(0.07, (0, 1, tone(0.06, 1250, 820, 0.2) * fade(0.06, 0.012)), (0, 0.3, click())), 0.42, 0),
    ("confirm", chord((659, 988), 0.22, 0.07, 0.07), 0.50, 0),
    ("error", chord((330, 262), 0.20, 0.10, 0.07, 0.8), 0.45, 0),
    ("coin", chord((1319, 1976), 0.42, 0.07, 0.13, 0.25), 0.50, 0),
    ("match found", chord((523, 659, 784, 1047), 0.55, 0.10, 0.18), 0.60, 0),
    ("step grass", step(700, 4200, 0.035, 0.35), 0.42, 0),
    ("step hard", layers(0.13, (0, 1, click(0.09, 250, 2600, 0.014)), (0, 0.9, tone(0.07, 170, 85) * fade(0.07, 0.016)),
                         (0.05, 0.35, click(0.06, 900, 4000, 0.010))), 0.48, 0),
    ("step water", splash(), 0.55, 0),
    ("jump", band(noise(0.20), 350, 2600) * fade(0.20, 0.05, 0.04), 0.34, 0),
    ("land", layers(0.28, (0, 1, tone(0.16, 120, 50) * fade(0.16, 0.045)), (0, 0.7, band(noise(0.2), 250, 2400) * fade(0.2, 0.035))), 0.62, 0),
    ("parachute", parachute(), 0.85, 0),
    ("rifle", shot(0.016, 0.050, 0.10, 210), 0.92, 0),
    ("pistol", shot(0.011, 0.034, 0.07, 290), 0.80, 0),
    ("punch", layers(0.24, (0, 0.8, band(noise(0.16), 500, 3000) * fade(0.16, 0.035, 0.03)),
                     (0.05, 0.9, tone(0.12, 190, 75) * fade(0.12, 0.03))), 0.55, 0),
    ("empty", layers(0.10, (0, 1, click(0.05, 1800, 8000)), (0.03, 0.4, metal(0.06, (2300, 3400), 0.012))), 0.45, 0),
    ("reload out", reload_out(), 0.55, 0),
    ("reload in", reload_in(), 0.62, 0),
    ("switch", layers(0.20, (0, 0.5, band(noise(0.12), 500, 3200) * fade(0.12, 0.03, 0.02)),
                      (0.09, 0.9, click(0.05, 1200, 6000, 0.008)), (0.09, 0.3, metal(0.09, (1500, 2300), 0.02))), 0.45, 0),
    ("hit wall", layers(0.22, (0, 1, band(noise(0.16), 600, 5200) * fade(0.16, 0.020)),
                        (0.02, 0.4, band(noise(0.18), 1500, 6500) * fade(0.18, 0.05, 0.01))), 0.55, 0),
    ("hit target", layers(0.14, (0, 1, tone(0.08, 720, 430, 0.5) * fade(0.08, 0.018)),
                          (0, 0.7, click(0.06, 700, 5000, 0.009))), 0.60, 0),
    ("headshot", layers(0.40, (0, 0.8, click(0.06, 900, 6000, 0.009)), (0, 0.8, metal(0.36, (1568, 2349, 3520), 0.09))), 0.62, 0),
    ("target down", target_down(), 0.70, 0),
    ("throw", band(noise(0.26), 450, 2800) * fade(0.26, 0.06, 0.07), 0.45, 0),
    ("bounce", layers(0.18, (0, 0.8, metal(0.15, (880, 1430, 2210), 0.03)), (0, 0.7, click(0.06, 400, 3000, 0.012))), 0.50, 0),
    ("explosion", explosion(), 1.00, 0),
    ("pickup", layers(0.24, (0, 0.5, band(noise(0.10), 700, 4000) * fade(0.10, 0.03, 0.01)),
                      (0.05, 0.7, tone(0.09, 620, 700, 0.3) * fade(0.09, 0.03, 0.003)),
                      (0.11, 0.8, tone(0.12, 930, 990, 0.3) * fade(0.12, 0.035, 0.003))), 0.48, 0),
    ("heal", chord((523, 784, 1047), 0.45, 0.09, 0.15, 0.15), 0.50, 0),
    ("hurt", layers(0.26, (0, 1, tone(0.2, 165, 80, 0.8) * fade(0.2, 0.05)), (0, 0.6, band(noise(0.16), 200, 1500) * fade(0.16, 0.035))), 0.65, 0),
    ("wind", wind(150, 1300, 2), 0.55, 1),
    ("plane", engines(), 0.60, 1),
    ("breeze", wind(260, 1900, 1), 0.16, 1),
]


def main():
    head = bytearray(b"TSND") + struct.pack("<II", RATE, len(SOUNDS))
    body = bytearray()
    for name, sound, loudness, repeats in SOUNDS:
        if not repeats:
            # A short end without a click.
            n = min(len(sound), int(0.012 * RATE))
            sound = sound.copy()
            sound[-n:] *= np.linspace(1, 0, n)
        sound = sound - np.mean(sound)
        samples = np.round(sound / np.max(np.abs(sound)) * loudness * 32000).astype("<i2")
        head += struct.pack("<II", len(samples), repeats)
        body += samples.tobytes()
        if len(sys.argv) > 1:
            with wave.open(f"{sys.argv[1]}/{name}.wav", "wb") as file:
                file.setparams((1, 2, RATE, 0, "NONE", ""))
                file.writeframes(samples.tobytes())
    OUT.write_bytes(head + body)
    print(f"{OUT.name}: {len(SOUNDS)} sounds, {len(body) / 2 / RATE:.1f} seconds, {len(head) + len(body)} bytes")


if __name__ == "__main__":
    main()
