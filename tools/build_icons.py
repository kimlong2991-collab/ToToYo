#!/usr/bin/env python3
"""Paints the coin, the diamond, the knockout signs and the pictures on the buttons of the home screen.

    python3 tools/build_icons.py content/pictures/home.png

One sheet with 4 x 4 squares, in the order of enum Art in render/ui_renderer.h. All shapes are original: they are made
as reliefs, and light falls on them. Needs numpy, OpenCV and Pillow.
"""
import sys

import cv2
import numpy as np
from PIL import Image

N = 768        # painted large, then made smaller
CELL = 256
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
X, Y = (xx + 0.5) / N * 2 - 1, (yy + 0.5) / N * 2 - 1


def smooth(a, b, v):
    t = np.clip((v - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(v, size):
    return cv2.GaussianBlur(v.astype(np.float32), (0, 0), size * N / 2)


def shape(points, move=(0, 0), grow=1.0, turn=0.0, curve=False):
    """A filled outline with smooth edges, 0 to 1."""
    p = np.array(points, np.float32) * grow
    if curve:  # through all points, closed
        n = len(p)
        out = []
        for i in range(n):
            a, b, c, d = p[i - 1], p[i], p[(i + 1) % n], p[(i + 2) % n]
            for t in np.linspace(0, 1, 12, endpoint=False):
                out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
        p = np.array(out, np.float32)
    c, s = np.cos(turn), np.sin(turn)
    p = p @ np.array([[c, s], [-s, c]], np.float32) + np.array(move, np.float32)
    m = np.zeros((N, N), np.uint8)
    cv2.fillPoly(m, [np.round((p + 1) * N / 2 * 16).astype(np.int32)], 255, cv2.LINE_AA, 4)
    return m.astype(np.float32) / 255


def bevel(mask, wide):
    """Height of a cushion: 0 at the edge, 1 from `wide` inwards."""
    d = cv2.distanceTransform((mask > 0.5).astype(np.uint8), cv2.DIST_L2, 5) / (N / 2)
    t = np.clip(d / wide, 0, 1)
    return np.sqrt(1 - (1 - t) ** 2)


def light(height, strong):
    """The direction every point looks to."""
    gx = cv2.Sobel(height.astype(np.float32), cv2.CV_32F, 1, 0, ksize=3) / 8 * N / 2 * strong
    gy = cv2.Sobel(height.astype(np.float32), cv2.CV_32F, 0, 1, ksize=3) / 8 * N / 2 * strong
    n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
    return n / np.linalg.norm(n, axis=-1, keepdims=True)


def ramp(v, stops):
    at = [s[0] for s in stops]
    rgb = [[(s[1] >> k) & 255 for k in (16, 8, 0)] for s in stops]
    return np.stack([np.interp(v, at, [c[k] for c in rgb]) for k in range(3)], -1).astype(np.float32) / 255


def metal(n, stops, shine=0.75):
    """Metal under a bright sky: a band of light above, a dark horizon, warm light from below."""
    up = -n[..., 1] * 0.80 - n[..., 0] * 0.60
    c = ramp(0.5 + 0.5 * up + 0.05 * np.sin(up * 9), stops)
    half = np.array([-0.40, -0.55, 0.74])
    half /= np.linalg.norm(half)
    spot = np.clip(n @ half, 0, 1) ** 40
    return np.clip(c + spot[..., None] * shine, 0, 1)


def over(base, alpha, color, a):
    """Puts a layer on the picture."""
    a = np.clip(a, 0, 1)
    out = a + alpha * (1 - a)
    color = np.broadcast_to(np.asarray(color, np.float32), base.shape)
    rgb = (color * a[..., None] + base * (alpha * (1 - a))[..., None]) / np.maximum(out, 1e-4)[..., None]
    return rgb, out


def star(points, outer, inner, turn=-np.pi / 2):
    return [(np.cos(turn + i * np.pi / points) * (outer if i % 2 == 0 else inner), np.sin(turn + i * np.pi / points) * (outer if i % 2 == 0 else inner)) for i in range(points * 2)]


def glint(rgb, a, x, y, size):
    dx, dy = np.abs(X - x) / size, np.abs(Y - y) / size
    s = np.clip(1.15 - (dx ** 0.5 + dy ** 0.5), 0, 1) ** 1.4 + 0.55 * np.exp(-(dx ** 2 + dy ** 2) * 9)
    s = np.clip(s, 0, 1)
    rgb = rgb + (1 - rgb) * s[..., None]
    return rgb, np.maximum(a, s)


GOLD = [(0.0, 0x6E2E04), (0.20, 0xB8640A), (0.38, 0xF2A41A), (0.52, 0xFFCE3E), (0.70, 0xFFE27A), (0.86, 0xFFF6C8), (1.0, 0xFFFFFF)]
STEEL = [(0.0, 0x1C2438), (0.25, 0x515E7C), (0.45, 0x9AA8C4), (0.62, 0xD6DEEE), (0.80, 0xFFFFFF), (1.0, 0xFFFFFF)]


def coin():
    rgb, a = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.float32)
    # Turned a little to the side, so that its thick edge is seen.
    cx, cy, r, flat = 0.045, -0.02, 0.86, 0.95
    disc = lambda dx, rr: 1 - smooth(rr - 0.006, rr + 0.006, np.hypot((X - cx - dx) / flat, Y - cy))
    edge = np.zeros((N, N), np.float32)
    for k in np.linspace(0, 1, 40):
        edge = np.maximum(edge, disc(-0.115 * k, r))
    grooves = 0.5 + 0.5 * np.sin(np.arcsin(np.clip((Y - cy) / r, -1, 1)) * 58)
    side = ramp(np.clip(0.44 - 0.30 * (Y - cy) + 0.16 * (grooves - 0.5), 0, 1), GOLD) * 0.86
    rgb, a = over(rgb, a, side, edge)
    q = np.hypot((X - cx) / flat, Y - cy)
    h = 0.055 * smooth(r, r - 0.05, q) - 0.050 * smooth(r - 0.10, r - 0.15, q)
    # Pearls along the rim.
    ang = np.arctan2(Y - cy, (X - cx) / flat)
    count = 36
    near = (np.mod(ang / (2 * np.pi) * count, 1) - 0.5) * 2 * np.pi / count * 0.655
    bead = np.hypot(near, q - 0.655)
    h += 0.026 * np.sqrt(np.clip(1 - (bead / 0.034) ** 2, 0, 1))
    h += 0.018 * (smooth(0.590, 0.580, q) - smooth(0.565, 0.555, q))
    # The letter of the game on a star.
    s = shape(star(8, 0.56, 0.40), (cx, cy), 1.0)
    h += 0.012 * bevel(s, 0.03)
    t = shape([(-0.33, -0.36), (0.33, -0.36), (0.33, -0.17), (0.115, -0.17), (0.115, 0.37), (-0.115, 0.37), (-0.115, -0.17), (-0.33, -0.17)], (cx, cy + 0.0), 0.98)
    h += 0.060 * bevel(t, 0.055)
    n = light(blur(h, 0.006), 2.1)
    face = metal(n, GOLD)
    face *= (0.90 + 0.10 * smooth(0.9, -0.9, Y))[..., None]
    low = smooth(r - 0.10, r - 0.15, q) * (1 - np.maximum(s * 0.6, t))
    face *= (1 - 0.10 * low)[..., None] * np.array([1.0, 0.96, 0.80]) ** low[..., None]
    shade = np.clip(blur(t, 0.03) - t, 0, 1)
    face *= (1 - 0.55 * shade)[..., None]
    # A broad reflection across the metal.
    band = np.exp(-((X * 0.75 + Y * 0.66 + 0.30) / 0.10) ** 2) + 0.6 * np.exp(-((X * 0.75 + Y * 0.66 + 0.05) / 0.035) ** 2)
    face = face + (1 - face) * (0.34 * band)[..., None]
    rgb, a = over(rgb, a, np.clip(face, 0, 1), disc(0, r))
    return glint(rgb, a, 0.56, -0.60, 0.40)


def diamond():
    rgb, a = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.float32)
    # A brilliant seen from the side and a little from above. Points of the crown, the girdle and the tip.
    table = [(-0.50, -0.60), (-0.17, -0.70), (0.17, -0.70), (0.50, -0.60), (0.24, -0.47), (-0.24, -0.47)]
    girdle = [(-0.93, -0.24), (-0.60, -0.115), (-0.22, -0.055), (0.22, -0.055), (0.60, -0.115), (0.93, -0.24)]
    tip = (0.0, 0.90)
    back = [(-0.93, -0.24), (-0.72, -0.47), (0.72, -0.47), (0.93, -0.24)]
    facets = [  # corners, color at the top, color at the bottom
        ([table[0], table[1], table[2], table[3], table[4], table[5]], 0xF6FEFF, 0x9FE6FF),
        ([back[0], back[1], table[0]], 0x5FC6FF, 0x2F8FF2), ([back[1], (-0.50, -0.60), table[0]], 0xBFF0FF, 0x7AD2FF),
        ([back[0], table[0], girdle[1]], 0x8CDDFF, 0x3A9DF6), ([table[0], table[5], girdle[1]], 0xDDF8FF, 0x7CD0FF),
        ([table[5], girdle[2], girdle[1]], 0x57B6FF, 0x2478EA), ([table[5], (0, -0.47), girdle[2]], 0xC8F2FF, 0x6CC6FF),
        ([(0, -0.47), girdle[3], girdle[2]], 0xFFFFFF, 0xA8E8FF), ([(0, -0.47), table[4], girdle[3]], 0x74CBFF, 0x3C9CF6),
        ([table[4], girdle[4], girdle[3]], 0xB4ECFF, 0x58B8FF), ([table[4], table[3], girdle[4]], 0x4FA9FA, 0x1F6CE0),
        ([table[3], back[3], girdle[4]], 0x86D8FF, 0x2E8AF0), ([back[2], back[3], table[3]], 0x2F82EC, 0x1A5CD0),
        # Below the girdle, bright and dark in turn.
        ([girdle[0], girdle[1], (-0.40, 0.33)], 0x49AEFF, 0x1D6BE2), ([girdle[0], (-0.40, 0.33), tip], 0x1B5FD6, 0x123FA6),
        ([girdle[1], (-0.17, 0.42), (-0.40, 0.33)], 0xA6E8FF, 0x47A8FA), ([girdle[1], girdle[2], (-0.17, 0.42)], 0x2C7FEE, 0x1A56CC),
        ([(-0.40, 0.33), (-0.17, 0.42), tip], 0x7FD6FF, 0x2B7DEA),
        ([girdle[2], (0, 0.30), (-0.17, 0.42)], 0xD8F7FF, 0x74CCFF), ([girdle[2], girdle[3], (0, 0.30)], 0x67C2FF, 0xEAFCFF),
        ([girdle[3], (0.17, 0.42), (0, 0.30)], 0x3B95F6, 0x1E62D8), ([(-0.17, 0.42), (0, 0.30), (0.17, 0.42), tip], 0xF2FDFF, 0x5DBCFF),
        ([girdle[3], girdle[4], (0.17, 0.42)], 0x9AE2FF, 0x3F9FF8), ([girdle[4], (0.40, 0.33), (0.17, 0.42)], 0x1F66DA, 0x1548B4),
        ([(0.17, 0.42), (0.40, 0.33), tip], 0x3187EE, 0x1546B2), ([girdle[4], girdle[5], (0.40, 0.33)], 0x5CBCFF, 0x226FE2),
        ([girdle[5], (0.40, 0.33), tip], 0x1650C2, 0x0D2F8C)]
    outline = [back[0], back[1], table[0], table[1], table[2], table[3], back[2], back[3], tip]
    whole = shape(outline)
    rim = shape(np.array(outline) * 1.055 + [0, -0.006])
    rgb, a = over(rgb, a, ramp(np.zeros((N, N)), [(0, 0x0B2A86), (1, 0x0B2A86)]), rim)
    rgb, a = over(rgb, a, ramp(np.zeros((N, N)), [(0, 0x3E9CF8), (1, 0x3E9CF8)]), whole)
    lines = np.zeros((N, N), np.float32)
    for corners, top, bottom in facets:
        p = np.array(corners, np.float32)
        lo, hi = p[:, 1].min(), p[:, 1].max()
        color = ramp((Y + 0.25 * X - lo) / (hi - lo + 1e-3), [(0, top), (1, bottom)])
        rgb, a = over(rgb, a, color, shape(corners))
        m = np.zeros((N, N), np.uint8)
        cv2.polylines(m, [np.round((p + 1) * N / 2 * 16).astype(np.int32)], True, 255, 3, cv2.LINE_AA, 4)
        lines = np.maximum(lines, m.astype(np.float32) / 255)
    rgb = rgb + (1 - rgb) * (lines * whole * 0.42)[..., None]
    # Fire: a breath of violet and green inside, light in the middle.
    inside = whole * (1 - lines)
    for x, y, size, c in ((-0.45, 0.05, 0.16, (0.72, 0.45, 1.0)), (0.36, 0.20, 0.13, (0.35, 1.0, 0.92)), (0.12, -0.25, 0.15, (1.0, 0.75, 0.95))):
        g = np.exp(-((X - x) ** 2 + (Y - y) ** 2) / size ** 2) * inside * 0.40
        rgb = rgb * (1 - g[..., None]) + np.array(c) * g[..., None]
    g = np.exp(-(((X) / 0.30) ** 2 + ((Y - 0.12) / 0.34) ** 2)) * whole * 0.30
    rgb = rgb + (1 - rgb) * g[..., None]
    rgb, a = glint(rgb, a, -0.46, -0.50, 0.42)
    return glint(rgb, a, 0.62, -0.10, 0.22)


