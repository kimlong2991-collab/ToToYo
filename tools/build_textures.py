#!/usr/bin/env python3
"""Paints all pictures that cover 3D models and writes assets/textures.bin.

Everything here is drawn by this script with curves and noise. No photo or foreign picture is used.
Needs numpy and opencv-python. The game never needs this script, only its result.

File: "TTX1", count, then for each picture: name[16], width, height, layers, channels (uint32, little endian),
then the raw pixels, first row at the bottom of the picture (as OpenGL wants it).
"""
import math
import struct
import sys
from pathlib import Path

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "app/src/main/assets/textures.bin"
rng = np.random.default_rng(7)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def bell(x, w):
    return np.exp(-(x * x) / (2.0 * w * w))


def tile_noise(size, cells, seed):
    """Noise that repeats at the edges, 0 to 1."""
    r = np.random.default_rng(seed)
    grid = r.random((cells, cells)).astype(np.float32)
    grid = np.pad(grid, ((2, 3), (2, 3)), mode="wrap")
    step = size / cells
    at = (np.arange(size, dtype=np.float32) + 0.5) / step + 1.5
    mx, my = np.meshgrid(at, at)
    return np.clip(cv2.remap(grid, mx, my, cv2.INTER_CUBIC), 0, 1)


def clouds(size, seed, start=4, steps=5):
    total = np.zeros((size, size), np.float32)
    weight = 0.0
    for i in range(steps):
        w = 0.55 ** i
        total += tile_noise(size, start * 2 ** i, seed + i) * w
        weight += w
    return total / weight


# ------------------------------------------------------------------ faces

SUPER = 3
FACE_W, FACE_H = 512, 1024     # half a face: x from 0 to 80 mm, y from -100 (bottom) to +60 mm
MM = FACE_H / 160.0 * SUPER    # pixels for a millimeter


class Sheet:
    """A drawing in millimeters. y goes up."""

    def __init__(self):
        self.a = np.zeros((FACE_H * SUPER, FACE_W * SUPER), np.float32)

    @staticmethod
    def px(points):
        p = np.asarray(points, np.float32)
        return np.stack([p[:, 0] * MM, (60.0 - p[:, 1]) * MM], 1)

    def fill(self, points, value=1.0):
        layer = np.zeros(self.a.shape, np.uint8)
        cv2.fillPoly(layer, [np.round(self.px(points) * 16).astype(np.int32)], 255, cv2.LINE_AA, 4)
        self.a = np.maximum(self.a, layer.astype(np.float32) / 255.0 * value)

    def stroke(self, points, widths, value=1.0):
        """A brush stroke along points. widths in millimeters, one for each point."""
        p = np.asarray(points, np.float32)
        d = np.gradient(p, axis=0)
        n = np.stack([-d[:, 1], d[:, 0]], 1) / (np.linalg.norm(d, axis=1, keepdims=True) + 1e-6)
        w = np.asarray(widths, np.float32)[:, None] * 0.5
        self.fill(np.concatenate([p + n * w, (p - n * w)[::-1]]), value)

    def done(self, blur=0.0):
        a = self.a
        if blur > 0:
            a = cv2.GaussianBlur(a, (0, 0), blur * MM)
        return cv2.resize(a, (FACE_W, FACE_H), interpolation=cv2.INTER_AREA)


def curve(p0, p1, p2, n=14):
    t = np.linspace(0, 1, n)[:, None]
    p0, p1, p2 = (np.asarray(p, np.float32) for p in (p0, p1, p2))
    return (1 - t) ** 2 * p0 + 2 * t * (1 - t) * p1 + t * t * p2


EYE = (33.0, -5.0)


def lid(woman, t, top):
    """Edge of the open eye in millimeters from its middle. t from the nose (-1) to the temple (1)."""
    tilt = (2.0 if woman else 1.7) * t + 0.5 * t * t
    inside = np.clip(1.0 - t * t, 0.0, 1.0)
    if top:
        high = 11.4 if woman else 8.9
        return tilt + high * inside ** 0.60 * (1.0 - 0.07 * t)
    low = 6.4 if woman else 5.2
    return tilt - low * inside ** 0.86 * (1.0 + 0.28 * t)


