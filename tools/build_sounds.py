#!/usr/bin/env python3
"""Builds content/sounds.bin. Every sound is calculated here, nothing is recorded.

Run it only after changing a sound:  python3 tools/build_sounds.py
Needs: pip install numpy
Add a folder name to also get .wav files for listening.
"""
import struct
import sys
import wave
from pathlib import Path

import numpy as np

OUT = Path(__file__).parent.parent / "content/sounds.bin"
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
    keep = 1 / (1 + np.exp(np.clip(-4 * octaves_low, -60, 60))) / (1 + np.exp(np.clip(-4 * octaves_high, -60, 60)))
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


def blast(length, milliseconds, ring=0.35):
    """The pressure wave of an explosion: up at once, down below normal, and back."""
    t = seconds(length)
    k = milliseconds / 1000
    wave = (1 - t / k) * np.exp(-1.1 * t / k)
    return wave + ring * np.sin(2 * np.pi * t / (k * 3.1)) * np.exp(-t / (k * 2.6))


def outdoors(length, near, far, seed):
    """What a loud bang leaves in a wide place: the ground, trees and houses answer at once, hills later.
    High tones die first. near and far are the fall times of high and low tones."""
    own = np.random.default_rng(seed)
    n = int(length * RATE)
    t = np.arange(n) / RATE
    out = np.zeros(n)
    for low, high, part in ((90, 220, 0.0), (220, 700, 0.3), (700, 2200, 0.65), (2200, 9000, 1.0)):
        fall = far * (near / far) ** part
        dust = band(own.normal(0, 1, n) * (0.35 + 0.65 * (own.random(n) < 0.02) * 4), low, high)
        out += dust / np.std(dust) * (0.55, 1.0, 0.9, 0.5)[(low > 200) + (low > 600) + (low > 2000)] * np.exp(-t / fall) * (1 - 0.45 * part)
    # It needs a moment until the answers come from everywhere.
    out *= np.minimum(1, 0.25 + t / 0.05)
    for gap, volume in ((0.006, 5.0), (0.011, 3.0), (0.019, 2.4)):
        out[int(gap * RATE)] += volume
    return out / np.sqrt(np.sum(out ** 2))


def convolve(sound, room):
    n = len(sound) + len(room) - 1
    size = 1 << (n - 1).bit_length()
    return np.fft.irfft(np.fft.rfft(sound, size) * np.fft.rfft(room, size), size)[:n]


def speaker(sound, least=0.5):
    """Small speakers cannot play the deepest tones, so they must not use up the loudness."""
    f = np.fft.rfftfreq(len(sound), 1 / RATE)
    return np.fft.irfft(np.fft.rfft(sound) * (least + (1 - least) * f ** 2 / (f ** 2 + 170 ** 2)), len(sound))


def hiss(length, low, high):
    """Noise between two pitches, as loud as every other part."""
    sound = band(noise(length), low, high)
    return sound / np.max(np.abs(sound))


def shot(crack, body, deep, wave, room, tail, seed, clack=0.045):
    """crack, body, deep: how strong the high, middle and low part is. wave: length of the pressure wave in ms."""
    dry = layers(0.26,
                 (0, 1.0 * crack, hiss(0.09, 1800, 10500) * fade(0.09, 0.0085, 0.0003)),
                 (0, 1.5 * body, hiss(0.20, 420, 2800) * fade(0.20, 0.017 + 0.004 * wave, 0.0005)),
                 (0.002, 0.55 * body, hiss(0.24, 220, 900) * fade(0.24, 0.045, 0.002)),
                 (0, 0.7 * body, blast(0.10, wave * 0.6)),
                 (0, 0.55 * deep, tone(0.22, 185, 62) * fade(0.22, 0.018 + 0.006 * wave, 0.0008)),
                 (0.004, 0.40 * deep, hiss(0.24, 90, 380) * fade(0.24, 0.040, 0.002)))
    dry = press(dry, 2.6)
    wet = convolve(dry, outdoors(room, 0.05 + room * 0.05, room * 0.24, seed))
    wet = wet / np.max(np.abs(wet))
    out = layers(room, (0, 1.0, dry), (0, tail, wet))
    if clack:
        # The breech moves back and forward.
        out += layers(room, (clack, 0.050, metal(0.05, (2350, 3710, 5230), 0.010)), (clack, 0.10, click(0.03, 1800, 8500, 0.004)),
                      (clack + 0.034, 0.075, click(0.03, 1200, 7000, 0.005)))
    return speaker(press(out, 1.5))


def metal(length, pitches, fall):
    return sum(tone(length, p) * fade(length, fall * (1 - 0.12 * i)) for i, p in enumerate(pitches))


def click(length=0.05, low=1500, high=8000, fall=0.006):
    return band(noise(length), low, high) * fade(length, fall)


def grains(length, count, low, high, small, seed, shape=None):
    """Many tiny broken noises: grass, sand, stones, glass."""
    own = np.random.default_rng(seed)
    out = np.zeros(int(length * RATE))
    for _ in range(count):
        at = (shape(own) if shape else own.random()) * (length - 0.03)
        size = small * own.uniform(0.5, 1.8)
        piece = band(own.normal(0, 1, int(0.03 * RATE)), low * own.uniform(0.7, 1.4), high * own.uniform(0.6, 1.0)) * fade(0.03, size, 0.0006)
        i = int(at * RATE)
        out[i:i + len(piece)] += piece * own.uniform(0.2, 1.0) ** 1.5
    return out / np.max(np.abs(out))


def step_grass():
    """The heel sinks in, then the blades are pressed down and spring back."""
    length = 0.24
    t = seconds(length)
    press_down = np.exp(-((t - 0.035) / 0.022) ** 2) + 0.55 * np.exp(-((t - 0.105) / 0.034) ** 2)
    blades = grains(length, 80, 1500, 7500, 0.003, 21) * press_down
    leaves = band(noise(length), 900, 5200) * press_down
    return layers(length, (0, 1.0, blades), (0, 0.45, leaves / np.max(np.abs(leaves))),
                  (0.012, 0.55, tone(0.12, 105, 58) * fade(0.12, 0.024, 0.004)), (0.012, 0.35, band(noise(0.1), 90, 420) * fade(0.1, 0.022, 0.004)))


