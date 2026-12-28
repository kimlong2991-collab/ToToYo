#!/usr/bin/env python3
"""Turns a dense 3D figure without bones into the female character of the game.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/rig_angel.py figure.glb ./simplify app/src/main/assets/characters/female.glb

It makes three lighter forms (near, others, far away), puts the bones of the game into the body,
decides how much every point follows each bone, bends the fingers around a grip and paints a longer
top and shorts. Needs numpy, scipy, OpenCV and Pillow. Joint names start with "totoyo." so that the
game moves them with its own animation.
"""
import io
import json
import os
import struct
import subprocess
import sys
import tempfile

import cv2
import numpy as np
import scipy.sparse as sparse
from PIL import Image
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

BONES = """hips chest head upperArmLeft upperArmRight forearmLeft forearmRight thighLeft thighRight shinLeft
shinRight footLeft footRight skirtFrontLeft0 skirtFrontRight0 skirtBackLeft0 skirtBackRight0 skirtFrontLeft1
skirtFrontRight1 skirtBackLeft1 skirtBackRight1""".split()
B = {name: i for i, name in enumerate(BONES)}
UPPER, GRIP = 0.27, 0.300         # lengths of the arm in the game: to the elbow, on to the fist
FORMS = ((36000, ""), (9000, "_LOD1"), (2600, "_LOD2"))
DEPTH = 0.12                      # of the middle of the body in the file
SHOULDER, ELBOW, FIST = (0.146, 1.350, -0.020), (0.186, 1.100, -0.015), (0.203, 0.848, 0.000)
HIP, KNEE, ANKLE = (0.085, 0.900, 0.015), (0.092, 0.500, -0.010), (0.077, 0.095, -0.015)


def ramp(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(1e-12, np.linalg.norm(v, axis=-1, keepdims=True))


def frame(origin, x, y, z):
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, origin
    return m


def moved(x, y, z, size=1.0):
    return frame((x, y, z), (size, 0, 0), (0, size, 0), (0, 0, size))


def to_segment(p, a, b):
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * (b - a)), axis=1), t


def load(path):
    data = open(path, "rb").read()
    n = struct.unpack("<I", data[12:16])[0]
    tree = json.loads(data[20:20 + n])
    start = 28 + n

    def numbers(index, width):
        a = tree["accessors"][index]
        v = tree["bufferViews"][a["bufferView"]]
        kind = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]
        at = start + v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(data, kind, a["count"] * width, at).reshape(-1, width).astype("i8" if width == 1 else "f8")

    def picture(texture):
        v = tree["bufferViews"][tree["images"][tree["textures"][texture["index"]]["source"]]["bufferView"]]
        return np.array(Image.open(io.BytesIO(data[start + v.get("byteOffset", 0):][:v["byteLength"]])).convert("RGB"))

    p = tree["meshes"][0]["primitives"][0]
    a, m = p["attributes"], tree["materials"][p["material"]]
    return (numbers(a["POSITION"], 3), numbers(a["NORMAL"], 3), numbers(a["TEXCOORD_0"], 2), numbers(p["indices"], 1).reshape(-1, 3),
            picture(m["pbrMetallicRoughness"]["baseColorTexture"]), picture(m["normalTexture"]))


def parts_of(P, F):
    """The part of every point: 0 body, 1 arm, 2 and 3 legs, 4 tail, 5 skirt, 6 wings."""
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    normal = np.zeros_like(P)
    face = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    for k in range(3):
        np.add.at(normal, F[:, k], face)
    outward = unit(normal)[:, 0] * np.sign(P[:, 0])
    # The inside of a sleeve looks to the body, the side of the body looks away from it.
    border = np.interp(y, [0.74, 0.86, 0.90, 0.94, 0.98, 1.02, 1.06, 1.10, 1.14, 1.18, 1.26, 1.34, 1.38],
                       [0.168, 0.172, 0.172, 0.170, 0.172, 0.158, 0.140, 0.126, 0.118, 0.128, 0.134, 0.132, 0.150])
    inner = np.interp(y, [0.88, 0.98, 1.02, 1.06, 1.10, 1.14, 1.20, 1.24], [0.160, 0.152, 0.140, 0.120, 0.106, 0.096, 0.104, 0.128])
    arm = ((x > border) | (x > inner) & (outward < -0.25) & (y > 0.88) & (y < 1.24) & (z < 0.065)) & (y > 0.74) & (y < 1.39) & (z > -0.092)
    arm &= ~((x < border + 0.018) & (outward > 0.35) & (y > 0.88) & (y < 1.21))
    wing = (z < -0.090) & (y > 1.12) & (y < 1.49) & (x > 0.035)
    tail = (y < 1.055) & (y > 0.33) & ((z < np.interp(y, [0.80, 0.90], [-0.082, -0.105])) | (y < 0.60) & (x > 0.150)) & ~arm
    middle = np.interp(y, [0.10, 0.50, 0.90], [ANKLE[0], KNEE[0], HIP[0]])
    behind = np.interp(y, [0.10, 0.36, 0.50, 0.75, 0.90], [-0.015, -0.020, -0.012, 0.030, 0.030])
    leg = ~arm & ~tail & ((y < 0.850) | (y < 0.93) & (np.hypot(x - middle, z - behind) < 0.074))
    skirt = ~arm & ~tail & ~leg & (y < 1.03)
    part = np.select([wing, tail, arm, leg, skirt], [6, 4, 1, 2 + (P[:, 0] < 0), 5], 0)
    # Single points between others of one part belong to them.
    edges = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    for _ in range(6):
        votes = np.zeros((len(P), 7))
        np.add.at(votes, (edges[:, 0], part[edges[:, 1]]), 1)
        np.add.at(votes, (edges[:, 1], part[edges[:, 0]]), 1)
        votes[np.arange(len(P)), part] += 1.5
        part = votes.argmax(1)
    return part