def paint_face(woman):
    wide = 20.6 if woman else 20.2
    ex, ey = EYE
    ys, xs = np.mgrid[0:FACE_H, 0:FACE_W].astype(np.float32)
    X = (xs + 0.5) * 160.0 / FACE_H
    Y = 60.0 - (ys + 0.5) * 160.0 / FACE_H
    T = np.linspace(-1, 1, 90)

    ink, white, brow, lips = Sheet(), Sheet(), Sheet(), Sheet()
    # The opening.
    upper = np.stack([ex + T * wide, ey + lid(woman, T, True)], 1)
    lower = np.stack([ex + T * wide, ey + lid(woman, T, False)], 1)
    white.fill(np.concatenate([upper, lower[::-1]]))

    # Upper lash line that gets thicker and ends in a wing.
    far = 1.30 if woman else 1.14
    t = np.linspace(-1.02, far, 120)
    rim = np.where(t < 1.0, lid(woman, np.minimum(t, 1.0), True), lid(woman, np.float32(1.0), True) + (t - 1.0) * (15.0 if woman else 7.0))
    thick = (0.5 + (2.3 if woman else 1.35) * smooth(-1.0, 0.75, t)) * (1.0 - smooth(0.86, far, t) * 0.96)
    ink.stroke(np.stack([ex + t * wide, ey + rim + thick * 0.36], 1), thick)
    # Single lashes, bundled in points.
    count = 26 if woman else 14
    for i in range(count):
        k = i / (count - 1)
        at = -0.72 + 1.74 * k
        y = float(lid(woman, np.float32(min(at, 1.0)), True)) + max(0.0, at - 1.0) * 13.0
        long_ = (2.6 + 5.0 * k ** 1.4) * (1.0 if woman else 0.50) * rng.uniform(0.8, 1.15)
        lean = -0.35 + 1.45 * k + rng.uniform(-0.10, 0.10)
        root = np.array([ex + at * wide, ey + y + 0.3])
        tip = root + long_ * np.array([math.sin(lean), math.cos(lean)])
        mid = root + long_ * 0.5 * np.array([math.sin(lean + 0.45), math.cos(lean + 0.45)])
        w = 0.62 if woman else 0.42
        ink.stroke(curve(root, mid, tip), np.linspace(w, 0.05, 14))
    # Lower line and its small lashes.
    t = np.linspace(-0.55, 1.0, 60)
    ink.stroke(np.stack([ex + t * wide, ey + lid(woman, t, False) - 0.25], 1), 0.22 + 0.50 * smooth(-0.3, 0.9, t), 0.80 if woman else 0.55)
    count = 17 if woman else 7
    for i in range(count):
        k = i / (count - 1)
        at = -0.35 + 1.25 * k
        y = float(lid(woman, np.float32(at), False))
        long_ = (1.5 + 1.7 * k) * (1.0 if woman else 0.7) * rng.uniform(0.8, 1.2)
        lean = 0.10 + 0.75 * k
        root = np.array([ex + at * wide, ey + y - 0.2])
        tip = root + long_ * np.array([math.sin(lean), -math.cos(lean)])
        ink.stroke(curve(root, (root + tip) * 0.5 + np.array([0.25, 0.1]), tip), np.linspace(0.34, 0.04, 14), 0.85)

    # Brow: many small hairs over a soft base.
    if woman:
        bx = lambda k: 13.5 + 41.0 * k
        by = lambda k: 15.6 + 4.6 * k + 4.2 * math.sin(k * math.pi * 0.80)
        bw = lambda k: 3.5 * (0.55 + 0.45 * float(smooth(0, 0.25, k))) * (1.0 - float(smooth(0.45, 1.0, k)) * 0.92)
    else:
        bx = lambda k: 11.5 + 45.5 * k
        by = lambda k: 11.6 + 11.5 * k - 1.0 * math.sin(k * math.pi) + 2.2 * math.sin(k * math.pi * 0.8)
        bw = lambda k: 5.6 * (0.62 + 0.38 * float(smooth(0, 0.3, k))) * (1.0 - float(smooth(0.45, 1.0, k)) * 0.93)
    ks = np.linspace(0, 1, 60)
    brow.stroke([(bx(k), by(k)) for k in ks], [bw(k) * 0.82 for k in ks], 0.62)
    base = cv2.GaussianBlur(brow.a, (0, 0), 0.55 * MM)
    brow.a = np.zeros_like(brow.a)
    for i in range(210 if woman else 270):
        k = rng.random() ** 0.9
        off = rng.uniform(-0.5, 0.5)
        root = np.array([bx(k), by(k) + off * bw(k)])
        a = math.atan2(by(min(1, k + 0.02)) - by(k), bx(min(1, k + 0.02)) - bx(k)) + (0.75 * (1 - k) + 0.12) * (0.6 - off)
        long_ = rng.uniform(2.4, 4.4) * (1.0 - 0.35 * k)
        tip = root + long_ * np.array([math.cos(a), math.sin(a)])
        mid = root + long_ * 0.5 * np.array([math.cos(a + 0.2), math.sin(a + 0.2)])
        brow.stroke(curve(root, mid, tip, 8), np.linspace(0.30, 0.05, 8), rng.uniform(0.45, 0.85))
    brow.a = np.clip(base * 0.75 + brow.a * 0.62, 0, 1)

    # Lips with a bow above and a full lower half.
    half = 15.2 if woman else 17.0
    my = -60.2
    u = np.linspace(0, 1, 60)
    bow = 1.0 - 0.27 * np.exp(-(u / 0.13) ** 2) + 0.10 * np.exp(-((u - 0.24) / 0.13) ** 2)
    corner = 2.6 * u ** 2 if woman else 1.3 * u ** 2
    line = my + corner - 0.8 * np.exp(-(u / 0.16) ** 2) + 0.35 * np.sin(u * math.pi)
    up = line + (5.0 if woman else 3.7) * np.clip(1 - u ** 1.9, 0, 1) ** 0.85 * bow
    low = line - (7.0 if woman else 5.6) * np.clip(1 - u ** 2.3, 0, 1) ** 0.80
    lips.fill(np.concatenate([np.stack([u * half, up], 1), np.stack([u * half, low], 1)[::-1]]))
    lip = lips.done(0.35)
    seam = Sheet()
    seam.stroke(np.stack([u * half * 1.03, line], 1), 0.75 * (1 - 0.5 * u))
    seam = seam.done(0.22)

    ink_a = ink.done(0.05)
    white_a = white.done(0.10)
    # Rosy light on lids, cheeks, nose and chin.
    E = np.sqrt(((X - ex - 3.0) / 25.0) ** 2 + ((Y - ey - 2.0) / 15.0) ** 2)
    rose = np.exp(-E ** 2 * 1.5) * (0.92 if woman else 0.42)
    rose = np.maximum(rose, bell(X - ex - 15, 9.0) * bell(Y - ey - 3.0, 6.5) * (0.95 if woman else 0.35))
    rose += bell(X - 47, 15.0) * bell(Y + 25, 11.0) * (0.42 if woman else 0.14)
    rose += bell(X, 8.0) * bell(Y + 36, 6.0) * 0.16 + bell(X, 10.0) * bell(Y + 92, 9.0) * 0.12
    # Fold of the lid, shade below the brow bone, nostrils, shade under the lips.
    fold = Sheet()
    t = np.linspace(-0.86, 1.16, 70)
    fold.stroke(np.stack([ex + t * wide, ey + lid(woman, np.clip(t, -1, 1), True) + (4.1 if woman else 3.0) + np.maximum(0, t - 1) * 6.0 - 1.4 * (1 - smooth(-0.9, -0.3, t))], 1),
                (0.75 if woman else 0.95) * np.clip(1.15 - np.abs(t) ** 4 * 0.7, 0.1, 1))
    shade = fold.done(0.22) * 0.85
    shade += bell(X - 7.4, 2.5) * bell(Y + 40.4, 1.25) * 0.95 + bell(X - 3.0, 4.5) * bell(Y + 42.2, 1.5) * 0.36
    shade += bell(X, 8.5) * bell(Y + 70.5, 2.6) * 0.34
    shade += seam * 0.95 + bell(X - half, 1.5) * bell(Y - my - 2.2, 1.4) * 0.40
    shade += bell(X - 12.0, 4.0) * bell(Y - 4.0, 9.0) * 0.18
    # Light: bridge and tip of the nose, wet lower lip, below the eye.
    shine = bell(X, 2.0) * smooth(-34, -26, Y) * (1 - smooth(2, 14, Y)) * 0.42 + bell(X - 0.5, 2.2) * bell(Y + 33.5, 2.2) * 0.55
    shine += bell(X - 4.2, 3.4) * bell(Y - my + 3.9, 0.95) * (1.0 if woman else 0.35) + bell(X - 3.4, 1.2) * bell(Y - my - 4.0, 0.6) * 0.5
    shine += bell(X - ex, 13.0) * bell(Y - ey + 11.5, 2.0) * 0.20
    # The mark on the forehead: a lotus of five petals, painted by its middle and one side.
    mark = Sheet()
    for a, long_, w in ((0.0, 10.0, 3.0), (0.62, 8.2, 2.6), (1.22, 6.2, 2.0)):
        k = np.linspace(0, 1, 24)
        c = np.stack([np.sin(a) * long_ * k + 0.6 * np.sin(a), 29.0 + np.cos(a) * long_ * k + 1.0 * k ** 2 * math.sin(a) * 3.0], 1)
        mark.stroke(c, w * np.sin(np.clip(k, 0.02, 0.98) ** 0.75 * math.pi))
    k = np.linspace(0, 1, 12)
    mark.stroke(np.stack([k * 0, 28.0 - 3.2 * k], 1), 1.0 * (1 - k))
    mark = mark.done(0.06)
    one = np.stack([ink_a, brow.done(0.05), np.clip(lip * (0.72 + 0.28 * bell(Y - my, 3.0)), 0, 1), np.clip(rose, 0, 1)], 2)
    two = np.stack([white_a, np.clip(shade, 0, 1), np.clip(shine, 0, 1), mark], 2)
    return one, two