def step_hard():
    """A boot on wood and tiles: heel, then the ball of the foot, with a little sand."""
    heel = layers(0.16, (0, 1.0, tone(0.10, 165, 92) * fade(0.10, 0.020, 0.001)), (0, 0.75, band(noise(0.08), 260, 1900) * fade(0.08, 0.009, 0.0008)),
                  (0, 0.25, click(0.04, 2200, 7000, 0.004)))
    return layers(0.26, (0, 1.0, heel), (0.072, 0.42, heel), (0.03, 0.16, grains(0.2, 26, 2500, 9000, 0.002, 22)),
                  (0.012, 0.16, band(noise(0.22), 180, 900) * fade(0.22, 0.06, 0.01)))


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


def sky_ship():
    """Wind in large sails, wood that creaks, and small bells far away."""
    length = 7.0
    t = seconds(length)
    own = np.random.default_rng(77)
    air = band(noise(length), 160, 1500, 0.8)
    out = air / np.max(np.abs(air)) * (0.52 + 0.30 * np.sin(2 * np.pi * t / 3.25) ** 2)
    for i in range(9):
        # Cloth beats.
        at = int((0.3 + 0.72 * i + own.uniform(0, 0.25)) * RATE)
        flap = band(noise(0.22), 180, 1700) * fade(0.22, 0.045, 0.02)
        n = min(len(flap), len(out) - at)
        out[at:at + n] += flap[:n] / np.max(np.abs(flap)) * own.uniform(0.14, 0.30)
    for i in range(4):
        # A plank: many small slips, one after the other.
        at, high = int((0.9 + 1.6 * i) * RATE), own.uniform(230, 340)
        c = seconds(0.55)
        slip = np.sign(np.sin(2 * np.pi * np.cumsum(38 + 34 * c / 0.55) / RATE)) * 0.5
        wood = band(slip, high, high * 4) * np.sin(np.pi * c / 0.55) ** 2
        n = min(len(wood), len(out) - at)
        out[at:at + n] += wood[:n] / np.max(np.abs(wood)) * 0.16
    for i, f in enumerate((1568, 2093, 1760, 2349, 1568, 2637)):
        at = int((0.5 + 1.0 * i) * RATE)
        bell = sum(np.sin(2 * np.pi * f * k * seconds(1.3)) * v for k, v in ((1, 1.0), (2.01, 0.4), (3.02, 0.18))) * fade(1.3, 0.34, 0.004)
        n = min(len(bell), len(out) - at)
        out[at:at + n] += bell[:n] * 0.045
    return loop(out, 0.6)


def shimmer(length, notes, gap, ring, volume):
    return [(gap * i, volume, sum(np.sin(2 * np.pi * f * k * seconds(ring * 4)) * v for k, v in ((1, 1.0), (2.0, 0.35), (3.01, 0.15))) * fade(ring * 4, ring, 0.004)) for i, f in enumerate(notes)]


def flying_sword():
    """A blade comes through the air, rings, and hums."""
    t = seconds(1.5)
    come = band(noise(0.45), 700, 5200) * np.sin(np.pi * np.minimum(1, seconds(0.45) / 0.45)) ** 2
    ring = sum(np.sin(2 * np.pi * f * t + i) * v for i, (f, v) in enumerate(((1245, 1.0), (1868, 0.6), (2794, 0.45), (3951, 0.28)))) * fade(1.5, 0.32, 0.004)
    hum = np.sin(2 * np.pi * 311 * t + 1.5 * np.sin(2 * np.pi * 6 * t)) * fade(1.5, 0.40, 0.05)
    return echo(layers(1.9, (0, 0.9, come), (0.28, 0.30, ring), (0.30, 0.22, hum)), 0.3)


def teleport():
    """Light opens, everything is drawn up into it, a bell and it is gone."""
    length = 1.75
    t = seconds(1.25)
    rise = band(noise(1.25), 500, 6500) * (t / 1.25) ** 2.4
    up = np.sin(2 * np.pi * np.cumsum(260 * 2 ** (2.4 * (t / 1.25) ** 1.6)) / RATE) * (t / 1.25) ** 1.5
    return echo(layers(length, (0, 0.55, rise), (0, 0.34, up), (0, 0.55, tone(0.35, 130, 60) * fade(0.35, 0.08)),
                       (1.16, 0.9, band(noise(0.35), 300, 5000) * fade(0.35, 0.06, 0.001)),
                       *shimmer(length, (1047, 1319, 1568, 1976, 2093, 2637), 0.13, 0.11, 0.13)), 0.5)


def box_land():
    """Heavy wood on the ground, metal on it, and a small bell."""
    return echo(layers(0.95, (0, 1.2, tone(0.24, 165, 70) * fade(0.24, 0.05)), (0, 0.8, band(noise(0.16), 280, 2600) * fade(0.16, 0.028)),
                       (0.11, 0.35, tone(0.14, 190, 90) * fade(0.14, 0.03)), (0.02, 0.22, metal(0.4, (980, 1610, 2480), 0.06)),
                       *shimmer(0.9, (1568, 2349), 0.10, 0.12, 0.16)), 0.25)


def explosion():
    """A hard front, a deep push in the stomach, tearing air, and the hills that answer."""
    dry = layers(0.9,
                 (0, 0.9, blast(0.12, 7.0)),
                 (0, 0.8, hiss(0.10, 1500, 11000) * fade(0.10, 0.014, 0.0004)),
                 (0, 1.5, hiss(0.6, 260, 2400) * fade(0.6, 0.075, 0.001)),
                 (0.004, 1.0, hiss(0.8, 140, 800) * fade(0.8, 0.15, 0.004)),
                 (0, 0.75, tone(0.85, 92, 30) * fade(0.85, 0.16, 0.002)),
                 (0.01, 0.6, hiss(0.8, 45, 260) * fade(0.8, 0.16, 0.006)))
    dry = press(dry, 2.6)
    wet = convolve(dry, outdoors(2.2, 0.16, 0.60, 5))
    t = seconds(2.3)
    crackle = band(noise(2.3), 350, 2600) * (0.3 + 0.7 * np.abs(hiss(2.3, 5, 28))) * np.exp(-t / 0.42) * np.minimum(1, t / 0.06)
    return speaker(press(layers(2.3, (0, 1.0, dry), (0, 0.62, wet / np.max(np.abs(wet))), (0.02, 0.32, crackle / np.max(np.abs(crackle)))), 1.6), 0.6)