def cut(P, F, part):
    """Opens the figure where parts only touch, takes loose crumbs away and closes the holes."""
    a = part[F]
    y = P[F][:, :, 1].mean(1)
    has = lambda *names: np.isin(a, names).any(1)
    wrong = has(1) & has(0, 2, 3, 4, 5, 6) & (y < 1.24)      # arms
    wrong |= has(2, 3) & has(4, 5) & (y < 0.93)               # skirt and tail over the legs
    wrong |= has(2) & has(3) & (y < 0.80)
    wrong |= has(4) & has(5) & (y < 0.96) | has(6) & has(1)
    return close(P, F[~wrong], part, 1500)


def close(P, F, part, least):
    """Takes crumbs of fewer triangles than least away and closes all holes."""
    label = connected_components(sparse.coo_matrix((np.ones(2 * len(F)), (np.r_[F[:, 0], F[:, 1]], np.r_[F[:, 1], F[:, 2]])), (len(P), len(P))), False)[1][F[:, 0]]
    count = np.bincount(label)
    F = F[count[label] > least]
    print("pieces:", sorted(count[count > least].tolist(), reverse=True))
    ways = {}
    for f in F:
        for i, j in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            ways[(i, j)] = True
    follow_ = {}
    for i, j in ways:
        if (j, i) not in ways:
            follow_[j] = i
    # Smooth lines along the cuts.
    P = P.copy()
    here = np.array(list(follow_))
    after = np.array([follow_[i] for i in here])
    ahead = dict(zip(after.tolist(), here.tolist()))
    keep = np.array([i in ahead for i in here.tolist()])
    here, after = here[keep], after[keep]
    first = np.array([ahead[i] for i in here.tolist()])
    for _ in range(25):
        P[here] = 0.5 * P[here] + 0.25 * (P[after] + P[first])
    P, part, extra, seen = list(P), list(part), [], set()
    for start in list(follow_):
        loop, at = [], start
        while at in follow_ and at not in seen:
            seen.add(at)
            loop.append(at)
            at = follow_[at]
        if len(loop) < 3:
            continue
        # Rings that shrink to the middle, so the cover is smooth.
        middle = np.mean([P[i] for i in loop], axis=0)
        ring = loop
        for share in (0.6, 0.25):
            new = list(range(len(P), len(P) + len(loop)))
            P += [middle + (P[i] - middle) * share for i in loop]
            part += [part[i] for i in loop]
            for k in range(len(loop)):
                m = (k + 1) % len(loop)
                extra += [(ring[k], ring[m], new[m]), (ring[k], new[m], new[k])]
            ring = new
        P.append(middle)
        part.append(part[loop[0]])
        extra += [(ring[k], ring[(k + 1) % len(loop)], len(P) - 1) for k in range(len(loop))]
    print("closed holes with", len(extra), "triangles")
    return np.array(P), np.vstack([F, np.array(extra, int)]) if extra else F, np.array(part)