def paint_iris():
    """R: light and dark of the fibers, G: pupil and rim, B: catch lights, A: soft depth."""
    n = 512
    y, x = np.mgrid[0:n, 0:n].astype(np.float32)
    x = (x + 0.5) / n * 2 - 1
    y = 1 - (y + 0.5) / n * 2
    r = np.hypot(x, y)
    a = np.arctan2(y, x)
    fibers = np.zeros_like(r)
    for k in range(5):
        c = 37 + 23 * k
        wave = rng.random(c)
        at = (a / (2 * math.pi) + 0.5 + 0.012 * np.sin(r * 9 + k)) * c
        i = np.floor(at).astype(int)
        f = at - i
        f = f * f * (3 - 2 * f)
        fibers += (wave[i % c] * (1 - f) + wave[(i + 1) % c] * f) * 0.2
    fibers = np.clip((fibers - 0.5) * 2.6 + 0.5, 0, 1)
    body = 0.30 + 0.45 * fibers * smooth(0.30, 0.55, r) + 0.55 * smooth(0.35, -0.85, y) * smooth(0.40, 0.72, r)
    body += 0.22 * bell(r - 0.50, 0.07)
    dark = np.maximum(1 - smooth(0.36, 0.42, r), smooth(0.80, 0.985, r) * 0.92)
    dark = np.maximum(dark, 0.55 * smooth(0.10, 0.95, y))
    light = (1 - smooth(0.17, 0.205, np.hypot((x + 0.30) * 0.95, y - 0.40))) + 0.75 * (1 - smooth(0.075, 0.10, np.hypot(x - 0.34, y + 0.42)))
    light += 0.30 * bell(r - 0.68, 0.10) * smooth(-0.25, -0.75, y)
    out = np.stack([np.clip(body, 0, 1), np.clip(dark, 0, 1), np.clip(light, 0, 1), np.clip(1 - r, 0, 1)], 2)
    return cv2.resize(out, (256, 256), interpolation=cv2.INTER_AREA)