def far_away(sound, high, gaps, length):
    """The same bang behind the hills: dull, late and with rolling answers."""
    dull = band(sound, 230, high, 0.8)
    dull = dull * np.minimum(1, seconds(len(dull) / RATE + 0.01)[:len(dull)] / 0.006)
    out = np.zeros(int(length * RATE))
    for gap, volume in gaps:
        i = int(gap * RATE)
        n = min(len(dull), len(out) - i)
        out[i:i + n] += dull[:n] * volume
    wet = convolve(out, outdoors(1.2, 0.10, 0.42, 9))[:len(out)]
    t = seconds(length)
    return (out / np.max(np.abs(out)) + 1.1 * wet / np.max(np.abs(wet))) * np.exp(-t / (length * 0.36)) * np.minimum(1, t / 0.004)


def glass():
    """A crack, the pane bursts, then the pieces ring on the floor."""
    length = 1.35
    own = np.random.default_rng(31)
    out = layers(length, (0, 1.0, click(0.05, 2000, 11000, 0.005)), (0, 0.8, band(noise(0.18), 2600, 11500) * fade(0.18, 0.035, 0.001)),
                 (0, 0.4, tone(0.08, 420, 260) * fade(0.08, 0.014)))
    for i in range(95):
        # Most pieces at the beginning, some later on the floor.
        at = own.exponential(0.09) if i < 55 else 0.28 + own.exponential(0.20)
        if at > length - 0.25:
            continue
        pitch = own.uniform(2300, 8200)
        fall = own.uniform(0.012, 0.055) * (4200 / pitch) ** 0.5
        ring = sum(tone(0.24, min(pitch * k, 11500)) * v for k, v in ((1, 1), (1.47, 0.6), (2.09, 0.35))) * fade(0.24, fall, 0.0005)
        out += layers(length, (at, own.uniform(0.05, 0.26) * (1.0 if i < 55 else 0.75), ring))
    return out


def whiz():
    """A bullet close to the ear: the snap of the air, then the hiss runs away."""
    length = 0.42
    t = seconds(length)
    out = np.zeros(len(t))
    hiss = noise(length)
    # The pitch of the hiss falls while it flies past.
    for k in range(12):
        middle = 0.012 + 0.024 * k
        pitch = 5200 * 0.80 ** k + 500
        out += band(hiss, pitch * 0.75, pitch * 1.3, 0.25) * np.exp(-((t - middle) / 0.018) ** 2) * 0.86 ** k
    return layers(length, (0, 1.3, band(blast(0.02, 0.5), 1500, 11500)), (0.0012, 0.8, click(0.03, 3000, 11500, 0.002)), (0, 0.8, out / np.max(np.abs(out))))


def bullet_hit():
    """Into the vest: a dull heavy hit and cloth."""
    return press(layers(0.26, (0, 0.8, tone(0.16, 210, 80) * fade(0.16, 0.024, 0.0008)), (0, 1.2, hiss(0.12, 350, 1900) * fade(0.12, 0.016, 0.0006)),
                        (0, 0.5, click(0.04, 1800, 7000, 0.004)), (0.02, 0.30, hiss(0.2, 900, 4000) * fade(0.2, 0.045, 0.01))), 2.0)


def debris():
    """Earth and stones that come down after an explosion."""
    fall = grains(1.8, 130, 300, 4200, 0.005, 41, lambda own: min(0.98, 0.10 + abs(own.normal(0, 0.30))))
    own = np.random.default_rng(42)
    stones = [(0.35 + own.random() * 0.9, own.uniform(0.2, 0.6), tone(0.09, own.uniform(150, 320), own.uniform(80, 140)) * fade(0.09, 0.014)) for _ in range(12)]
    return layers(1.8, (0, 1.0, fall), *stones)


def forest():
    """A warm island: insects that swell and fade, a few birds, leaves. Quiet, and it repeats after 14 seconds."""
    length = 14.5
    t = seconds(length)
    own = np.random.default_rng(51)
    out = 0.16 * band(own.normal(0, 1, len(t)), 500, 4200, 0.8) * (0.7 + 0.3 * np.sin(2 * np.pi * t / 7.0))
    # Insects: a high noise that trembles.
    for pitch, speed, volume, phase in ((4300, 41, 0.085, 0.0), (5400, 57, 0.055, 2.0), (6700, 23, 0.035, 4.0)):
        swell = (0.5 + 0.5 * np.sin(2 * np.pi * t / 14.0 * 2 + phase)) ** 1.6
        out += volume * band(own.normal(0, 1, len(t)), pitch * 0.94, pitch * 1.06, 0.06) / 0.25 * swell * (0.5 + 0.5 * np.sin(2 * np.pi * speed * t)) ** 2
    crickets = np.zeros(len(t))
    for k in range(17):
        for pulse in range(3):
            crickets += layers(length, (0.4 + 0.78 * k + 0.036 * pulse, 1, tone(0.03, 4850) * np.hanning(int(0.03 * RATE))))
    out += 0.045 * crickets

    def call(at, volume, *notes):
        """notes: (length, start, end) of one bird, in hertz."""
        sound = np.zeros(int(2.0 * RATE))
        i = 0
        for long, start, end in notes:
            piece = tone(long, start, end, 0.10) * np.sin(np.linspace(0, np.pi, int(long * RATE))) ** 0.8
            sound[i:i + len(piece)] += piece
            i += len(piece) + int(0.035 * RATE)
        far = convolve(sound, outdoors(0.7, 0.10, 0.12, 52))
        return layers(length, (at, volume, sound), (at, volume * 0.8, far / np.max(np.abs(far))))

    out += call(1.2, 0.16, (0.12, 2300, 2900), (0.10, 2900, 2500), (0.22, 2500, 3300))
    out += call(3.9, 0.10, *[(0.06, 3600, 3100)] * 6)
    out += call(6.1, 0.13, (0.30, 1150, 1500), (0.42, 1650, 1250))
    out += call(7.6, 0.10, (0.30, 1150, 1500), (0.42, 1650, 1250))
    out += call(9.4, 0.15, (0.09, 2700, 3400), (0.09, 2700, 3400), (0.26, 3500, 2400))
    out += call(11.6, 0.09, *[(0.05, 4100, 3700)] * 8)
    return loop(out)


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