def face_picture():
    """The face as seen from the front: 13 cm to each side, from 1.40 to 1.66 m. Color and cover."""
    big = 2600
    unit_ = big / 0.26
    at = lambda x, y: ((x + 0.13) * unit_, (1.66 - y) * unit_)
    skin = np.zeros((big, big, 3), np.float32) + (252, 229, 220)

    def soft(points, tone, amount, blur, target):
        m = np.zeros((big, big), np.float32)
        cv2.fillPoly(m, [np.array([at(*q) for q in points], np.int32)], 1.0)
        if blur:
            m = cv2.GaussianBlur(m, (0, 0), blur * unit_)
        m = m[..., None] * amount
        return target * (1 - m) + np.array(tone, np.float32) * m

    def oval(x, y, a, b, turn=0.0, part=(0, 2 * np.pi)):
        t = np.linspace(*part, 60)
        px, py = a * np.cos(t), b * np.sin(t)
        return np.column_stack([x + px * np.cos(turn) - py * np.sin(turn), y + px * np.sin(turn) + py * np.cos(turn)])

    picture = skin
    for sign in (-1, 1):
        picture = soft(oval(0.041 * sign, 1.503, 0.014, 0.008), (250, 176, 170), 0.55, 0.0045, picture)
        picture = soft(oval(0.052 * sign, 1.475, 0.010, 0.035, 0.5 * sign), (232, 190, 188), 0.45, 0.006, picture)
    picture = soft([(-0.07, 1.565), (0.07, 1.565), (0.07, 1.553), (-0.07, 1.553)], (214, 178, 184), 0.75, 0.005, picture)
    # Nose and mouth: only a hint.
    picture = soft(oval(0.004, 1.4885, 0.0042, 0.0013), (206, 138, 134), 0.70, 0.0009, picture)
    picture = soft(oval(0.004, 1.4985, 0.0022, 0.0055), (255, 246, 240), 0.80, 0.0016, picture)
    picture = soft(oval(0.004, 1.4655, 0.0105, 0.0032), (236, 128, 134), 0.75, 0.0010, picture)
    lips = [(0.004 + x, 1.4668 - 0.0010 * np.cos(x * 330) + 0.0016 * (abs(x) / 0.0125) ** 2) for x in np.linspace(-0.0125, 0.0125, 30)]
    picture = soft(lips + [(x, y - 0.0007) for x, y in lips[::-1]], (168, 62, 76), 0.95, 0.0002, picture)
    picture = soft(oval(0.004, 1.4632, 0.0045, 0.0009), (255, 214, 214), 0.7, 0.0007, picture)
    for sign in (-1, 1):
        x, y = 0.0355 * sign + 0.002, 1.5315
        # u goes from the nose (-1) to the temple (1).
        spot = lambda u, v: (x + sign * u * 0.0185, y + v * 0.0125)
        upper = [spot(u, 0.98 * (1 - abs(u + 0.05) ** 2.3) + 0.16 * u) for u in np.linspace(-1, 1, 40)]
        lower = [spot(u, -0.80 * (1 - abs(u - 0.10) ** 2.6) + 0.16 * u) for u in np.linspace(-1, 1, 40)]
        eye = upper + lower[::-1]
        inside = np.zeros((big, big), np.uint8)
        cv2.fillPoly(inside, [np.array([at(*q) for q in eye], np.int32)], 255)
        ball = np.zeros((big, big, 3), np.float32) + (250, 250, 255)
        ball = soft([(a, b + 0.002) for a, b in upper] + [(a, b - 0.0045) for a, b in upper[::-1]], (150, 156, 190), 0.75, 0.0012, ball)
        ix, iy = x - 0.0004 * sign, y + 0.0002
        ball = soft(oval(ix, iy, 0.0094, 0.0112), (22, 44, 104), 1.0, 0.0002, ball)
        ball = soft(oval(ix, iy, 0.0084, 0.0102), (46, 120, 220), 1.0, 0.0003, ball)
        ball = soft(oval(ix, iy - 0.0050, 0.0066, 0.0046), (134, 226, 255), 0.95, 0.0014, ball)
        ball = soft(oval(ix, iy + 0.0056, 0.0088, 0.0050), (20, 46, 118), 0.85, 0.0014, ball)
        ball = soft(oval(ix, iy, 0.0036, 0.0046), (10, 18, 48), 1.0, 0.0003, ball)
        ball = soft(oval(ix - 0.0032, iy + 0.0042, 0.0028, 0.0030), (255, 255, 255), 1.0, 0.0002, ball)
        ball = soft(oval(ix + 0.0034, iy - 0.0044, 0.0014, 0.0015), (255, 255, 255), 0.95, 0.0002, ball)
        m = cv2.GaussianBlur(inside, (0, 0), 1.6)[..., None] / 255.0
        picture = picture * (1 - m) + ball * m
        # Lashes: a thick line above that gets wider to the temple, and a thin one below.
        thick = [0.0010 + 0.0021 * (k / 39) ** 1.2 for k in range(40)]
        line = upper + [spot(1.24, 0.42)] + [(a, b + t) for (a, b), t in zip(upper[::-1], thick[::-1])]
        picture = soft(line, (34, 26, 44), 1.0, 0.0002, picture)
        for u, v, length in ((0.62, 0.72, 0.30), (0.86, 0.46, 0.34)):
            picture = soft([spot(u - 0.07, v), spot(u + 0.07, v - 0.06), spot(u + 0.30, v + length + 0.12)], (34, 26, 44), 1.0, 0.0002, picture)
        low = lower[14:]
        picture = soft(low + [(a, b - 0.0007) for a, b in low[::-1]], (96, 62, 78), 0.80, 0.0002, picture)
        fold = [(a, b + 0.0050) for a, b in upper[5:36]]
        picture = soft(fold + [(a, b + 0.0006) for a, b in fold[::-1]], (178, 116, 118), 0.75, 0.0003, picture)
        brow = [spot(u, 1.72 + 0.20 * np.sin((u + 1) * 1.6) - 0.05 * u) for u in np.linspace(-0.95, 1.05, 24)]
        picture = soft(brow + [(a, b + 0.0014 * np.sin(np.pi * (0.15 + 0.80 * k / 23))) for k, (a, b) in reversed(list(enumerate(brow)))], (150, 142, 160), 0.85, 0.0004, picture)
    cover = np.zeros((big, big), np.float32)
    outline = [(0.062, 1.5545), (0.0655, 1.530), (0.0625, 1.510), (0.0555, 1.490), (0.0430, 1.470), (0.0290, 1.4555), (0.012, 1.4435)]
    outline = [(-0.060, 1.5545), (-0.0635, 1.530), (-0.0605, 1.510), (-0.0535, 1.490), (-0.0410, 1.470), (-0.0270, 1.4555), (-0.010, 1.4435)] + outline[::-1]
    cv2.fillPoly(cover, [np.array([at(*q) for q in outline], np.int32)], 1.0)
    cover = cv2.GaussianBlur(cover, (0, 0), 0.0012 * unit_)
    return np.clip(picture, 0, 255), cover