def skull(head):
    rgb, a = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.float32)
    fire = (1.0, 0.16, 0.10) if not head else (1.0, 0.62, 0.05)
    # Two blades cross behind it.
    blades = np.zeros((N, N), np.float32)
    parts = []
    for side in (-1, 1):
        turn = side * 0.80
        blade = shape([(-0.075, 0.55), (-0.075, -0.92), (0.0, -1.12), (0.075, -0.92), (0.075, 0.55)], (0, 0.06), 0.96, turn)
        guard = shape([(-0.23, 0.50), (-0.20, 0.42), (0.20, 0.42), (0.23, 0.50), (0.20, 0.58), (-0.20, 0.58)], (0, 0.06), 0.96, turn)
        grip = shape([(-0.055, 0.56), (0.055, 0.56), (0.055, 0.90), (0.095, 0.97), (0.0, 1.05), (-0.095, 0.97), (-0.055, 0.90)], (0, 0.06), 0.96, turn)
        parts.append((blade, STEEL, 0.075))
        parts.append((np.maximum(guard, grip), GOLD, 0.05))
        blades = np.maximum(blades, np.maximum(blade, np.maximum(guard, grip)))
    bone = shape([(0.0, -0.80), (0.33, -0.74), (0.55, -0.50), (0.60, -0.18), (0.52, 0.08), (0.49, 0.22), (0.33, 0.31), (0.31, 0.56), (0.16, 0.64), (0.0, 0.65),
                  (-0.16, 0.64), (-0.31, 0.56), (-0.33, 0.31), (-0.49, 0.22), (-0.52, 0.08), (-0.60, -0.18), (-0.55, -0.50), (-0.33, -0.74)], curve=True)
    everything = blades
    rgb, a = over(rgb, a, fire, np.clip(blur(everything, 0.055) * 1.25, 0, 1) * 0.85)
    ink = np.clip(blur(everything, 0.018) * 3.4 - 0.35, 0, 1)
    rgb, a = over(rgb, a, (0.045, 0.02, 0.06), ink)
    for mask, stops, wide in parts:
        rgb, a = over(rgb, a, metal(light(blur(bevel(mask, wide) * wide * 0.8, 0.004), 1.6), stops), mask)
    behind, under = rgb, a
    rgb, a = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.float32)
    rgb, a = over(rgb, a, (0.045, 0.02, 0.06), np.clip(blur(bone, 0.020) * 3.2 - 0.35, 0, 1))
    eyes = nose = np.zeros((N, N), np.float32)
    for side in (-1, 1):
        eye = np.array([(0.10, -0.06), (0.17, -0.19), (0.36, -0.27), (0.455, -0.17), (0.42, 0.01), (0.28, 0.08), (0.14, 0.05)]) * [side, 1]
        eyes = np.maximum(eyes, shape(eye, curve=True))
    nose = shape([(0.0, 0.08), (0.095, 0.25), (0.035, 0.265), (0.0, 0.235), (-0.035, 0.265), (-0.095, 0.25)])
    teeth = np.zeros((N, N), np.float32)
    for x in (-0.20, -0.10, 0.0, 0.10, 0.20):
        teeth = np.maximum(teeth, shape([(x - 0.012, 0.40), (x + 0.012, 0.40), (x + 0.015, 0.70), (x - 0.015, 0.70)]))
    teeth = np.maximum(teeth, shape([(-0.29, 0.385), (0.29, 0.385), (0.29, 0.408), (-0.29, 0.408)]))
    holes = np.maximum(np.maximum(eyes, nose), teeth)
    h = 0.34 * bevel(bone, 0.46)
    h += 0.10 * np.exp(-((np.abs(X) - 0.42) ** 2 / 0.012 + (Y - 0.17) ** 2 / 0.006))     # cheeks
    h += 0.06 * np.exp(-((np.abs(X) - 0.27) ** 2 / 0.03 + (Y + 0.33) ** 2 / 0.004))      # brow
    h -= 0.10 * blur(holes, 0.018)
    n = light(blur(h, 0.012), 1.5)
    lit = np.clip(n @ (np.array([-0.45, -0.62, 0.64]) / np.linalg.norm([-0.45, -0.62, 0.64])), 0, 1)
    stops = [(0.0, 0x3A2A48), (0.35, 0x8E7E9C), (0.62, 0xDCD3DC), (0.82, 0xFFFBF2), (1.0, 0xFFFFFF)] if not head else [(0.0, 0x5E2604), (0.35, 0xB8690E), (0.62, 0xFFC038), (0.84, 0xFFEFA8), (1.0, 0xFFFFFF)]
    face = ramp(lit, stops)
    back = np.clip(n[..., 0] * 0.9 + n[..., 1] * 0.35, 0, 1) ** 2      # light of the fire on the dark side
    face = face * (1 - 0.65 * back[..., None]) + np.array(fire) * 0.65 * back[..., None]
    rgb, a = over(rgb, a, np.clip(face, 0, 1), bone)
    rgb, a = over(rgb, a, (0.07, 0.02, 0.06), holes * bone)
    # Embers in the eyes.
    for side in (-1, 1):
        g = np.exp(-(((X - side * 0.275) / 0.105) ** 2 + ((Y + 0.075) / 0.085) ** 2)) * eyes
        rgb = rgb * (1 - g[..., None]) + np.array(fire) * g[..., None]
        g = np.exp(-(((X - side * 0.275) / 0.042) ** 2 + ((Y + 0.075) / 0.038) ** 2)) * eyes
        rgb = rgb + (1 - rgb) * g[..., None] * 0.9
    if head:
        # A hole in the forehead with cracks.
        hole = shape(star(7, 0.13, 0.055, 0.4), (0.03, -0.50))
        for turn, far in ((-2.3, 0.26), (-0.5, 0.28), (1.2, 0.20), (2.6, 0.24)):
            c, s = np.cos(turn), np.sin(turn)
            hole = np.maximum(hole, shape([(0.03 - s * 0.022, -0.50 + c * 0.022), (0.03 + c * far * 0.6 + s * 0.02, -0.50 + s * far * 0.6 + c * 0.02), (0.03 + c * far, -0.50 + s * far), (0.03 + s * 0.022, -0.50 - c * 0.022)]))
        rgb, a = over(rgb, a, (0.10, 0.02, 0.03), hole * bone)
    # The skull is smaller than its canvas, so that the blades are seen.
    m = np.float32([[0.80, 0, N * 0.10], [0, 0.80, N * 0.085]])
    small = cv2.warpAffine(np.dstack([rgb * a[..., None], a]).astype(np.float32), m, (N, N), flags=cv2.INTER_AREA)
    return over(behind, under, small[..., :3] / np.maximum(small[..., 3:4], 1e-3), small[..., 3])