def door_open():
    """A handle, then old hinges: a tone that sticks and slips."""
    length = 0.75
    t = seconds(length)
    pitch = 210 + 130 * np.sin(np.pi * np.minimum(1, t / 0.55)) + 25 * np.sin(2 * np.pi * 7 * t)
    phase = np.cumsum(pitch) / RATE
    creak = ((phase % 1) ** 6) * 2 - 0.3
    creak = band(creak, 350, 3600) * np.sin(np.pi * np.clip((t - 0.08) / 0.52, 0, 1)) ** 0.7
    return layers(length, (0, 0.8, click(0.05, 900, 5200, 0.006)), (0.04, 0.5, metal(0.07, (1700, 2600), 0.012)),
                  (0, 0.42, creak / np.max(np.abs(creak))), (0.60, 0.5, tone(0.10, 130, 80) * fade(0.10, 0.025)))


def door_close():
    return layers(0.55, (0, 0.18, band(noise(0.22), 300, 1800) * fade(0.22, 0.09, 0.08)), (0.18, 1.2, tone(0.18, 125, 62) * fade(0.18, 0.040, 0.001)),
                  (0.18, 0.9, hiss(0.12, 250, 1700) * fade(0.12, 0.016)), (0.215, 0.5, click(0.05, 1300, 6500, 0.006)), (0.215, 0.25, metal(0.09, (1500, 2350), 0.018)))


def door_break():
    """Boards that crack one after another."""
    own = np.random.default_rng(71)
    out = layers(1.1, (0, 1.3, tone(0.25, 140, 55) * fade(0.25, 0.05, 0.001)), (0, 1.2, hiss(0.25, 280, 3200) * fade(0.25, 0.035, 0.0005)))
    for i in range(16):
        at = own.exponential(0.10) if i < 11 else 0.30 + own.random() * 0.45
        crack = layers(0.10, (0, 1.0, hiss(0.06, own.uniform(500, 1100), own.uniform(3000, 7000)) * fade(0.06, own.uniform(0.004, 0.012), 0.0004)),
                       (0, 0.6, tone(0.08, own.uniform(260, 620), own.uniform(150, 260)) * fade(0.08, 0.012)))
        out += layers(1.1, (min(at, 0.95), own.uniform(0.3, 0.9) * (1 if i < 11 else 0.4), crack))
    return press(out, 2.0)


def turtle_walk():
    """Four rounds of the six legs, two times three heavy feet in each, with sand, small stones and the ropes of the saddle."""
    round_ = 2 * np.pi / 12
    n = int(4 * round_ * RATE)
    out = np.zeros(n)
    rng = np.random.default_rng(41)
    def add(at, part, size):
        k = (int(at * RATE) + np.arange(len(part))) % n
        np.add.at(out, k, part * size)
    for beat in range(8):
        for foot in range(3):
            at = beat * round_ / 2 + foot * 0.022 + rng.uniform(0, 0.008)
            deep = rng.uniform(62, 84)
            add(at, tone(0.20, deep, deep * 0.55) * fade(0.20, 0.050, 0.004), 1.0 * rng.uniform(0.8, 1.1))
            add(at, band(noise(0.16), 180, 1300) * fade(0.16, 0.030, 0.003), 0.42)
            add(at + 0.015, band(noise(0.22), 1400, 6500) * fade(0.22, 0.055, 0.02), 0.13)
        if beat % 2 == 0:
            add(beat * round_ / 2 + 0.10, band(noise(0.13), 500, 1500) * fade(0.13, 0.04, 0.03) * (0.6 + 0.4 * np.sin(np.arange(int(0.13 * RATE)) * 0.045)), 0.16)
        add(beat * round_ / 2 + 0.16, tone(0.09, 1900 + 230 * (beat % 3), shape=0.2) * fade(0.09, 0.02), 0.035)
    return out


def boat_engine():
    """One slow cylinder with a long pipe: tuk tuk tuk. Whole strokes fit into the length."""
    length = 2.0
    n = int(length * RATE)
    out = np.zeros(n)
    own = np.random.default_rng(72)
    strokes = 26
    for i in range(strokes):
        at = int(i * n / strokes)
        puff = layers(0.11, (0, 1.0, tone(0.10, 118, 66) * fade(0.10, 0.026, 0.002)), (0, 0.75, hiss(0.07, 220, 1500) * fade(0.07, 0.014, 0.001)),
                      (0.012, 0.22, metal(0.05, (760, 1240, 2050), 0.010)))
        np.add.at(out, (at + np.arange(len(puff))) % n, puff * own.uniform(0.86, 1.0))
    return np.tanh(out * 1.1)


def river():
    """Soft water at the bank with small bubbles."""
    length = 8.5
    t = seconds(length)
    own = np.random.default_rng(73)
    out = band(own.normal(0, 1, len(t)), 260, 1700, 0.8) * (0.75 + 0.25 * np.sin(2 * np.pi * t / 4.0))
    out = out / np.max(np.abs(out)) * 0.5
    for _ in range(150):
        pitch = own.uniform(420, 1500)
        out += layers(length, (own.random() * (length - 0.1), own.uniform(0.03, 0.12), tone(0.05, pitch, pitch * own.uniform(1.2, 1.7)) * fade(0.05, 0.012, 0.004)))
    return loop(out)