def paint_face(P, UV, F, part, color, relief):
    high, wide = color.shape[:2]
    front = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]])
    middle = P[F].mean(1)
    f = F[(part[F] == 0).all(1) & (middle[:, 1] > 1.435) & (middle[:, 1] < 1.57) & (middle[:, 2] > 0.030) & (np.abs(middle[:, 0]) < 0.08) & (unit(front)[:, 2] > 0.05)]
    # For each pixel of the picture: where on the face it is.
    where = np.zeros((high, wide, 2), np.float32)
    known = np.zeros((high, wide), np.uint8)
    for s in np.random.default_rng(1).dirichlet((0.8, 0.8, 0.8), 220):
        t = ((UV[f] * s[None, :, None]).sum(1) * (wide, high)).astype(int)
        ok = (t >= 0).all(1) & (t[:, 0] < wide) & (t[:, 1] < high)
        where[t[ok, 1], t[ok, 0]] = (P[f][ok] * s[None, :, None]).sum(1)[:, :2]
        known[t[ok, 1], t[ok, 0]] = 1
    for _ in range(3):
        wider = cv2.dilate(known, np.ones((3, 3), np.uint8))
        total, number = cv2.blur(where * known[..., None], (3, 3)), cv2.blur(known.astype(np.float32), (3, 3))
        new = (wider == 1) & (known == 0)
        where[new] = total[new] / number[new][:, None]
        known = wider
    picture, cover = face_picture()
    mx = ((where[..., 0] + 0.13) / 0.26 * picture.shape[1]).astype(np.float32)
    my = ((1.66 - where[..., 1]) / 0.26 * picture.shape[0]).astype(np.float32)
    small = cv2.GaussianBlur(picture.astype(np.float32), (0, 0), 1.5)
    seen = cv2.remap(small, mx, my, cv2.INTER_LINEAR)
    m = (cv2.remap(cover, mx, my, cv2.INTER_LINEAR) * known)[..., None]
    color = (color * (1 - m) + seen * m).astype(np.uint8)
    relief = (relief * (1 - m) + np.array((128, 128, 255)) * m).astype(np.uint8)
    return color, relief


def paint(P, UV, F, color, part):
    """A longer top, shorts under the skirt, equal stockings, and clearer colors."""
    high, wide = color.shape[:2]
    torso, legs = part == 0, (part == 2) | (part == 3)
    y = P[:, 1]
    pixels = (UV * (wide, high)).astype(np.int32)
    value = color.astype(np.float32) / 255
    seen = value[np.clip(pixels[:, 1], 0, high - 1), np.clip(pixels[:, 0], 0, wide - 1)]
    warm = cv2.GaussianBlur((seen[:, 0] - seen[:, 2])[:, None].astype(np.float32), (1, 1), 0)[:, 0]

    def mask(points):
        m = np.zeros((high, wide), np.uint8)
        for f in F[points[F].sum(1) >= 2]:
            cv2.fillConvexPoly(m, pixels[f], 255)
        m = cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((9, 9), np.uint8))
        return (cv2.GaussianBlur(cv2.dilate(m, np.ones((3, 3), np.uint8)), (5, 5), 0) / 255.0)[..., None]

    light = value.mean(2, keepdims=True)
    before = value.copy()
    # Clearer: whites become white, dark things stay dark.
    value = np.clip(value * 1.22 - 0.02, 0, 1) ** 0.92
    middle = value.mean(2, keepdims=True)
    value = np.clip(middle + (value - middle) * 1.30, 0, 1)

    def cloth(points, tone, contrast, darkest=0.45, plain=False):
        nonlocal value
        m = mask(points)
        if plain:  # leaves strong colors as they are
            m = m * (1 - ramp(0.13, 0.24, before.max(2) - before.min(2)))[..., None]
        usual = max(0.05, float(np.median(light[m > 0.5])))
        shade = np.clip(1 + contrast * (light / usual - 1), darkest, 1.6)
        value = value * (1 - m) + np.clip(np.array(tone) / 255 * shade, 0, 1) * m

    white = (236, 237, 246)
    cloth((part == 1) & (y > 0.895) & (y < 1.275), white, 0.80, 0.12, True)
    cloth((part == 6) | (part == 4), white, 0.75, 0.20, True)
    cloth((part == 5) & (y > 0.84) & (y < 1.03), white, 0.95, 0.08, True)
    cloth((torso) & (y > 1.185) & (y < 1.300) & (warm < 0.075), white, 0.85, 0.12, True)
    cloth((torso) & (y > 1.447), (240, 240, 249), 0.55, 0.40, True)
    cloth(legs & (y < 0.225), (232, 230, 238), 0.90, 0.10, True)
    cloth(legs & (y > 0.22) & (y < 0.722), (226, 230, 242), 0.55)
    cloth(legs & (y > 0.728) & (y < 0.95), (44, 48, 66), 0.45)
    cloth(legs & (y > 0.712) & (y < 0.738), (22, 22, 30), 0.30)
    cloth(((part == 5) | torso | legs | (part == 4)) & (y > 0.80) & (y < 0.99) & (warm > 0.055) & (P[:, 2] < 0.03), (44, 48, 66), 0.45)
    cloth((torso | (part == 5)) & (y > 1.070) & ((y < np.where(P[:, 0] < 0.01, 1.202, 1.180)) | (y < 1.215) & (warm > 0.03)) & (np.abs(P[:, 0]) < 0.15), (50, 54, 74), 0.55)
    return (np.clip(value, 0, 1) * 255).astype(np.uint8)