# ------------------------------------------------------------------ hair

def paint_hair():
    """Four cards side by side. Down is the tip. R: light, G: coverage, B: where the shine moves."""
    n = 1024
    out = np.zeros((n, n, 3), np.float32)
    w = n // 4
    v = (np.arange(n, dtype=np.float32) + 0.5) / n
    for card in range(4):
        light = np.full((n, w), 0.40, np.float32)
        cover = np.zeros((n, w), np.float32)
        shift = np.full((n, w), 0.5, np.float32)
        count = 120
        for i in range(count):
            depth = i / count
            u0 = rng.normal(0.5, 0.20 if card < 3 else 0.26)
            if not 0.05 < u0 < 0.95:
                u0 = rng.uniform(0.12, 0.88)
            end = rng.uniform(0.80, 0.995) if rng.random() < 0.6 else rng.uniform(0.55, 0.9)
            drift = (0.5 - u0) * rng.uniform(0.15, 0.75) + rng.normal(0, 0.03)
            bend = rng.uniform(-0.03, 0.03)
            thick = rng.uniform(2.4, 7.0) * (0.6 if i > count * 0.75 else 1.0)
            tone = 0.42 + 0.50 * depth * rng.uniform(0.7, 1.1) + rng.uniform(-0.12, 0.12)
            ky = v[v < end]
            cx = (u0 + drift * (ky / end) ** 1.8 + bend * np.sin(ky * 5 + i)) * w
            half = 0.5 * thick * (1 - (ky / end) ** 3.0) + 0.35
            for row, (c, h) in enumerate(zip(cx, half)):
                a, b = int(max(0, c - h - 1)), int(min(w, c + h + 2))
                if b <= a:
                    continue
                d = np.abs(np.arange(a, b) + 0.5 - c)
                m = np.clip(h + 0.5 - d, 0, 1)
                round_ = 0.72 + 0.28 * np.sqrt(np.clip(1 - (d / (h + 0.6)) ** 2, 0, 1))
                light[row, a:b] = light[row, a:b] * (1 - m) + tone * round_ * m
                shift[row, a:b] = shift[row, a:b] * (1 - m) + ((i * 37) % 100 / 100.0) * m
                cover[row, a:b] = np.maximum(cover[row, a:b], m)
        # The root is dense.
        out[:, card * w:(card + 1) * w, 0] = light
        out[:, card * w:(card + 1) * w, 1] = cover
        out[:, card * w:(card + 1) * w, 2] = shift
    return cv2.resize(out, (512, 512), interpolation=cv2.INTER_AREA)


# ------------------------------------------------------------------ embroidery