RED = [(0.0, 0x3E0410), (0.22, 0x8E0A1C), (0.45, 0xDC2430), (0.62, 0xFF5648), (0.80, 0xFFA08C), (1.0, 0xFFF2EA)]
JADE = [(0.0, 0x02302C), (0.22, 0x067062), (0.45, 0x14B492), (0.62, 0x4CE6BC), (0.80, 0xB0FFE4), (1.0, 0xFFFFFF)]
VIOLET = [(0.0, 0x1E0A4E), (0.22, 0x4C22A2), (0.45, 0x8A50EE), (0.62, 0xB68CFF), (0.80, 0xE2D0FF), (1.0, 0xFFFFFF)]
AZURE = [(0.0, 0x06184E), (0.22, 0x0E48A8), (0.45, 0x2C8EF4), (0.62, 0x6CC2FF), (0.80, 0xC4EBFF), (1.0, 0xFFFFFF)]
ROSE = [(0.0, 0x4A0632), (0.22, 0x9E1668), (0.45, 0xF0489E), (0.62, 0xFF8AC4), (0.80, 0xFFD0E8), (1.0, 0xFFFFFF)]
SKIN = [(0.0, 0x5A2C1C), (0.25, 0xA8643E), (0.48, 0xE6A878), (0.66, 0xFFD2AA), (0.84, 0xFFEED8), (1.0, 0xFFFFFF)]


