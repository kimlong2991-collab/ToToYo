#!/usr/bin/env python3
"""Paints the coin, the diamond, the knockout skull and the headshot skull of the game.

    python3 tools/build_icons.py app/src/main/assets/pictures/icons.png

One sheet with 2 x 2 squares: coin, diamond / knockout, headshot. All shapes are original: they are made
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


def main(target):
    sheet = np.zeros((CELL * 2, CELL * 2, 4), np.float32)
    for i, (rgb, a) in enumerate((coin(), diamond(), skull(False), skull(True))):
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
        y, x = i // 2 * CELL, i % 2 * CELL
        sheet[y:y + CELL, x:x + CELL] = np.dstack([color, al])
    Image.fromarray((np.clip(sheet, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA").save(target)


if __name__ == "__main__":
    main(sys.argv[1])
