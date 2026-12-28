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


def car_engine():
    """Even firing of four cylinders. The game changes the pitch with the speed."""
    length = 2.0
    t = seconds(length)
    base = 40  # whole waves fit into the length, so it repeats without a gap
    hum = sum(np.sin(2 * np.pi * base * k * t + k * k * 0.7) * v
              for k, v in ((1, 0.55), (2, 1.0), (3, 0.42), (4, 0.70), (6, 0.36), (8, 0.24), (12, 0.12), (16, 0.07)))
    pulse = 0.72 + 0.28 * np.sin(2 * np.pi * base * 2 * t) ** 3
    hiss = band(noise(length), 300, 2600, 0.8)
    n = int(0.1 * RATE)
    hiss[:n] = hiss[:n] * np.linspace(0, 1, n)
    hiss[-n:] = hiss[-n:] * np.linspace(1, 0, n)
    return np.tanh(hum * pulse * 0.8) + 0.10 * hiss / np.max(np.abs(hiss)) * pulse


def horn():
    length = 0.55
    t = seconds(length)
    out = sum(np.sign(np.sin(2 * np.pi * f * t)) * 0.4 + np.sin(2 * np.pi * f * t) for f in (392, 494))
    return band(out, 250, 3200) * np.minimum(1, t / 0.015) * np.minimum(1, (length - t) / 0.05)


def crash():
    return layers(0.75, (0, 1.2, band(noise(0.3), 90, 1100) * fade(0.3, 0.06)),
                  (0, 0.9, tone(0.3, 120, 45) * fade(0.3, 0.07)),
                  (0.01, 0.6, metal(0.6, (310, 523, 870, 1410, 2120), 0.12)),
                  (0.05, 0.4, band(noise(0.6), 1800, 8000) * fade(0.6, 0.12, 0.02)))