def shorts(P, F, w, uv, normal, color, detail):
    """A closed pair of shorts under the skirt: a body around the hips and two legs."""
    high, wide = color.shape[:2]
    # A place in the picture that is only dark cloth.
    small = cv2.resize(color, (wide // 8, high // 8), interpolation=cv2.INTER_AREA).astype(int)
    row, column = np.unravel_index(np.abs(cv2.GaussianBlur(small.astype(np.float32), (9, 9), 0) - (44, 48, 66)).sum(2).argmin(), small.shape[:2])
    spot = np.array([(column + 0.5) / small.shape[1], (row + 0.5) / small.shape[0]])
    points, faces, weights, normals = [], [], [], []

    def tube(rings, share):
        first = len(P) + len(points)
        for x, y, z, a, b in rings:
            for k in range(detail):
                t = 2 * np.pi * k / detail
                points.append((x + a * np.sin(t), y, z + b * np.cos(t)))
                normals.append(unit((b * np.sin(t), 0.12, a * np.cos(t))))
                weights.append(share(y))
        for i in range(len(rings) - 1):
            for k in range(detail):
                m = (k + 1) % detail
                p, q = first + i * detail, first + (i + 1) * detail
                faces.extend([(p + k, p + m, q + m), (p + k, q + m, q + k)])

    def hips(y):
        v = np.zeros(len(BONES))
        v[B["hips"]] = 1
        return v

    tube([(0, 0.845, 0.022, 0.060, 0.070), (0, 0.868, 0.022, 0.130, 0.080), (0, 0.92, 0.018, 0.136, 0.080), (0, 0.98, 0.016, 0.122, 0.074), (0, 1.03, 0.014, 0.104, 0.068)], hips)
    for s, name in enumerate(("Left", "Right")):
        def thigh(y, name=name):
            v = np.zeros(len(BONES))
            v[B["hips"]] = 0.75 * ramp(0.83, 0.94, y)
            v[B["thigh" + name]] = 1 - v[B["hips"]]
            return v
        sign = 1 - 2 * s
        tube([(0.086 * sign, 0.775, 0.026, 0.071, 0.077), (0.084 * sign, 0.84, 0.026, 0.074, 0.081), (0.078 * sign, 0.93, 0.024, 0.066, 0.076)], thigh)
    count = len(points)
    return (np.vstack([P, points]), np.vstack([F, faces]), np.vstack([w, weights]), np.vstack([uv, np.tile(spot, (count, 1))]), np.vstack([normal, normals]))


def lighter(P, F, importance, triangles, program):
    with tempfile.TemporaryDirectory() as folder:
        a, b = os.path.join(folder, "a"), os.path.join(folder, "b")
        with open(a, "wb") as f:
            f.write(struct.pack("<2i", len(P), len(F)) + np.column_stack([P, importance]).astype("<f4").tobytes() + F.astype("<i4").tobytes())
        print(subprocess.run([os.path.abspath(program), a, b, str(triangles)], check=True, capture_output=True, text=True).stdout.strip())
        data = open(b, "rb").read()
    n, t = struct.unpack("<2i", data[:8])
    return np.frombuffer(data, "<f4", n * 4, 8).reshape(-1, 4)[:, :4].astype(float), np.frombuffer(data, "<i4", t * 3, 8 + n * 16).reshape(-1, 3).astype(int)


def closest(p, a, b, c):
    """Share of the corners a and b and c at the point of each triangle that is nearest to p."""
    ab, ac, ap = b - a, c - a, p - a
    d00, d01, d11 = (ab * ab).sum(1), (ab * ac).sum(1), (ac * ac).sum(1)
    d20, d21 = (ap * ab).sum(1), (ap * ac).sum(1)
    k = np.maximum(1e-18, d00 * d11 - d01 * d01)
    v, w = np.clip((d11 * d20 - d01 * d21) / k, 0, 1), np.clip((d00 * d21 - d01 * d20) / k, 0, 1)
    over = np.maximum(1, v + w)
    v, w = v / over, w / over
    return np.column_stack([1 - v - w, v, w])


def dress(P, F, high):
    """Gives a lighter form the picture places of the dense one, island by island."""
    HP, HN, HUV, HF, island = high
    normal = unit(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]))
    centers = HP[HF].mean(1)
    faces = unit(np.cross(HP[HF[:, 1]] - HP[HF[:, 0]], HP[HF[:, 2]] - HP[HF[:, 0]]))
    away, near = cKDTree(centers).query(P[F].mean(1), 24)
    # The nearest piece that looks the same way, so nothing takes the color of its other side.
    away = away + 0.03 * (1 - np.einsum("ikj,ij->ik", faces[near], normal))
    label = island[near[np.arange(len(F)), away.argmin(1)]]
    corners, lookup, new = [], {}, np.zeros_like(F)
    uv = np.zeros((len(F), 3, 2))
    for name in np.unique(label):
        mine, theirs = np.where(label == name)[0], np.where(island == name)[0]
        points = P[F[mine]].reshape(-1, 3)
        _, best = cKDTree(centers[theirs]).query(points, min(6, len(theirs)))
        best = best.reshape(len(points), -1)
        least, place = np.full(len(points), 1e9), np.zeros((len(points), 2))
        for k in range(best.shape[1]):
            t = HF[theirs[best[:, k]]]
            s = closest(points, HP[t[:, 0]], HP[t[:, 1]], HP[t[:, 2]])
            d = np.linalg.norm((HP[t] * s[:, :, None]).sum(1) - points, axis=1)
            better = d < least
            least[better], place[better] = d[better], (HUV[t] * s[:, :, None]).sum(1)[better]
        uv[mine] = place.reshape(-1, 3, 2)
    for f in range(len(F)):
        for k in range(3):
            key = (F[f, k], label[f])
            if key not in lookup:
                lookup[key] = len(corners)
                corners.append((F[f, k], uv[f, k]))
            new[f, k] = lookup[key]
    source = np.array([c[0] for c in corners])
    _, i = cKDTree(HP).query(P, 4)
    smooth = unit(HN[i].sum(1))
    # Covers of holes are not in the dense figure: they take their own direction.
    own = np.zeros_like(P)
    for k in range(3):
        np.add.at(own, F[:, k], np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]))
    own = unit(own)
    odd = (own * smooth).sum(1) < 0.2
    smooth[odd] = own[odd]
    return source, np.array([c[1] for c in corners]), smooth, new