def music():
    """Original tune for the home screen in the style of a Khmer pinpeat orchestra: roneat (bamboo and wooden
    bars), kong vong (a circle of gongs), sralai (reed pipe), khloy (flute), chhing (small cymbals), sampho and
    skor thom (drums). Seven nearly equal steps in an octave, five of them carry the melody.
    16 lines of 8 beats that go round and round."""
    beat = 60 / 112
    lines = 16
    total = int(round(lines * 8 * beat * RATE))
    out = np.zeros(total)
    room = np.zeros(total)  # what goes into the hall of the temple

    def put(at_beat, sound, volume, hall=0.35):
        """What rings over the end goes on at the start, so there is no gap."""
        i = int(round(at_beat * beat * RATE)) % total
        places = (i + np.arange(len(sound))) % total
        np.add.at(out, places, sound * volume)
        np.add.at(room, places, sound * volume * hall)

    # Cents of the seven steps. A little closer to each other than on a piano.
    steps = (0, 185, 360, 520, 700, 880, 1045)
    five = (0, 1, 2, 4, 5)

    def pitch(note):
        """note: number of a step in the scale of five, 0 is the ground note in the middle."""
        octave, place = divmod(note, 5)
        return 294.0 * 2 ** (octave + steps[five[place]] / 1200)

    def bars(note, wood):
        """One stroke on a roneat: a short dry tone of bamboo, or a softer one of the big wooden bars."""
        length = 0.55 if wood else 0.40
        t = seconds(length)
        f = pitch(note)
        fall = (0.16 if wood else 0.105) * (440 / f) ** 0.35
        parts = ((1.0, 1.0, 1.0), (2.76, 0.24, 0.50), (3.98, 0.50, 0.34), (9.1, 0.18, 0.14))
        tone_of = sum(np.sin(2 * np.pi * f * k * t) * v * np.exp(-t / (fall * long)) for k, v, long in parts if f * k < 11000)
        stick = band(noise(0.03), 700 if wood else 1500, 3000 if wood else 8000) * fade(0.03, 0.004, 0.0003)
        return layers(length, (0, 1, tone_of * np.minimum(1, t / 0.0008)), (0, 0.35 if wood else 0.5, stick))

    def gong(note, length=1.7):
        """A small bossed gong lying in the circle."""
        t = seconds(length)
        f = pitch(note)
        parts = ((1.0, 1.0, 0.62), (1.004, 0.5, 0.60), (2.02, 0.42, 0.34), (2.74, 0.22, 0.22), (3.51, 0.16, 0.15), (5.2, 0.10, 0.08))
        return sum(np.sin(2 * np.pi * f * k * t) * v * np.exp(-t / fall) for k, v, fall in parts) * np.minimum(1, t / 0.002)

    def reed(notes, breath):
        """The sralai plays a whole line in one breath: (beats, note). It slides into the notes and trembles."""
        long = sum(b for b, _ in notes) * beat
        n = int(long * RATE)
        t = np.arange(n) / RATE
        f = np.zeros(n)
        loud = np.zeros(n)
        i = 0
        for beats_long, note in notes:
            m = min(n - i, int(round(beats_long * beat * RATE)))
            if note is None:
                f[i:i + m] = f[i - 1] if i else pitch(0)
            else:
                f[i:i + m] = pitch(note)
                loud[i:i + m] = 1
            i += m
        f[i:] = f[i - 1]
        soft = np.hanning(int(0.075 * RATE))
        soft /= soft.sum()
        f = np.exp(np.convolve(np.pad(np.log(f), len(soft), "edge"), soft, "same")[len(soft):-len(soft)])
        soft = np.hanning(int(0.05 * RATE))
        soft /= soft.sum()
        loud = np.convolve(loud, soft, "same")
        f = f * (1 + 0.0075 * np.sin(2 * np.pi * 5.6 * t) * (0.4 + 0.6 * np.sin(2 * np.pi * 0.31 * t) ** 2))
        phase = 2 * np.pi * np.cumsum(f) / RATE
        if breath:  # khloy, a bamboo flute
            wave = np.sin(phase) + 0.30 * np.sin(2 * phase) + 0.10 * np.sin(3 * phase) + 0.20 * band(noise(n / RATE + 0.01)[:n], 1200, 5000)
        else:       # sralai: many overtones, a bit nasal
            wave = sum(np.sin(k * phase) * v for k, v in ((1, 0.55), (2, 0.85), (3, 1.0), (4, 0.62), (5, 0.40), (6, 0.24), (7, 0.14)))
            wave = band(wave, 250, 5200)
        return wave * loud * (0.88 + 0.12 * np.sin(2 * np.pi * 5.6 * t + 1))

    def cymbal(closed):
        t = seconds(0.10 if closed else 1.3)
        parts = ((2870, 1.0, 0.26), (2893, 0.8, 0.24), (4710, 0.7, 0.17), (6950, 0.5, 0.10), (9180, 0.3, 0.06))
        out = sum(np.sin(2 * np.pi * f * t) * v * np.exp(-t / (0.018 if closed else fall)) for f, v, fall in parts)
        return out * np.minimum(1, t / 0.0006)

    def drum(kind):
        if kind == "deep":   # skor thom, beaten with a heavy stick
            return layers(0.9, (0, 1.0, tone(0.85, 104, 66) * fade(0.85, 0.20, 0.0015)), (0, 0.45, tone(0.4, 172, 150) * fade(0.4, 0.07)),
                          (0, 0.5, band(noise(0.06), 300, 2600) * fade(0.06, 0.008)))
        if kind == "open":   # sampho, the ringing side
            return layers(0.5, (0, 1.0, tone(0.45, 208, 188) * fade(0.45, 0.10, 0.001)), (0, 0.4, tone(0.3, 330) * fade(0.3, 0.05)),
                          (0, 0.4, band(noise(0.04), 500, 3500) * fade(0.04, 0.006)))
        return layers(0.18, (0, 0.6, tone(0.12, 330, 250) * fade(0.12, 0.018)), (0, 1.0, band(noise(0.09), 700, 4500) * fade(0.09, 0.012)))

    deep, open_side, slap = drum("deep"), drum("open"), drum("slap")
    chhing, chhap = cymbal(False), cymbal(True)

    # The bones of the tune: every two beats one note, and each line comes home on its last one.
    bones = [
        (2, 3, 4, 2), (3, 1, 2, 0), (2, 4, 5, 4), (3, 4, 2, 2),
        (5, 4, 6, 5), (4, 2, 3, 4), (5, 3, 2, 1), (3, 2, 1, 0),
        (5, 6, 7, 5), (6, 5, 4, 5), (7, 6, 5, 4), (5, 4, 3, 2),
        (2, 3, 5, 4), (3, 4, 2, 1), (2, 0, 1, 3), (2, 1, -1, 0),
    ]
    walks = {0: (0, 1, 0, -1), 1: (-1, 0, 2, 1), 2: (-2, -1, 1, 0)}
    before = 0
    beats_at = 0
    for number, line in enumerate(bones):
        full = number not in (0, 1, 8)  # some lines are thinner
        for half, goal in enumerate(line):
            at = beats_at + half * 2
            # The bamboo bars run in eighths towards the goal, both hands an octave apart.
            distance = goal - before
            path = []
            for i in range(8):
                straight = before + distance * (i + 1) / 8
                turn = walks[(number + half) % 3][i % 4] if i < 7 else 0
                path.append(int(round(straight)) + turn)
            for i, note in enumerate(path):
                hurry = 0.012 * np.sin(i * 2.3 + half)  # hands, not a machine
                accent = 1.0 if i % 4 == 3 else 0.72 if i % 2 else 0.58
                when = at - 2 + (i + 1) * 0.25 + hurry
                put(when, bars(note + 5, False), 0.150 * accent)
                put(when + 0.008, bars(note, False), 0.120 * accent)
            # The big wooden bars stay behind and jump.
            for i, note in ((1, path[1]), (3, path[3]), (4, path[3] - 1), (5, path[5]), (7, goal)):
                put(at - 2 + (i + 1) * 0.25 + 0.02, bars(note - 5, True), 0.24 if i == 7 else 0.15)
            # Gongs carry the bones, with an answer in between.
            put(at, gong(goal), 0.135, 0.6)
            put(at - 1, gong(path[3]), 0.075, 0.6)
            if full:
                put(at - 0.5, gong(path[5] - 5, 1.2), 0.050, 0.6)
            before = goal
        # The last stroke of a line trembles.
        if number % 4 == 3:
            for i in range(7):
                put(beats_at + 6 + 0.125 * i + 0.125, bars(line[3] + (5 if i % 2 else 0), False), 0.085 - 0.006 * i)
        for k in range(4):
            put(beats_at + k * 2 - 1, chhing, 0.040, 0.7)
            put(beats_at + k * 2, chhap, 0.085, 0.4)
        put(beats_at + 6, deep, 0.40, 0.5)
        if full:
            put(beats_at + 2, deep, 0.24, 0.5)
            put(beats_at + 5.5, deep, 0.20, 0.5)
            for when, what, volume in ((0, open_side, 0.17), (1, slap, 0.12), (1.5, open_side, 0.12), (3, slap, 0.13), (3.5, slap, 0.08),
                                       (4, open_side, 0.18), (4.5, open_side, 0.11), (5, slap, 0.12), (6.5, slap, 0.09), (7, open_side, 0.15), (7.5, slap, 0.10)):
                put(beats_at + when, what, volume)
        beats_at += 8

    # The voices sing over it, line by line: (beats, note). None is a breath.
    song = {
        2: (True, ((1.5, 4), (0.5, 5), (2, 7), (1, 6), (1, 5), (1.5, 4), (0.5, None))),
        3: (True, ((1, 5), (0.5, 4), (0.5, 3), (2, 4), (1, 3), (0.5, 2), (0.5, 1), (1.5, 2), (0.5, None))),
        4: (False, ((1, 5), (0.5, 4), (0.5, 5), (1.5, 6), (0.5, 7), (1, 6), (0.5, 5), (0.5, 4), (1.5, 5), (0.5, None))),
        5: (False, ((1.5, 4), (0.5, 3), (2, 2), (0.5, 3), (0.5, 4), (1, 3), (1.5, 4), (0.5, None))),
        6: (False, ((1, 5), (1, 6), (1.5, 5), (0.5, 3), (1, 2), (0.5, 3), (0.5, 2), (1.5, 1), (0.5, None))),
        7: (False, ((1, 3), (0.5, 2), (0.5, 1), (1.5, 2), (0.5, 3), (0.5, 2), (0.5, 1), (0.5, 0), (2, 0), (0.5, None))),
        9: (True, ((2, 6), (1, 5), (1, 7), (1, 6), (0.5, 5), (0.5, 4), (1.5, 5), (0.5, None))),
        10: (False, ((1.5, 7), (0.5, 8), (1.5, 6), (0.5, 7), (1, 5), (0.5, 6), (0.5, 5), (1.5, 4), (0.5, None))),
        11: (False, ((1, 5), (0.5, 4), (0.5, 5), (2, 4), (0.5, 3), (0.5, 4), (0.5, 3), (0.5, 2), (1.5, 2), (0.5, None))),
        12: (False, ((1, 2), (1, 4), (1.5, 3), (0.5, 4), (1.5, 5), (0.5, 6), (1.5, 4), (0.5, None))),
        13: (False, ((1.5, 3), (0.5, 2), (1, 4), (1, 3), (1, 2), (0.5, 3), (0.5, 2), (1.5, 1), (0.5, None))),
        14: (True, ((1, 2), (1, 1), (1.5, 0), (0.5, 1), (1, 2), (1, 1), (1.5, 3), (0.5, None))),
        15: (True, ((1, 2), (0.5, 3), (0.5, 2), (1.5, 1), (0.5, 0), (1, -1), (0.5, 1), (0.5, 0), (1.5, 0), (0.5, None))),
    }
    for number, (breath, notes) in song.items():
        assert sum(b for b, _ in notes) == 8, number
        put(number * 8 - 1.0, reed(notes, breath), 0.150 if breath else 0.052, 0.8)
    # The hall.
    hall = outdoors(1.8, 0.22, 0.42, 61)
    wet = np.fft.irfft(np.fft.rfft(room) * np.fft.rfft(hall, total), total)
    out = out + wet * 0.75
    out = np.fft.irfft(np.fft.rfft(out) / (1 + (np.fft.rfftfreq(total, 1 / RATE) / 9000) ** 4), total)
    return np.tanh(out / np.max(np.abs(out)) * 1.9)