class Paint:
    """Layers of polished relief, one over the other, each with a dark line around it."""

    def __init__(self):
        self.rgb, self.a = np.zeros((N, N, 3), np.float32), np.zeros((N, N), np.float32)

    def put(self, mask, stops, wide=0.10, high=1.0, more=None, line=0.016, shine=0.6):
        ink = np.clip(blur(mask, line) * 3.2 - 0.4, 0, 1)
        self.rgb, self.a = over(self.rgb, self.a, (0.05, 0.03, 0.10), ink * 0.88)
        h = bevel(mask, wide) * wide * 0.85 * high
        if more is not None:
            h = h + more
        face = metal(light(blur(h, 0.006), 1.7), stops, shine)
        face = face * (0.90 + 0.14 * smooth(0.9, -0.9, Y))[..., None]
        self.rgb, self.a = over(self.rgb, self.a, np.clip(face, 0, 1), mask)
        return self

    def shade(self, mask, strength, color=(0.03, 0.01, 0.08)):
        self.rgb = self.rgb * (1 - np.clip(mask, 0, 1) * strength)[..., None] + np.array(color, np.float32) * (np.clip(mask, 0, 1) * strength)[..., None]
        return self

    def glint(self, x, y, size):
        self.rgb, self.a = glint(self.rgb, self.a, x, y, size)
        return self

    def done(self):
        return self.rgb, self.a