def skeleton():
    rest = [np.eye(4) for _ in BONES]
    rest[B["hips"]], rest[B["chest"]] = moved(0, 0.93, 0), moved(0, 0.975, 0)
    rest[B["head"]] = moved(0, 1.385, -0.015, 1.14)
    for s, name in enumerate(("Left", "Right")):
        turn = np.array([1 - 2 * s, 1, 1])
        shoulder, elbow, fist = (np.array(v) * turn for v in (SHOULDER, ELBOW, FIST))
        hip, knee, ankle = (np.array(v) * turn for v in (HIP, KNEE, ANKLE))
        for bone, a, b, size in (("upperArm", shoulder, elbow, UPPER), ("forearm", elbow, fist, GRIP), ("thigh", hip, knee, 0.43), ("shin", knee, ankle, 0.385)):
            up = unit(a - b)
            ahead = unit(np.array([0, 0, 1.0]) - up[2] * up)
            rest[B[bone + name]] = frame(a, np.cross(up, ahead), up * np.linalg.norm(a - b) / size, ahead)
        rest[B["foot" + name]] = moved(*ankle)
        for part in ("Front", "Back"):
            rest[B["skirt" + part + name + "0"]] = moved(0, 0.93, 0)
            rest[B["skirt" + part + name + "1"]] = moved(0, 0.93 - 0.36, 0)
    return rest