def dance_tune(beats, per_minute, parts):
    """A short piece of dance music that repeats. parts(put, beat) places the sounds; put(at_beat, sound, volume, hall)."""
    beat = 60 / per_minute
    total = int(round(beats * beat * RATE))
    out = np.zeros(total)
    room = np.zeros(total)

    def put(at_beat, sound, volume, hall=0.2):
        i = int(round(at_beat * beat * RATE)) % total
        places = (i + np.arange(len(sound))) % total
        np.add.at(out, places, sound * volume)
        np.add.at(room, places, sound * volume * hall)

    parts(put, beat)
    hall = outdoors(1.2, 0.18, 0.34, 71)
    out = out + np.fft.irfft(np.fft.rfft(room) * np.fft.rfft(hall, total), total) * 0.8
    out = np.fft.irfft(np.fft.rfft(out) / (1 + (np.fft.rfftfreq(total, 1 / RATE) / 9500) ** 4), total)
    return np.tanh(out / np.max(np.abs(out)) * 2.0)


def dance_kit():
    """Drums of the dances."""
    kick = layers(0.42, (0, 1.3, tone(0.38, 135, 44) * fade(0.38, 0.10, 0.001)), (0, 0.35, click(0.03, 1200, 5000, 0.004)))
    clap = layers(0.30, *[(k * 0.011, 0.7, band(noise(0.14), 900, 5200) * fade(0.14, 0.012)) for k in range(3)],
                  (0.033, 1.0, band(noise(0.24), 900, 4600) * fade(0.24, 0.05)))
    hat = band(noise(0.06), 6500, 11500) * fade(0.06, 0.012)
    ride = band(noise(0.20), 6000, 11500) * fade(0.20, 0.055)
    return kick, clap, hat, ride