def disc(x, y, r, flat=1.0):
    return 1 - smooth(r - 0.008, r + 0.008, np.hypot(X - x, (Y - y) / flat))


def line(points, wide):
    m = np.zeros((N, N), np.uint8)
    cv2.polylines(m, [np.round((np.array(points, np.float32) + 1) * N / 2 * 16).astype(np.int32)], False, 255, int(wide * N / 2), cv2.LINE_AA, 4)
    return m.astype(np.float32) / 255


def small(picture, scale, x, y, turn=0.0):
    rgb, a = picture
    c, s = np.cos(turn) * scale, np.sin(turn) * scale
    m = np.float32([[c, -s, N / 2 * (1 + x) - (c - s) * N / 2], [s, c, N / 2 * (1 + y) - (s + c) * N / 2]])
    out = cv2.warpAffine(np.dstack([rgb * a[..., None], a]).astype(np.float32), m, (N, N), flags=cv2.INTER_AREA)
    return out[..., :3] / np.maximum(out[..., 3:4], 1e-3), out[..., 3]


def shop():
    """A silk bag full of diamonds."""
    p = Paint()
    for x, y, k, turn in ((-0.30, -0.42, 0.42, -0.35), (0.32, -0.44, 0.42, 0.30), (0.0, -0.56, 0.52, 0.0)):
        g = small(diamond(), k, x, y, turn)
        p.rgb, p.a = over(p.rgb, p.a, g[0], g[1])
    bag = shape([(-0.44, -0.20), (0.0, -0.13), (0.44, -0.20), (0.60, 0.10), (0.74, 0.46), (0.62, 0.80), (0.0, 0.90), (-0.62, 0.80), (-0.74, 0.46), (-0.60, 0.10)], curve=True)
    folds = 0.018 * np.sin(np.arctan2(X, Y + 0.55) * 17) * smooth(0.75, -0.15, Y)
    p.put(bag, VIOLET, 0.42, 0.95, folds)
    neck = shape([(-0.52, -0.33), (-0.20, -0.25), (0.20, -0.25), (0.52, -0.33), (0.47, -0.12), (0.0, -0.04), (-0.47, -0.12)], curve=True)
    p.put(neck, GOLD, 0.07, 1.0, 0.010 * np.sin(X * 46))
    p.put(disc(0, 0.40, 0.27), GOLD, 0.07)
    p.put(shape([(0, 0.17), (0.19, 0.38), (0, 0.63), (-0.19, 0.38)]), AZURE, 0.12, 1.2)
    return p.glint(-0.42, 0.10, 0.34).glint(0.05, -0.74, 0.30).done()