def follow(P, F, part):
    """How much each point follows each bone."""
    x, y, z = np.abs(P[:, 0]), P[:, 1], P[:, 2]
    side = (P[:, 0] < 0).astype(int)
    row = np.arange(len(P))
    pick = lambda name: np.array([B[name + "Left"], B[name + "Right"]])[side]
    w = np.zeros((len(P), len(BONES)))
    arm, wing, tail, leg, skirt = part == 1, part == 6, part == 4, (part == 2) | (part == 3), part == 5
    bend = ramp(0.94, 1.12, y)
    turn = ramp(1.385, 1.445, y)
    w[:, B["hips"]] = (1 - bend) * (1 - turn)
    w[:, B["chest"]] = bend * (1 - turn)
    w[:, B["head"]] = turn
    w[wing] = 0
    w[wing, B["chest"]] = 1
    for s, name in enumerate(("Left", "Right")):
        sign = np.array([1 - 2 * s, 1, 1])
        shoulder, elbow, fist = (np.array(v) * sign for v in (SHOULDER, ELBOW, FIST))
        mine = arm & (side == s) & ~wing
        fore = ramp(-0.050, 0.050, elbow[1] - y)
        chest = 0.55 * (1 - ramp(0.0, 0.075, x - 0.125)) * ramp(1.24, 1.32, y)
        v = np.zeros_like(w)
        v[:, B["chest"]] = chest
        v[:, B["upperArm" + name]] = (1 - fore) * (1 - chest)
        v[:, B["forearm" + name]] = fore * (1 - chest)
        w[mine] = v[mine]
        # The top of the shoulder goes with the arm a little.
        cap = ~arm & ~wing & (side == s) & (y > 1.25) & (y < 1.41)
        part = 0.45 * ramp(0.085, 0.135, x) * cap
        w = w * (1 - part)[:, None]
        w[:, B["upperArm" + name]] += part
    # Legs: a column around the bones. Everything else below the belt is skirt.
    foot, knee = 1 - ramp(0.10, 0.17, y), ramp(0.44, 0.56, y)
    top = 0.55 * ramp(0.80, 0.93, y)
    w[leg] = 0
    w[row[leg], pick("foot")[leg]] = foot[leg]
    w[row[leg], pick("shin")[leg]] = ((1 - foot) * (1 - knee))[leg]
    w[row[leg], pick("thigh")[leg]] = ((1 - foot) * knee * (1 - top))[leg]
    w[leg, B["hips"]] = ((1 - foot) * knee * top)[leg]
    angle = np.arctan2(P[:, 0], z - 0.02)
    left, back = ramp(-0.34, 0.34, np.sin(angle)), 1 - ramp(-0.34, 0.34, np.cos(angle))
    held = ramp(0.93, 1.02, y)
    w[skirt] = 0
    w[skirt, B["hips"]] = held[skirt]
    for name, share in (("FrontLeft", left * (1 - back)), ("FrontRight", (1 - left) * (1 - back)), ("BackLeft", left * back), ("BackRight", (1 - left) * back)):
        w[skirt, B["skirt" + name + "0"]] = (share * (1 - held))[skirt]
    # The tail swings with the back of the skirt.
    down = 1 - ramp(0.78, 1.02, y)
    low = 0.30 * (1 - ramp(0.40, 0.75, y))
    w[tail] = 0
    w[tail, B["hips"]] = (1 - down * 0.85)[tail]
    for name in ("Left", "Right"):
        w[tail, B["skirtBack" + name + "0"]] = (0.425 * down * (1 - low))[tail]
        w[tail, B["skirtBack" + name + "1"]] = (0.425 * down * low)[tail]
    # Neighbours of the same part share a little, so no edge is hard.
    edges = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    number = np.maximum(1, np.bincount(edges.ravel(), minlength=len(P)))[:, None]
    joined = sparse.coo_matrix((np.ones(2 * len(edges)), (np.r_[edges[:, 0], edges[:, 1]], np.r_[edges[:, 1], edges[:, 0]])), (len(P), len(P))).tocsr()
    for _ in range(45):
        w = 0.5 * w + 0.5 * (joined @ w) / number
        w /= np.maximum(1e-9, w.sum(1, keepdims=True))
    return w


def grip(P, part):
    """Bends the open hands into loose fists."""
    P = P.copy()
    for s in (0, 1):
        sign = 1 - 2 * s
        hand = (part == 1) & (P[:, 0] * sign > 0) & (P[:, 1] < 0.862)
        for at, most in ((0.862, 1.25), (0.826, 1.15)):
            pivot = np.array([0.196 * sign, at])
            t = hand & (P[:, 1] < at)
            turn = -sign * most * ramp(0.0, 0.020, at - P[t, 1])
            q = P[t, :2] - pivot
            P[t, 0] = pivot[0] + np.cos(turn) * q[:, 0] - np.sin(turn) * q[:, 1]
            P[t, 1] = pivot[1] + np.sin(turn) * q[:, 0] + np.cos(turn) * q[:, 1]
            break
    return P