def music():
    """Original tune for the home screen: 16 bars that go round and round."""
    beat = 60 / 104
    bars = 16
    total = int(round(bars * 4 * beat * RATE))
    out = np.zeros(total)

    def put(at_beat, sound, volume):
        """What rings over the end goes on at the start, so there is no gap."""
        i = int(round(at_beat * beat * RATE)) % total
        places = (i + np.arange(len(sound))) % total
        np.add.at(out, places, sound * volume)

    def pitch(note):
        return 440 * 2 ** ((note - 69) / 12)

    def pluck(note, length=1.5):
        t = seconds(length)
        f = pitch(note)
        body = sum(np.sin(2 * np.pi * f * k * (1 + 0.0004 * k * k) * t) * np.exp(-t * (2.4 + 1.9 * k)) / k ** 1.15
                   for k in range(1, 9) if f * k < 10000)
        return body * np.minimum(1, t / 0.002)

    def flute(note, beats):
        length = beats * beat + 0.25
        t = seconds(length)
        f = pitch(note)
        shake = 1 + 0.0045 * np.sin(2 * np.pi * 5.2 * t) * np.minimum(1, t / 0.35)
        phase = 2 * np.pi * np.cumsum(f * shake) / RATE
        shape = np.minimum(1, t / 0.045) * np.clip((length - t) / 0.24, 0, 1)
        air = band(noise(length), 1500, 5000)
        return (np.sin(phase) + 0.42 * np.sin(2 * phase) + 0.24 * np.sin(3 * phase) + 0.10 * np.sin(4 * phase) + 0.05 * air) * shape

    def pad(note, beats):
        length = beats * beat + 0.8
        t = seconds(length)
        f = pitch(note)
        shape = np.minimum(1, t / 0.5) * np.clip((length - t) / 0.8, 0, 1)
        return sum(np.sin(2 * np.pi * f * (1 + d) * t + d * 900) + 0.35 * np.sin(4 * np.pi * f * (1 + d) * t)
                   for d in (-0.0025, 0.0, 0.0028)) * shape

    def bass(note, beats):
        length = beats * beat
        t = seconds(length)
        f = pitch(note)
        return (np.sin(2 * np.pi * f * t) + 0.45 * np.sin(4 * np.pi * f * t) + 0.15 * np.sin(6 * np.pi * f * t)) * \
            np.minimum(1, t / 0.008) * np.exp(-t * 1.5) * np.clip((length - t) / 0.05, 0, 1)

    drum = layers(0.5, (0, 1, tone(0.45, 105, 44) * fade(0.45, 0.13, 0.002)), (0, 0.25, band(noise(0.05), 300, 2500) * fade(0.05, 0.01)))
    rim = layers(0.16, (0, 0.8, band(noise(0.16), 900, 5500) * fade(0.16, 0.035)), (0, 0.5, tone(0.06, 420, 300) * fade(0.06, 0.015)))
    shaker = band(noise(0.07), 5000, 11000) * fade(0.07, 0.016, 0.006)

    # Lowest note first. C major and A minor side by side.
    f, g, em, am, c, dm = (41, 57, 60, 65, 69), (43, 59, 62, 67, 71), (40, 55, 59, 64, 67), (45, 57, 60, 64, 69), (36, 55, 60, 64, 67), (38, 57, 62, 65, 69)
    chords = [am, f, c, g, am, f, dm, em, f, g, am, c, f, g, c, em]
    for bar, chord in enumerate(chords):
        at = bar * 4
        for note in chord[1:4]:
            put(at, pad(note, 4), 0.050)
        put(at, bass(chord[0], 1.5), 0.24)
        put(at + 1.5, bass(chord[0] + 12, 0.5), 0.14)
        put(at + 2, bass(chord[0], 1.0), 0.20)
        put(at + 3, bass(chord[0] + 7, 1.0), 0.15)
        order = (1, 3, 4, 2, 3, 4, 2, 3) if bar % 2 == 0 else (4, 3, 2, 4, 3, 1, 2, 3)
        for i, k in enumerate(order):
            put(at + i * 0.5, pluck(chord[k] + 12), 0.26 if i % 4 == 0 else 0.18)
        put(at, drum, 0.40)
        put(at + 2.5, drum, 0.26)
        put(at + 1, rim, 0.32)
        put(at + 3, rim, 0.38)
        for i in range(8):
            put(at + i * 0.5, shaker, 0.30 if i % 2 else 0.16)
    # Tune: (beats, note), 0 is silence.
    tune = [(1.5, 76), (0.5, 79), (2, 81), (1, 79), (1, 76), (2, 72),
            (1.5, 79), (0.5, 76), (1, 74), (1, 72), (3, 74), (1, 0),
            (1.5, 76), (0.5, 79), (2, 84), (1, 81), (1, 79), (2, 81),
            (1, 77), (1, 76), (1, 74), (1, 72), (3, 71), (1, 0),
            (1, 72), (1, 77), (1, 81), (1, 84), (1.5, 83), (0.5, 81), (2, 79),
            (1, 81), (0.5, 79), (0.5, 76), (2, 72), (1.5, 79), (0.5, 81), (2, 84),
            (1, 81), (1, 79), (1, 77), (1, 81), (1, 79), (1, 77), (1, 74), (1, 79),
            (2.5, 76), (0.5, 74), (1, 72), (3, 71), (1, 0)]
    at = 0
    for beats, note in tune:
        if note:
            put(at, flute(note, beats), 0.185)
            put(at + 0.75, flute(note, beats * 0.6), 0.022)  # a quiet answer
        at += beats
    assert at == bars * 4
    # A small room around everything.
    dull = np.fft.irfft(np.fft.rfft(out) / (1 + (np.fft.rfftfreq(total, 1 / RATE) / 2600) ** 2), total)
    for gap, volume in ((0.047, 0.16), (0.083, 0.13), (0.139, 0.10), (0.211, 0.07), (0.307, 0.05)):
        out += np.roll(dull, int(gap * RATE)) * volume
    return np.tanh(out / np.max(np.abs(out)) * 1.5)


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
    ("horn", horn(), 0.55, 0),
    ("crash", crash(), 0.85, 0),
    ("slide", band(noise(0.60), 380, 3000) * fade(0.60, 0.20, 0.03), 0.42, 0),
    ("engine", car_engine(), 0.50, 1),
    ("music", music(), 0.60, 1),
    ("smg", shot(0.010, 0.030, 0.05, 260)[:int(0.55 * RATE)], 0.72, 0),
    ("shotgun", echo(press(layers(0.6, (0, 1.2, band(noise(0.16), 500, 7000) * fade(0.16, 0.028)), (0, 1.5, band(noise(0.45), 90, 1100) * fade(0.45, 0.085)),
                                  (0, 1.4, tone(0.3, 150, 42) * fade(0.3, 0.09)), (0.42, 0.10, click(0.06, 700, 4500, 0.012))), 3.4), 0.5), 0.98, 0),
    ("sniper", echo(press(shot(0.022, 0.075, 0.20, 180), 2.2), 0.9, ((0.09, 0.42), (0.19, 0.32), (0.33, 0.22), (0.52, 0.14), (0.74, 0.08))), 1.00, 0),
    ("heavy", shot(0.020, 0.080, 0.14, 130), 0.98, 0),
    ("energy", layers(0.22, (0, 1.0, tone(0.16, 1900, 420, 0.5) * fade(0.16, 0.035)), (0, 0.5, band(noise(0.14), 2500, 9500) * fade(0.14, 0.022)),
                      (0, 0.5, tone(0.12, 330, 160, 0.6) * fade(0.12, 0.03))), 0.62, 0),
    ("plasma", layers(0.40, (0, 1.0, tone(0.34, 760, 130, 0.35) * fade(0.34, 0.075, 0.004)), (0, 0.4, band(noise(0.3), 400, 3200) * fade(0.3, 0.05)),
                      (0.02, 0.5, tone(0.30, 1150, 210) * fade(0.30, 0.05))), 0.72, 0),
    ("bow", layers(0.34, (0, 0.8, tone(0.22, 210, 150, 0.8) * fade(0.22, 0.045)), (0, 0.9, click(0.05, 900, 5200, 0.008)),
                   (0.03, 0.55, band(noise(0.26), 900, 5200) * fade(0.26, 0.06, 0.03))), 0.55, 0),
    ("launcher", layers(0.75, (0, 1.2, tone(0.30, 170, 60) * fade(0.30, 0.07)), (0, 0.8, band(noise(0.2), 200, 2600) * fade(0.2, 0.035)),
                        (0.05, 0.6, band(noise(0.68), 350, 2600) * fade(0.68, 0.20, 0.06))), 0.90, 0),
    ("swing", band(noise(0.28), 600, 4200) * fade(0.28, 0.055, 0.08), 0.50, 0),
    ("firework", echo(layers(1.2, (0, 1.4, tone(0.35, 110, 40) * fade(0.35, 0.08)), (0, 1.0, band(noise(0.4), 300, 5000) * fade(0.4, 0.06)),
                             *[(0.12 + 0.045 * i, 0.22, click(0.05, 2500, 9500, 0.006)) for i in range(18)]), 0.3), 0.90, 0),
    ("star fall", layers(3.2, (0, 0.55, band(noise(3.2), 350, 2800) * np.linspace(0, 1, int(3.2 * RATE)) ** 1.6),
                         (0, 0.32, tone(3.2, 1500, 300, 0.2) * np.linspace(0.15, 1, int(3.2 * RATE)) ** 1.4),
                         *[(0.2 + 0.24 * i, 0.10, tone(0.4, n, shape=0.2) * fade(0.4, 0.10)) for i, n in enumerate((1568, 1976, 2349, 2637, 1976, 2349, 2794, 3136, 2637, 2349, 1976))]), 0.62, 0),
    ("star land", echo(press(layers(1.5, (0, 1.6, tone(0.9, 90, 26) * fade(0.9, 0.22)), (0, 1.0, band(noise(1.2), 60, 1500) * fade(1.2, 0.18)),
                                    *[(0.10 + 0.07 * i, 0.20, tone(0.7, n, shape=0.2) * fade(0.7, 0.20)) for i, n in enumerate((1047, 1319, 1568, 2093, 2637))]), 2.0), 0.4), 1.00, 0),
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