def lucky():
    """A golden star on a wheel of fortune."""
    p = Paint()
    p.put(disc(0, 0, 0.90), GOLD, 0.07)
    ang = np.arctan2(Y, X)
    part = np.floor(np.mod(ang + np.pi / 8, 2 * np.pi) / (np.pi / 4)).astype(int) % 2
    field = disc(0, 0, 0.76)
    p.put(field * (part == 0), RED, 0.05, 0.6, line=0.004)
    p.put(field * (part == 1), VIOLET, 0.05, 0.6, line=0.004)
    for k in range(16):
        a = k * np.pi / 8
        p.put(disc(np.cos(a) * 0.83, np.sin(a) * 0.83, 0.042), [(0, 0xFFD060), (0.6, 0xFFF6C0), (1, 0xFFFFFF)], 0.04, line=0.004)
    p.shade(blur(shape(star(5, 0.72, 0.31)), 0.05), 0.55)
    s = shape(star(5, 0.70, 0.30))
    a = np.mod(ang + np.pi / 2, 2 * np.pi / 5)
    ridge = 0.16 * (1 - np.abs(a / (np.pi / 5) - 1)) * bevel(s, 0.3)
    p.put(s, GOLD, 0.24, 0.8, ridge * 0.5, line=0.020, shine=0.9)
    return p.glint(-0.20, -0.36, 0.46).glint(0.62, 0.40, 0.24).done()


def events():
    """A festival drum with a banner of silk."""
    p = Paint()
    for side in (-1, 1):
        p.put(shape(np.array([(0.35, 0.05), (0.92, 0.16), (0.76, 0.48), (0.95, 0.80), (0.60, 0.74), (0.30, 0.55)]) * [side, 1]), ROSE, 0.10, 1.0, 0.014 * np.sin(X * 22 + 1))
    body = shape([(-0.50, -0.42), (-0.62, 0.05), (-0.50, 0.52), (0.0, 0.70), (0.50, 0.52), (0.62, 0.05), (0.50, -0.42)], curve=True)
    p.put(body, RED, 0.36, 1.0)
    p.shade((np.mod(np.arctan2(X, 2.4) * 11, 1) < 0.10) * body * (Y > -0.25), 0.35)
    for y, w in ((-0.10, 0.60), (0.40, 0.55)):
        band = shape([(-w, y - 0.055), (0, y + 0.10), (w, y - 0.055), (w, y + 0.05), (0, y + 0.21), (-w, y + 0.05)], curve=True) * body
        p.put(band, GOLD, 0.05, line=0.008)
    p.put(disc(0, -0.42, 0.56, 0.46), GOLD, 0.06)
    p.put(disc(0, -0.43, 0.45, 0.44), [(0, 0xB08050), (0.35, 0xE8C898), (0.7, 0xFFF2DC), (1, 0xFFFFFF)], 0.30, 0.25)
    p.put(shape(np.array(star(8, 0.17, 0.10)) * [1, 0.45], (0, -0.43)), RED, 0.05, line=0.004)
    for side in (-1, 1):
        stick = line([(side * 0.16, -0.60), (side * 0.74, -0.90)], 0.085)
        p.put(stick, GOLD, 0.04)
        p.put(disc(side * 0.15, -0.60, 0.095), RED, 0.09)
    return p.glint(-0.34, -0.10, 0.34).glint(0.44, -0.52, 0.28).done()