def main(source, program, target):
    P, N, UV, F, color, relief = load(source)
    P = P - [-0.0015, P[:, 1].min(), DEPTH]
    # One piece of the picture for each island of joined triangles.
    place = np.unique(np.hstack([np.round(P, 6), np.round(UV, 6)]), axis=0, return_inverse=True)[1].ravel()
    edges = np.vstack([F[:, :2], F[:, 1:]])
    n = place.max() + 1
    island = connected_components(sparse.coo_matrix((np.ones(len(edges)), (place[edges[:, 0]], place[edges[:, 1]])), (n, n)), False)[1][place[F[:, 0]]]
    spots, first, key = np.unique(np.round(P, 6), axis=0, return_index=True, return_inverse=True)
    key = key.ravel()
    solid = key[F]
    solid = solid[(solid[:, 0] != solid[:, 1]) & (solid[:, 1] != solid[:, 2]) & (solid[:, 0] != solid[:, 2])]
    part = parts_of(spots, solid)
    color = paint(P, UV, F, color, part[key])
    color, relief = paint_face(P, UV, F, part[key], color, relief)
    spots, solid, part = cut(spots, solid, part)
    weights = follow(spots, solid, part)
    y, z = spots[:, 1], spots[:, 2]
    importance = 1 + 4 * (y > 1.42) + 26 * ((y > 1.44) & (y < 1.63) & (z > 0.045)) + 10 * ((part == 1) & (y < 0.91)) + 3 * ((part == 5) & (y < 0.92))

    rest = skeleton()
    binary, views, accessors = b"", [], []

    def add(blob, **about):
        nonlocal binary
        binary += b"\0" * (-len(binary) % 4)
        views.append({"buffer": 0, "byteOffset": len(binary), "byteLength": len(blob)})
        binary += blob
        if not about:
            return len(views) - 1
        accessors.append({"bufferView": len(views) - 1, **about})
        return len(accessors) - 1

    meshes = []
    for triangles, name in FORMS:
        p, f = lighter(spots, solid, importance, triangles, program)
        origin = p[:, 3].astype(int)
        p, w = p[:, :3], weights[origin]
        source_, uv, smooth, new = dress(p, f, (P, N, UV, F, island))
        print(name or "near", len(new), "triangles,", len(uv), "corners")
        p = grip(p, part[origin])
        q, new, w, uv, m = shorts(p[source_], new, w[source_], uv, smooth[source_], color, {"": 20, "_LOD1": 12}.get(name, 7))
        q, m = q.astype("<f4"), m.astype("<f4")
        best = np.argsort(-w, axis=1)[:, :4]
        share = np.take_along_axis(w, best, 1)
        share /= share.sum(1, keepdims=True)
        best[share < 1e-4] = 0
        count = len(q)
        meshes.append({"name": "Snow Angel" + name, "primitives": [{"material": 0, "indices": add(new.astype("<u4").tobytes(), componentType=5125, count=new.size, type="SCALAR"), "attributes": {
            "POSITION": add(q.tobytes(), componentType=5126, count=count, type="VEC3", min=q.min(0).tolist(), max=q.max(0).tolist()),
            "NORMAL": add(m.tobytes(), componentType=5126, count=count, type="VEC3"),
            "TEXCOORD_0": add(uv.astype("<f4").tobytes(), componentType=5126, count=count, type="VEC2"),
            "JOINTS_0": add(best.astype("u1").tobytes(), componentType=5121, count=count, type="VEC4"),
            "WEIGHTS_0": add(share.astype("<f4").tobytes(), componentType=5126, count=count, type="VEC4")}}]})
    inverse = add(np.array([np.linalg.inv(m).T for m in rest]).astype("<f4").tobytes(), componentType=5126, count=len(rest), type="MAT4")

    def packed(image):
        out = io.BytesIO()
        Image.fromarray(image).save(out, "PNG", compress_level=9)
        return add(out.getvalue())

    pictures = [packed(color), packed(cv2.resize(relief, (1024, 1024), interpolation=cv2.INTER_AREA))]
    nodes = [{"name": "totoyo." + name, "matrix": m.T.ravel().round(6).tolist()} for name, m in zip(BONES, rest)]
    nodes += [{"name": m["name"], "mesh": i, "skin": 0} for i, m in enumerate(meshes)]
    tree = {"asset": {"version": "2.0", "generator": "ToToYo tools/rig_angel.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": meshes,
            "skins": [{"joints": list(range(len(BONES))), "inverseBindMatrices": inverse}],
            "materials": [{"name": "Snow Angel", "doubleSided": True, "extras": {"bareHead": 1},  # finishes stay off the face
                            "normalTexture": {"index": 1},
                           "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.62}}],
            "textures": [{"source": 0}, {"source": 1}], "images": [{"bufferView": i, "mimeType": "image/png"} for i in pictures],
            "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(binary)}]}
    text = json.dumps(tree, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    binary += b"\0" * (-len(binary) % 4)
    with open(target, "wb") as f:
        f.write(struct.pack("<3I", 0x46546C67, 2, 28 + len(text) + len(binary)))
        f.write(struct.pack("<2I", len(text), 0x4E4F534A) + text + struct.pack("<2I", len(binary), 0x004E4942) + binary)
    print("written:", (28 + len(text) + len(binary)) // 1024, "KB")


if __name__ == "__main__":
    main(*sys.argv[1:4])