class Cloth:
    """Thread on cloth. x and y in units of the row height, x repeats."""

    def __init__(self, width, height):
        self.k = 3
        self.w, self.h = width, height
        self.line = np.zeros((height * self.k, width * self.k), np.float32)
        self.area = np.zeros_like(self.line)

    def _poly(self, target, points, value):
        p = np.asarray(points, np.float32) * self.h * self.k
        p[:, 1] = self.h * self.k - p[:, 1]
        for shift in (-self.w * self.k, 0, self.w * self.k):
            q = p + np.array([shift, 0], np.float32)
            if q[:, 0].max() < 0 or q[:, 0].min() > self.w * self.k:
                continue
            layer = np.zeros(target.shape, np.uint8)
            cv2.fillPoly(layer, [np.round(q * 16).astype(np.int32)], 255, cv2.LINE_AA, 4)
            np.maximum(target, layer.astype(np.float32) / 255 * value, out=target)

    def stroke(self, points, widths, value=1.0, area=False):
        p = np.asarray(points, np.float32)
        d = np.gradient(p, axis=0)
        n = np.stack([-d[:, 1], d[:, 0]], 1) / (np.linalg.norm(d, axis=1, keepdims=True) + 1e-6)
        w = np.broadcast_to(np.asarray(widths, np.float32), (len(p),))[:, None] * 0.5
        self._poly(self.area if area else self.line, np.concatenate([p + n * w, (p - n * w)[::-1]]), value)

    def fill(self, points, value=1.0):
        self._poly(self.area, points, value)

    def spiral(self, x, y, r, turns=1.6, start=0.0, sign=1, width=0.02, grow=1.0):
        t = np.linspace(0, 1, 60)
        a = start + sign * t * turns * 2 * math.pi
        q = r * (1 - t) ** grow + 0.006
        self.stroke(np.stack([x + np.cos(a) * q, y + np.sin(a) * q], 1), width * (1 - 0.45 * t))

    def done(self):
        size = (self.w, self.h)
        return cv2.resize(self.line, size, interpolation=cv2.INTER_AREA), cv2.resize(self.area, size, interpolation=cv2.INTER_AREA)


def cloud(c, x, y, s, flip=1):
    c.spiral(x, y, 0.17 * s, 1.5, math.pi * 0.5, flip, 0.026 * s)
    c.spiral(x + 0.24 * s * flip, y - 0.03 * s, 0.13 * s, 1.4, math.pi * 0.6, -flip, 0.024 * s)
    c.spiral(x - 0.22 * s * flip, y - 0.06 * s, 0.11 * s, 1.3, math.pi * 0.4, flip, 0.022 * s)
    t = np.linspace(0, 1, 40)
    c.stroke(np.stack([x + (-0.42 + 1.15 * t) * s * flip, y - 0.17 * s + 0.05 * s * np.sin(t * 7)], 1), 0.024 * s * np.sin(np.clip(t, 0.03, 0.97) * math.pi))


def flame(c, x, y, long_, a, width):
    t = np.linspace(0, 1, 20)
    bend = a + 0.8 * t
    dx, dy = np.cumsum(np.cos(bend)) / 20 * long_, np.cumsum(np.sin(bend)) / 20 * long_
    c.stroke(np.stack([x + dx, y + dy], 1), width * (1 - t) ** 0.8)