def gift():
    p = Paint()
    p.put(shape([(-0.62, -0.10), (0.62, -0.10), (0.56, 0.84), (-0.56, 0.84)]), RED, 0.11, 0.8)
    p.put(shape([(-0.14, -0.10), (0.14, -0.10), (0.13, 0.84), (-0.13, 0.84)]), GOLD, 0.05, line=0.008)
    p.shade(np.exp(-((Y + 0.02) / 0.09) ** 2) * (np.abs(X) < 0.60) * (Y > -0.08), 0.5)
    p.put(shape([(-0.76, -0.36), (0.76, -0.36), (0.72, -0.04), (-0.72, -0.04)]), RED, 0.09)
    p.put(shape([(-0.17, -0.36), (0.17, -0.36), (0.16, -0.04), (-0.16, -0.04)]), GOLD, 0.05, line=0.008)
    for side in (-1, 1):
        loop = shape(np.array([(0.02, -0.38), (0.18, -0.78), (0.50, -0.94), (0.72, -0.76), (0.56, -0.48), (0.24, -0.36)]) * [side, 1], curve=True)
        p.put(loop, GOLD, 0.12)
        hole = shape(np.array([(0.18, -0.48), (0.30, -0.68), (0.49, -0.77), (0.55, -0.67), (0.42, -0.53)]) * [side, 1], curve=True)
        p.shade(hole, 0.72, (0.36, 0.13, 0.02))
    p.put(disc(0, -0.42, 0.15), GOLD, 0.12, 1.1)
    return p.glint(-0.46, 0.16, 0.36).glint(0.50, -0.86, 0.28).done()


def swords(p, size=1.0, low=0.0):
    for side in (-1, 1):
        turn = side * 0.80
        put = lambda q, stops, wide: p.put(shape(q, (0, low), size, turn), stops, wide)
        put([(-0.085, 0.55), (-0.085, -0.92), (0.0, -1.14), (0.085, -0.92), (0.085, 0.55)], STEEL, 0.085)
        put([(-0.055, 0.56), (0.055, 0.56), (0.055, 0.90), (0.10, 0.98), (0.0, 1.07), (-0.10, 0.98), (-0.055, 0.90)], GOLD, 0.05)
        put([(-0.27, 0.52), (-0.21, 0.41), (0.21, 0.41), (0.27, 0.52), (0.20, 0.60), (-0.20, 0.60)], GOLD, 0.06)


def armory():
    p = Paint()
    swords(p, 0.98)
    shield = [(0.0, -0.62), (0.26, -0.50), (0.54, -0.50), (0.56, 0.05), (0.38, 0.46), (0.0, 0.76), (-0.38, 0.46), (-0.56, 0.05), (-0.54, -0.50), (-0.26, -0.50)]
    p.shade(blur(shape(shield), 0.05), 0.4)
    p.put(shape(shield), GOLD, 0.09)
    p.put(shape(shield, (0, 0.012), 0.80), JADE, 0.22, 0.8)
    p.shade((np.abs(X) < 0.012) * shape(shield, (0, 0.012), 0.78), 0.4)
    for k in range(-2, 3):  # a lotus
        p.put(shape([(-0.07, 0.0), (0.0, 0.06), (0.07, 0.0), (0.10, -0.22), (0.0, -0.44), (-0.10, -0.22)], (0, 0.20), 1.0, k * 0.52), GOLD, 0.06, line=0.007)
    return p.glint(-0.30, -0.32, 0.34).glint(0.76, -0.72, 0.26).done()


def person(p, x, y, size, cloth):
    q = lambda pts, curve=True: shape(np.array(pts) * size + [x, y], curve=curve)
    p.put(q([(0.0, -0.02), (0.34, 0.06), (0.60, 0.30), (0.66, 0.74), (0.0, 0.86), (-0.66, 0.74), (-0.60, 0.30), (-0.34, 0.06)]), cloth, 0.26 * size)
    p.put(q([(-0.20, 0.0), (0.0, 0.30), (0.20, 0.0), (0.30, 0.06), (0.0, 0.50), (-0.30, 0.06)], False), GOLD, 0.05 * size, line=0.008)
    p.put(q([(0, -0.88), (0.30, -0.78), (0.38, -0.48), (0.30, -0.14), (0.0, 0.0), (-0.30, -0.14), (-0.38, -0.48), (-0.30, -0.78)]), SKIN, 0.30 * size)
    hair = [(0.0, -0.98), (0.36, -0.86), (0.46, -0.48), (0.40, -0.20), (0.33, -0.46), (0.10, -0.62), (-0.18, -0.50), (-0.34, -0.42), (-0.40, -0.18), (-0.47, -0.50), (-0.36, -0.86)]
    p.put(q(hair), [(0.0, 0x0C0A20), (0.4, 0x2C2650), (0.7, 0x6A5EA0), (1.0, 0xE8E0FF)], 0.12 * size)
    p.put(q([(-0.20, -0.96), (-0.12, -1.10), (-0.05, -0.99), (0.0, -1.18), (0.05, -0.99), (0.12, -1.10), (0.20, -0.96), (0.0, -0.89)], False), GOLD, 0.05 * size, line=0.008)


def friends():
    p = Paint()
    person(p, -0.42, 0.06, 0.66, ROSE)
    person(p, 0.42, 0.06, 0.66, JADE)
    p.shade(blur(disc(0, 0.25, 0.56), 0.08), 0.35)
    person(p, 0.0, 0.20, 0.80, AZURE)
    return p.glint(-0.62, -0.40, 0.26).glint(0.28, 0.44, 0.26).done()