def dance_beat():
    """Own tune: deep drums, a round bass and short plucked notes."""
    kick, clap, hat, ride = dance_kit()

    def parts(put, beat):
        def note(k):
            return 55.0 * 2 ** (k / 12)

        for b in range(16):
            put(b, kick, 0.50, 0.05)
            if b % 2 == 1:
                put(b, clap, 0.30, 0.5)
            for k in range(4):
                put(b + k * 0.25, ride if k == 2 else hat, (0.13, 0.06, 0.16, 0.08)[k], 0.1)
        put(15.5, clap, 0.20, 0.5)
        put(15.75, clap, 0.26, 0.5)
        ground = (0, 0, 3, 5, 0, 0, 7, 3)
        for i, g in enumerate(ground):
            for at, up, long in ((0.5, 0, 0.30), (0.75, 0, 0.16), (1.25, 12, 0.14), (1.5, 0, 0.30)):
                f = note(g + up)
                t = seconds(long)
                wave_of = np.tanh(2.4 * (np.sin(2 * np.pi * f * t) + 0.35 * np.sin(4 * np.pi * f * t)))
                put(i * 2 + at, wave_of * fade(long, long * 0.6, 0.004), 0.20, 0.02)
        line = {0: 24, 0.75: 27, 1.5: 31, 2.25: 29, 3: 27, 3.5: 24, 4.5: 36, 5.25: 34, 6: 31, 6.75: 29, 7.5: 31}
        for turn in range(2):
            for at, k in line.items():
                f = note(k + 12 + (3 if turn and at > 4 else 0))
                t = seconds(0.42)
                pluck = sum(np.sin(2 * np.pi * f * n * t) / n ** 1.2 * np.exp(-t * (5 + 5 * n)) for n in range(1, 7)) * np.minimum(1, t / 0.002)
                put(turn * 8 + at, pluck, 0.30, 0.9)
                put(turn * 8 + at + 0.75, pluck, 0.10, 0.9)

    return dance_tune(16, 120, parts)


def dance_bright():
    """Own tune: light drums, warm chords and bells that sing."""
    kick, clap, hat, ride = dance_kit()

    def parts(put, beat):
        def note(k):
            return 261.6 * 2 ** (k / 12)

        for b in range(16):
            put(b, kick, 0.50, 0.05)
            put(b + 0.5, ride, 0.12, 0.2)
            if b % 2 == 1:
                put(b, clap, 0.24, 0.6)
            put(b + 0.25, hat, 0.04)
            put(b + 0.75, hat, 0.06)
        chords = ((0, 4, 7, 11), (-3, 0, 4, 7), (5, 9, 12, 16), (-5, -1, 2, 5))
        for i, tones in enumerate(chords):
            for at in (0.0, 1.5, 2.5, 3.5):
                long = 0.55 if at == 0 else 0.30
                t = seconds(long)
                pad = sum(np.sin(2 * np.pi * note(k) * d * t) + 0.4 * np.sin(4 * np.pi * note(k) * d * t) for k in tones for d in (0.997, 1.003))
                put(i * 4 + at, pad * fade(long, long * 0.5, 0.012), 0.030, 0.6)
            t = seconds(0.45)
            for at in (0.0, 1.0, 1.75, 3.0):
                f = note(tones[0]) / 4
                put(i * 4 + at, np.tanh(1.8 * np.sin(2 * np.pi * f * t)) * fade(0.45, 0.16, 0.005), 0.26, 0.02)
        song = ((0, 12), (0.5, 14), (1, 16), (2, 19), (3, 16), (3.5, 14), (4, 12), (5, 16), (5.5, 14), (6, 12), (7, 7),
                (8, 9), (8.5, 12), (9, 16), (10, 21), (11, 19), (11.5, 16), (12, 14), (12.75, 16), (13.5, 14), (14, 11), (14.5, 14), (15, 19), (15.5, 23))
        for at, k in song:
            f = note(k)
            t = seconds(0.9)
            bell = sum(np.sin(2 * np.pi * f * m * t) * v * np.exp(-t / d) for m, v, d in ((1, 1.0, 0.26), (2.0, 0.35, 0.16), (3.01, 0.22, 0.10), (5.4, 0.10, 0.05))) * np.minimum(1, t / 0.001)
            put(at, bell, 0.17, 1.0)

    return dance_tune(16, 120, parts)