def paint_dragon(width, height):
    c = Cloth(width, height)
    ratio = width / height
    # The body winds like a wave through clouds.
    t = np.linspace(0, 1, 260)
    x = 0.30 + t * (ratio * 0.80)
    y = 0.50 + 0.25 * np.sin(t * 13.5 + 0.8) * (1 - 0.30 * t)
    thick = 0.150 * np.clip(1 - t, 0, 1) ** 0.55 * (0.70 + 0.30 * smooth(0.0, 0.12, t)) + 0.012
    p = np.stack([x, y], 1)
    d = np.gradient(p, axis=0)
    n = np.stack([-d[:, 1], d[:, 0]], 1) / np.linalg.norm(d, axis=1, keepdims=True)
    c.stroke(p, thick, 1.0, True)
    c.stroke(p + n * thick[:, None] * 0.5, 0.018)
    c.stroke(p - n * thick[:, None] * 0.5, 0.018)
    # Scales, belly plates and a comb of fins.
    for i in range(6, 250, 5):
        for k, off in enumerate((-0.18, 0.08, 0.32)):
            q = p[i + (k % 2) * 2 if i + 2 < 260 else i] + n[i] * thick[i] * off
            a0 = math.atan2(d[i, 1], d[i, 0])
            s = np.linspace(-1.25, 1.25, 10) + a0
            r = thick[i] * 0.17
            c.stroke(np.stack([q[0] + np.cos(s) * r, q[1] + np.sin(s) * r], 1), 0.0085)
        q = p[i] + n[i] * thick[i] * 0.5
        a0 = math.atan2(d[i, 1], d[i, 0]) + 1.15
        flame(c, q[0], q[1], thick[i] * 0.52, a0 - 0.4, 0.030)
        q0, q1 = p[i] - n[i] * thick[i] * 0.28, p[i] - n[i] * thick[i] * 0.5
        c.stroke(np.stack([np.linspace(q0[0], q1[0], 5), np.linspace(q0[1], q1[1], 5)], 1), 0.008)
    # Four legs with claws.
    for at, sign in ((52, -1), (74, 1), (140, -1), (162, 1)):
        q = p[at] + n[at] * thick[at] * 0.35 * sign
        a = math.atan2(n[at, 1] * sign, n[at, 0] * sign)
        knee = q + 0.13 * np.array([math.cos(a + 0.5), math.sin(a + 0.5)])
        foot = knee + 0.12 * np.array([math.cos(a - 0.7), math.sin(a - 0.7)])
        c.stroke(curve(q, knee, foot, 20), np.linspace(0.070, 0.034, 20), 1.0, True)
        c.stroke(curve(q, knee, foot, 20), np.linspace(0.030, 0.020, 20))
        for k in range(4):
            flame(c, foot[0], foot[1], 0.075, a - 1.7 + 0.62 * k, 0.026)
        flame(c, knee[0], knee[1], 0.12, a + 1.9, 0.036)
    # Tail tuft.
    for k in range(7):
        flame(c, x[-1], y[-1], 0.20, -0.9 + 0.28 * k, 0.030)
    # Head to the left: jaws, eye, horns, whiskers, mane.
    hx, hy = x[0], y[0]
    head = np.array([[0.06, 0.085], [-0.02, 0.105], [-0.09, 0.070], [-0.15, 0.062], [-0.215, 0.040], [-0.225, 0.010], [-0.16, 0.002], [-0.10, -0.004],
                     [-0.15, -0.040], [-0.175, -0.060], [-0.12, -0.075], [-0.04, -0.070], [0.05, -0.075]]) * 1.05
    c.fill(head + [hx, hy])
    outline = np.concatenate([head, head[:1]]) + [hx, hy]
    for a, b in zip(outline[:-1], outline[1:]):
        c.stroke(np.stack([np.linspace(a[0], b[0], 6), np.linspace(a[1], b[1], 6)], 1), 0.015)
    e = np.linspace(0, 2 * math.pi, 16)
    c.stroke(np.stack([hx - 0.055 + np.cos(e) * 0.016, hy + 0.045 + np.sin(e) * 0.012], 1), 0.014)
    flame(c, hx - 0.075, hy + 0.066, 0.075, 0.4, 0.022)
    for k in range(5):
        c.stroke(np.array([[hx - 0.19 + 0.026 * k, hy - 0.002], [hx - 0.186 + 0.026 * k, hy - 0.018]]), 0.007)
    for k, (a, l) in enumerate(((1.05, 0.25), (0.80, 0.20))):
        q = curve((hx + 0.01 - 0.03 * k, hy + 0.09), (hx + 0.05, hy + 0.09 + l * 0.7), (hx + math.cos(a) * l + 0.05, hy + 0.09 + math.sin(a) * l), 20)
        c.stroke(q, np.linspace(0.032, 0.006, 20))
        m = q[11]
        flame(c, m[0], m[1], 0.07, 2.0 - k * 0.5, 0.016)
    for s in (1, -1):
        w = np.linspace(0, 1, 40)
        c.stroke(np.stack([hx - 0.20 - 0.10 * w + 0.07 * np.sin(w * 6), hy + 0.02 + s * (0.05 + 0.20 * w) - 0.04 * np.sin(w * 8)], 1), 0.013 * (1 - w * 0.8))
    for k in range(9):
        flame(c, hx + 0.045, hy + 0.09 - 0.022 * k, 0.17, 1.05 - 0.26 * k, 0.034)
    # The pearl and clouds.
    c.stroke(np.stack([0.055 + np.cos(e) * 0.040, hy - 0.02 + np.sin(e) * 0.040], 1), 0.014)
    for k in range(5):
        flame(c, 0.055 + 0.04 * math.cos(k * 1.2), hy - 0.02 + 0.04 * math.sin(k * 1.2), 0.09, k * 1.2, 0.020)
    for k in range(7):
        cloud(c, 0.55 + k * (ratio / 7), 0.115 if k % 2 == 0 else 0.885, 0.42, 1 if k % 2 else -1)
    return c.done()


def paint_waves(width, height):
    c = Cloth(width, height)
    ratio = width / height
    # Rows of round waves at the hem, curling foam and drifting clouds above.
    for row in range(3):
        n = 14
        step = ratio / n
        for i in range(n + 1):
            x = (i + 0.5 * (row % 2)) * step
            y = -0.02 + row * 0.095
            for r in (0.60, 0.44, 0.28, 0.13):
                s = np.linspace(0, math.pi, 30)
                c.stroke(np.stack([x + np.cos(s) * r * step, y + np.sin(s) * r * step * 0.9], 1), 0.011)
    for i in range(7):
        x = (i + 0.3) * ratio / 7
        s = 1.0 if i % 2 == 0 else 0.72
        t = np.linspace(0, 1, 60)
        px = x - 0.33 * s + 0.62 * s * t
        py = 0.27 + 0.34 * s * np.sin(t * math.pi * 0.62) ** 1.4
        c.stroke(np.stack([px, py], 1), 0.030 * s * (0.3 + t))
        c.stroke(np.stack([px + 0.05 * s, py - 0.055 * s], 1), 0.016 * s * (0.3 + t))
        c.stroke(np.stack([px + 0.10 * s, py - 0.105 * s], 1), 0.012 * s * (0.3 + t))
        c.spiral(px[-1] - 0.02 * s, py[-1] - 0.10 * s, 0.105 * s, 1.5, math.pi * 0.45, -1, 0.030 * s)
        for k in range(4):
            c.spiral(px[-1] - 0.05 * s + 0.055 * s * k, py[-1] + 0.035 * s - 0.035 * s * k, 0.030 * s, 1.1, 0.5, -1, 0.012)
        if i % 2:
            cloud(c, x + 0.10, 0.80, 0.55, 1 if i % 4 == 1 else -1)
    for i in range(20):
        # Snow stars between them.
        x, y = rng.uniform(0, ratio), rng.uniform(0.55, 0.96)
        for k in range(3):
            a = k * math.pi / 3
            r = 0.028
            c.stroke(np.array([[x - math.cos(a) * r, y - math.sin(a) * r], [x + math.cos(a) * r, y + math.sin(a) * r]]), 0.008)
    return c.done()