def wardrobe():
    """A silk robe with golden shoulders."""
    p = Paint()
    for side in (-1, 1):
        p.put(shape(np.array([(0.20, -0.56), (0.48, -0.44), (0.90, 0.24), (0.66, 0.44), (0.36, 0.02)]) * [side, 1], curve=True), VIOLET, 0.16, 1.0, 0.012 * np.sin((X * side + Y * 0.6) * 30))
        p.put(shape(np.array([(0.92, 0.16), (0.96, 0.27), (0.68, 0.50), (0.60, 0.38)]) * [side, 1]), GOLD, 0.05)
    robe = shape([(-0.26, -0.60), (0.26, -0.60), (0.44, -0.40), (0.36, 0.06), (0.62, 0.84), (0.22, 0.92), (-0.22, 0.92), (-0.62, 0.84), (-0.36, 0.06), (-0.44, -0.40)], curve=True)
    p.put(robe, VIOLET, 0.24, 0.9, 0.016 * np.sin(np.arctan2(X, Y + 0.7) * 34) * smooth(0.05, 0.4, Y))
    p.put(shape([(-0.10, 0.10), (0.10, 0.10), (0.20, 0.92), (-0.20, 0.92)]), RED, 0.08)
    p.put(line([(-0.26, -0.60), (0.06, 0.06)], 0.10) * robe, GOLD, 0.05)
    p.put(line([(0.26, -0.60), (-0.06, 0.06)], 0.10) * robe, GOLD, 0.05)
    p.put(shape([(-0.38, 0.0), (0.38, 0.0), (0.40, 0.17), (-0.40, 0.17)]), GOLD, 0.05)
    p.put(shape([(0, -0.06), (0.13, 0.085), (0, 0.23), (-0.13, 0.085)]), JADE, 0.09, 1.2)
    for side in (-1, 1):
        p.put(shape(np.array([(0.24, -0.60), (0.52, -0.72), (0.76, -0.50), (0.66, -0.20), (0.44, -0.30)]) * [side, 1], curve=True), GOLD, 0.13, 1.1)
    return p.glint(-0.52, -0.50, 0.34).glint(0.30, 0.52, 0.24).done()


def ship():
    """The sailing ship that takes everybody to the island."""
    p = Paint()
    p.put(line([(-0.02, 0.44), (-0.02, -0.94)], 0.06), GOLD, 0.03)
    p.put(shape([(0.03, -0.88), (0.34, -0.60), (0.50, -0.14), (0.44, 0.26), (0.03, 0.30)], curve=True), RED, 0.24, 0.9, 0.022 * np.sin(Y * 21))
    p.put(shape([(-0.08, -0.72), (-0.08, 0.28), (-0.66, 0.24), (-0.46, -0.16)], curve=True), RED, 0.20, 0.9, 0.022 * np.sin(Y * 21))
    p.put(disc(0.23, -0.16, 0.13), GOLD, 0.05, line=0.008)
    p.put(shape([(-0.86, 0.26), (-0.60, 0.40), (0.50, 0.40), (0.74, 0.20), (0.94, -0.10), (0.92, 0.32), (0.60, 0.72), (0.0, 0.82), (-0.58, 0.70), (-0.82, 0.46)], curve=True), GOLD, 0.18, 1.0, 0.012 * np.sin(Y * 60))
    p.put(shape([(-0.72, 0.50), (0.62, 0.50), (0.48, 0.66), (-0.52, 0.66)], curve=True), RED, 0.06, line=0.008)
    return p.glint(0.30, -0.52, 0.34).glint(-0.56, 0.44, 0.22).done()


def main(target):
    sheet = np.zeros((CELL * 4, CELL * 4, 4), np.float32)
    for i, (rgb, a) in enumerate((coin(), diamond(), skull(False), skull(True), shop(), lucky(), events(), gift(), armory(), friends(), wardrobe(), ship())):
        # Nothing may touch the border of a square.
        fade = smooth(1.0, 0.955, np.maximum(np.abs(X), np.abs(Y)))
        a = np.clip(a, 0, 1).astype(np.float32) * fade
        rgb = np.clip(rgb, 0, 1).astype(np.float32)
        # Colors run on where nothing is seen, so small copies get no dark edge.
        wide = np.stack([blur(rgb[..., k] * a, 0.03) for k in range(3)], -1) / np.maximum(blur(a, 0.03), 1e-3)[..., None]
        rgb = np.where(a[..., None] > 0.02, rgb, np.clip(wide, 0, 1))
        pre = cv2.resize(np.dstack([rgb * a[..., None], a]), (CELL, CELL), interpolation=cv2.INTER_AREA)
        flat = cv2.resize(rgb, (CELL, CELL), interpolation=cv2.INTER_AREA)
        al = pre[..., 3:4]
        color = np.where(al > 0.02, pre[..., :3] / np.maximum(al, 1e-3), flat)
        y, x = i // 4 * CELL, i % 4 * CELL
        sheet[y:y + CELL, x:x + CELL] = np.dstack([color, al])
    Image.fromarray((np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(target)


if __name__ == "__main__":
    main(sys.argv[1])