def dance_temple():
    """Own tune in the steps of a Khmer dance: roneat, gongs, chhing and sampho."""
    def parts(put, beat):
        steps = (0, 185, 360, 520, 700, 880, 1045)
        five = (0, 1, 2, 4, 5)

        def pitch(n):
            octave, place = divmod(n, 5)
            return 294.0 * 2 ** (octave + steps[five[place]] / 1200)

        def bar(n):
            t = seconds(0.45)
            f = pitch(n)
            return sum(np.sin(2 * np.pi * f * k * t) * v * np.exp(-t / (0.12 * d)) for k, v, d in ((1, 1, 1), (2.76, 0.24, 0.5), (3.98, 0.5, 0.34)) if f * k < 11000) * np.minimum(1, t / 0.0008)

        def gong(n):
            t = seconds(1.6)
            f = pitch(n)
            return sum(np.sin(2 * np.pi * f * k * t) * v * np.exp(-t / d) for k, v, d in ((1, 1, 0.6), (1.004, 0.5, 0.58), (2.02, 0.42, 0.34), (2.74, 0.22, 0.2))) * np.minimum(1, t / 0.002)

        def flute(n, long):
            t = seconds(long * beat)
            f = pitch(n) * (1 + 0.007 * np.sin(2 * np.pi * 5.4 * t) * np.minimum(1, t * 3))
            phase = 2 * np.pi * np.cumsum(f) / RATE
            shape = np.minimum(1, t / 0.05) * np.minimum(1, (t[-1] - t) / 0.08)
            return (np.sin(phase) + 0.3 * np.sin(2 * phase) + 0.1 * np.sin(3 * phase)) * shape

        def cymbal(closed):
            t = seconds(0.10 if closed else 1.1)
            return sum(np.sin(2 * np.pi * f * t) * v * np.exp(-t / (0.018 if closed else d)) for f, v, d in ((2870, 1, 0.26), (2893, 0.8, 0.24), (4710, 0.7, 0.17), (6950, 0.5, 0.1))) * np.minimum(1, t / 0.0006)

        deep = tone(0.7, 104, 66) * fade(0.7, 0.18, 0.0015)
        ring = layers(0.4, (0, 1.0, tone(0.36, 208, 188) * fade(0.36, 0.09, 0.001)), (0, 0.4, band(noise(0.04), 500, 3500) * fade(0.04, 0.006)))
        slap = layers(0.16, (0, 0.6, tone(0.12, 330, 250) * fade(0.12, 0.018)), (0, 1.0, band(noise(0.09), 700, 4500) * fade(0.09, 0.012)))
        goals = (2, 4, 5, 4, 3, 2, 1, 0)
        before = 0
        for i, goal in enumerate(goals):
            at = i * 2
            for k in range(8):
                n = int(round(before + (goal - before) * k / 8)) + (0, 1, 2, 1, 0, -1, 1, 0)[k]
                put(at + k * 0.25, bar(n + 5), 0.16 if k % 2 == 0 else 0.10, 0.5)
                if k % 2 == 0:
                    put(at + k * 0.25 + 0.01, bar(n), 0.12, 0.5)
            put(at, gong(goal - 5), 0.15, 0.7)
            put(at + 1, gong(goal), 0.07, 0.7)
            put(at, cymbal(False), 0.05, 0.6)
            put(at + 1, cymbal(True), 0.09, 0.4)
            for when, what, volume in ((0, deep, 0.42), (0.5, slap, 0.12), (0.75, slap, 0.08), (1, ring, 0.22), (1.5, ring, 0.15), (1.75, slap, 0.12)):
                put(at + when, what, volume, 0.4)
            before = goal
        for at, n, long in ((0, 7, 1.5), (1.5, 8, 0.5), (2, 9, 2), (4, 10, 1), (5, 9, 0.5), (5.5, 8, 0.5), (6, 9, 1.8), (8, 8, 1.5), (9.5, 7, 0.5), (10, 6, 1), (11, 7, 1), (12, 6, 1.5), (13.5, 5, 0.5), (14, 5, 1.7)):
            put(at, flute(n, long), 0.085, 1.0)

    return dance_tune(16, 96, parts)


# Name, sound, loudness, repeats. Same order as enum Sound in audio/sounds.h.
SOUNDS = [
    ("click", layers(0.07, (0, 1, tone(0.06, 1250, 820, 0.2) * fade(0.06, 0.012)), (0, 0.3, click())), 0.42, 0),
    ("confirm", chord((659, 988), 0.22, 0.07, 0.07), 0.50, 0),
    ("error", chord((330, 262), 0.20, 0.10, 0.07, 0.8), 0.45, 0),
    ("coin", chord((1319, 1976), 0.42, 0.07, 0.13, 0.25), 0.50, 0),
    ("match found", chord((523, 659, 784, 1047), 0.55, 0.10, 0.18), 0.60, 0),
    ("step grass", step_grass(), 0.46, 0),
    ("step hard", step_hard(), 0.52, 0),
    ("step water", splash(), 0.55, 0),
    ("jump", band(noise(0.20), 350, 2600) * fade(0.20, 0.05, 0.04), 0.34, 0),
    ("land", layers(0.28, (0, 1, tone(0.16, 120, 50) * fade(0.16, 0.045)), (0, 0.7, band(noise(0.2), 250, 2400) * fade(0.2, 0.035))), 0.62, 0),
    ("flying sword", flying_sword(), 0.70, 0),
    ("rifle", shot(1.0, 1.0, 0.95, 2.4, 1.05, 0.34, 11), 0.94, 0),
    ("pistol", shot(1.1, 0.85, 0.65, 1.6, 0.75, 0.26, 12, 0.032), 0.82, 0),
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
    ("sky ship", sky_ship(), 0.55, 1),
    ("breeze", wind(260, 1900, 1), 0.16, 1),
    ("horn", horn(), 0.55, 0),
    ("crash", crash(), 0.85, 0),
    ("slide", band(noise(0.60), 380, 3000) * fade(0.60, 0.20, 0.03), 0.42, 0),
    ("engine", car_engine(), 0.50, 1),
    ("music", music(), 0.60, 1),
    ("smg", shot(0.95, 0.75, 0.55, 1.5, 0.60, 0.24, 13, 0.028), 0.76, 0),
    ("shotgun", layers(1.75, (0, 1.0, shot(0.75, 1.25, 1.45, 4.2, 1.45, 0.44, 14, 0)), (0.46, 0.15, click(0.07, 700, 5200, 0.012)), (0.60, 0.17, click(0.07, 900, 6500, 0.010))), 1.00, 0),
    ("sniper", shot(1.25, 1.15, 1.25, 3.4, 2.1, 0.55, 15, 0), 1.00, 0),
    ("heavy", shot(0.85, 1.2, 1.35, 3.6, 1.05, 0.36, 16, 0.05), 0.98, 0),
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
    ("glass", glass(), 0.80, 0),
    ("whiz", whiz(), 0.85, 0),
    ("bullet hit", bullet_hit(), 0.85, 0),
    ("far shot", far_away(shot(0.6, 1.2, 1.3, 3.2, 0.9, 0.3, 17, 0), 1700, ((0, 1.0), (0.21, 0.42), (0.47, 0.30), (0.83, 0.16)), 1.9), 0.90, 0),
    ("far blast", far_away(explosion(), 800, ((0, 1.0), (0.30, 0.45), (0.72, 0.30)), 2.8), 0.95, 0),
    ("debris", debris(), 0.60, 0),
    ("lock", layers(0.30, (0, 0.8, click(0.05, 1500, 8000, 0.005)), (0.05, 1.0, click(0.05, 700, 5000, 0.008)), (0.05, 0.5, metal(0.24, (1760, 2637), 0.06))), 0.50, 0),
    ("forest", forest(), 0.24, 1),
    ("door open", door_open(), 0.55, 0),
    ("door close", door_close(), 0.75, 0),
    ("door break", door_break(), 0.90, 0),
    ("boat", boat_engine(), 0.55, 1),
    ("river", river(), 0.22, 1),
    ("teleport", teleport(), 0.80, 0),
    ("box land", box_land(), 0.70, 0),
    ("turtle walk", turtle_walk(), 0.62, 1),
    ("dance temple", dance_temple(), 0.62, 1),
    ("dance beat", dance_beat(), 0.62, 1),
    ("dance bright", dance_bright(), 0.60, 1),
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