def lotus(c, x, y, s, turn=0.0):
    for layer, (n, long_, wide) in enumerate(((7, 0.25, 0.105), (5, 0.19, 0.095), (3, 0.125, 0.075))):
        for i in range(n):
            a = turn + math.pi / 2 + (i - (n - 1) / 2) * (0.46 - 0.05 * layer)
            t = np.linspace(0, 1, 24)
            mid = np.stack([x + np.cos(a) * long_ * s * t, y + np.sin(a) * long_ * s * t + 0.03 * s * layer * 0], 1)
            half = wide * s * 0.5 * np.sin(np.clip(t ** 0.8, 0, 1) * math.pi) ** 0.85
            side = np.array([-math.sin(a), math.cos(a)])
            left, right = mid + side * half[:, None], mid - side * half[:, None]
            c.fill(np.concatenate([left, right[::-1]]), 0.55 + 0.2 * layer)
            c.stroke(left, 0.0095 * s + 0.003)
            c.stroke(right, 0.0095 * s + 0.003)
            c.stroke(mid[3:17], 0.005)


def paint_lotus(width, height):
    c = Cloth(width, height)
    ratio = width / height
    t = np.linspace(0, 1, 400)
    vine = np.stack([t * ratio, 0.30 + 0.13 * np.sin(t * 2 * math.pi * 4)], 1)
    c.stroke(vine, 0.016)
    for i in range(8):
        k = (i + 0.5) / 8
        x = k * ratio
        up = 1 if math.sin(k * 2 * math.pi * 4) > 0 else -1
        y = 0.30 + 0.13 * math.sin(k * 2 * math.pi * 4)
        if i % 2 == 0:
            lotus(c, x, 0.46, 1.45)
            c.stroke(curve((x - 0.18, y), (x - 0.05, 0.34), (x, 0.47), 20), 0.014)
        else:
            c.spiral(x, y + 0.10 * up, 0.10, 1.4, -math.pi / 2 * up, 1, 0.016)
            lotus(c, x + 0.06, 0.62, 0.62, 0.3)
            c.stroke(curve((x + 0.10, y), (x + 0.16, 0.45), (x + 0.06, 0.62), 20), 0.010)
        for s in (-1, 1):
            # Leaves.
            a = 0.9 * s + (0.0 if up > 0 else math.pi)
            q = np.array([x + 0.17 * s, 0.30 - 0.10 * up])
            m = np.linspace(0, 1, 20)
            mid = q + np.stack([np.cos(a) * 0.16 * m, np.sin(a) * 0.16 * m], 1)
            half = 0.045 * np.sin(m ** 0.8 * math.pi)
            side = np.array([-math.sin(a), math.cos(a)])
            c.fill(np.concatenate([mid + side * half[:, None], (mid - side * half[:, None])[::-1]]), 0.5)
            c.stroke(mid + side * half[:, None], 0.008)
            c.stroke(mid - side * half[:, None], 0.008)
            c.stroke(mid, 0.006)
    for i in range(9):
        cloud(c, (i + 0.5) * ratio / 9, 0.09, 0.30, 1 if i % 2 else -1)
    return c.done()


def paint_band(width, height):
    """Narrow ornament for collars, belts and edges."""
    c = Cloth(width, height)
    ratio = width / height
    for y in (0.06, 0.94):
        c.stroke(np.stack([np.linspace(0, ratio, 40), np.full(40, y)], 1), 0.050)
    n = 6
    for i in range(n):
        x = (i + 0.5) * ratio / n
        s = np.linspace(0, 2 * math.pi, 50)
        r = 0.24 + 0.05 * np.cos(s * 4)
        c.fill(np.stack([x + np.cos(s) * r, 0.5 + np.sin(s) * r], 1), 0.7)
        c.stroke(np.stack([x + np.cos(s) * r, 0.5 + np.sin(s) * r], 1), 0.040)
        for k in range(4):
            a = k * math.pi / 2 + math.pi / 4
            flame(c, x, 0.5, 0.20, a - 0.35, 0.075)
        for side in (-1, 1):
            bx = x + side * ratio / n * 0.5
            c.spiral(bx - side * 0.16, 0.68, 0.17, 1.5, math.pi / 2, side, 0.048)
            c.spiral(bx - side * 0.16, 0.32, 0.17, 1.5, -math.pi / 2, -side, 0.048)
    return c.done()


def paint_panel(width, height):
    """The long piece in front, drawn lying: x runs down along it."""
    c = Cloth(width, height)
    ratio = width / height
    for y in (0.055, 0.945):
        c.stroke(np.stack([np.linspace(0, ratio, 40), np.full(40, y)], 1), 0.050)
    for y in (0.125, 0.875):
        c.stroke(np.stack([np.linspace(0, ratio, 40), np.full(40, y)], 1), 0.014)
    n = 5
    for i in range(n):
        x = (i + 0.5) * ratio / n
        for side in (-1, 1):
            c.spiral(x, 0.5 + side * 0.155, 0.125, 1.5, -math.pi / 2 * side, side, 0.040)
            c.spiral(x + 0.19, 0.5 + side * 0.13, 0.090, 1.35, math.pi, -side, 0.032)
            c.spiral(x - 0.19, 0.5 + side * 0.13, 0.090, 1.35, 0, side, 0.032)
            c.stroke(curve((x - 0.30, 0.5), (x - 0.20, 0.5 + side * 0.33), (x, 0.5 + side * 0.31), 24), 0.026)
            c.stroke(curve((x + 0.30, 0.5), (x + 0.20, 0.5 + side * 0.33), (x, 0.5 + side * 0.31), 24), 0.026)
        s = np.array([[x - 0.075, 0.5], [x, 0.56], [x + 0.075, 0.5], [x, 0.44]])
        c.fill(s)
        for a, b in zip(s, np.roll(s, -1, 0)):
            c.stroke(np.stack([np.linspace(a[0], b[0], 5), np.linspace(a[1], b[1], 5)], 1), 0.016)
        if i < n - 1:
            c.stroke(np.array([[x + 0.31, 0.5], [x + ratio / n - 0.31, 0.5]]), 0.020)
    return c.done()


def paint_cloth():
    """All embroidery in one picture. R: thread, G: height, B: silk pattern of the cloth, A: filled parts."""
    n = 1024
    rows = ((paint_dragon, 288), (paint_waves, 224), (paint_lotus, 224), (paint_panel, 160), (paint_band, 128))
    out = np.zeros((n, n, 4), np.float32)
    y = 0
    for paint, high in rows:
        line, area = paint(n, high)
        weave = 0.88 + 0.12 * np.sin(np.arange(n) * 1.9 + np.arange(high)[:, None] * 0.9)
        out[y:y + high, :, 0] = line * weave
        solid = np.maximum(line, area * 0.55)
        out[y:y + high, :, 1] = np.clip(cv2.GaussianBlur(solid, (0, 0), 1.0) * 0.6 + cv2.GaussianBlur(solid, (0, 0), 3.0) * 0.4, 0, 1)
        out[y:y + high, :, 3] = area
        y += high
    assert y == n
    # Tone in tone clouds that every silk has.
    c = Cloth(512, 512)
    for i in range(3):
        for k in range(3):
            cloud(c, (i + 0.5 * (k % 2) + 0.25) / 3, (k + 0.5) / 3, 0.30, 1 if (i + k) % 2 else -1)
    silk = np.tile(c.done()[0], (2, 2))
    out[:, :, 2] = silk
    return out


def main():
    look = Path(sys.argv[1]) if len(sys.argv) > 1 else None
    one_w, two_w = paint_face(True)
    one_m, two_m = paint_face(False)
    pictures = {
        "face1": np.concatenate([one_w, one_m], 1),
        "face2": np.concatenate([two_w, two_m], 1),
        "iris": paint_iris(),
        "hair": paint_hair(),
        "cloth": paint_cloth(),
    }
    with OUT.open("wb") as f:
        f.write(b"TTX1" + struct.pack("<I", len(pictures)))
        for name, p in pictures.items():
            if p.ndim == 3:
                p = p[None]
            b = (np.clip(p, 0, 1) * 255 + 0.5).astype(np.uint8)
            layers, h, w, c = b.shape
            f.write(name.encode().ljust(16, b"\0") + struct.pack("<4I", w, h, layers, c))
            f.write(b[:, ::-1].tobytes())
            if look:
                look.mkdir(parents=True, exist_ok=True)
                for i in range(layers):
                    for ch, part in (("rgb", b[i, :, :, :3]), ("a", b[i, :, :, 3] if c > 3 else None)):
                        if part is not None:
                            cv2.imwrite(str(look / f"{name}{i}-{ch}.png"), part[:, :, ::-1] if part.ndim == 3 else part)
    print(f"{OUT.name}: {OUT.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
