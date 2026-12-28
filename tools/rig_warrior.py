#!/usr/bin/env python3
"""Turns a dense 3D figure without bones into clothes for the man: the Angkor Sun Warrior.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/rig_warrior.py figure.glb ./simplify app/src/main/assets/characters/angkor.glb

The figure is one solid piece. The tool takes the sword out of the hand and makes it a weapon of its own,
opens the figure where arms, cloth and hair only touch the body, closes the holes, and lets every point
follow the bones of the game. Gold becomes metal. Needs what rig_angel.py needs.
"""
import io
import json
import struct
import sys

import cv2
import numpy as np
import scipy.sparse as sparse
from PIL import Image
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

from rig_angel import close, dress, frame, lighter, moved, ramp, to_segment, unit

BONES = """hips chest head upperArmLeft upperArmRight forearmLeft forearmRight thighLeft thighRight shinLeft
shinRight footLeft footRight hair0 hair1 skirtFrontLeft0 skirtFrontRight0 skirtBackLeft0 skirtBackRight0 skirtFrontLeft1
skirtFrontRight1 skirtBackLeft1 skirtBackRight1 sword""".split()
B = {name: i for i, name in enumerate(BONES)}
HEIGHT = 1.93                     # with the crown
UPPER, GRIP, THIGH, SHIN = 0.27, 0.300, 0.43, 0.385  # bones of the game
FORMS = ((40000, "", 3000), (10000, "_LOD1", 1100), (3000, "_LOD2", 260))  # triangles of the body and of the sword
BODY, ARM, LEG_LEFT, LEG_RIGHT, SKIRT, SCARF, HAIR, SWORD = range(8)

# Joints of the figure in meters. It looks to +z, its left side is +x.
SHOULDER = ((0.165, 1.405, -0.120), (-0.255, 1.405, 0.030))
ELBOW = ((0.250, 1.165, -0.140), (-0.335, 1.165, 0.050))
FIST = ((0.345, 0.865, -0.135), (-0.400, 0.870, 0.125))
HIP = ((0.095, 0.930, 0.040), (-0.110, 0.930, 0.050))
KNEE = ((0.215, 0.500, 0.010), (-0.265, 0.500, 0.070))
ANKLE = ((0.245, 0.120, -0.110), (-0.300, 0.120, 0.015))
TOES = ((0.350, -0.015), (-0.345, 0.170))       # x and z
POMMEL, GUARD, TIP = (-0.458, 1.015, 0.045), (-0.345, 0.790, 0.190), (0.075, 0.335, 0.570)
HAIR_ROOT, HAIR_MIDDLE, HAIR_END = (-0.055, 1.665, -0.060), (-0.120, 1.565, -0.180), (-0.195, 1.440, -0.255)


def load(path):
    data = open(path, "rb").read()
    n = struct.unpack("<I", data[12:16])[0]
    tree = json.loads(data[20:20 + n])
    start = 28 + n

    def numbers(index, width):
        a = tree["accessors"][index]
        at = start + tree["bufferViews"][a["bufferView"]].get("byteOffset", 0) + a.get("byteOffset", 0)
        kind = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]
        return np.frombuffer(data, kind, a["count"] * width, at).reshape(-1, width).astype("i8" if width == 1 else "f8")

    p = tree["meshes"][0]["primitives"][0]
    a = p["attributes"]
    v = tree["bufferViews"][tree["images"][0]["bufferView"]]
    picture = np.array(Image.open(io.BytesIO(data[start + v.get("byteOffset", 0):][:v["byteLength"]])).convert("RGB"))
    turn = lambda q: np.column_stack([-q[:, 2], q[:, 1], q[:, 0]])  # the file looks to +x
    P = turn(numbers(a["POSITION"], 3))
    P[:, 1] -= P[:, 1].min()
    return P * HEIGHT / P[:, 1].max(), turn(numbers(a["NORMAL"], 3)), numbers(a["TEXCOORD_0"], 2), numbers(p["indices"], 1).reshape(-1, 3), picture


def materials(tone):
    """Tells skin, gold, blue, red and dark hair apart by the color, 0 to 255."""
    t = np.maximum(1.0, tone.astype(float))
    r, g, b = t[..., 0], t[..., 1], t[..., 2]
    blue = (b > r * 1.20) & (b > g * 1.35) & (b > 60)
    skin = (r > 120) & (b / r > 0.52) & (g / r < 0.86) & (r > b * 1.1)
    gold = (r > 90) & (g / r > 0.52) & (b / r < 0.52) & (r > b * 1.5)
    red = (r > 90) & (g / r < 0.52) & (b / r < 0.45)
    dark = (t.max(-1) < 135) & (t.max(-1) - t.min(-1) < 42)
    return skin, gold, blue, red, dark


def parts_of(P, F, tone):
    x, y, z = P.T
    skin, gold, blue, red, dark = materials(tone)
    part = np.full(len(P), BODY)
    line = lambda a, b: to_segment(P, np.array(a), np.array(b))[0]
    # Cloth below the belt. What hangs behind and far out is the scarf.
    part[y < 1.03] = SKIRT
    behind = np.interp(y, [0.30, 0.55, 0.62, 0.75, 0.80, 1.00, 1.18, 1.30, 1.40], [-0.20, -0.20, -0.165, -0.155, -0.160, -0.120, -0.110, -0.075, -0.060])
    scarf = (y < 1.42) & (z < behind) & (blue | (y < 1.0)) & ~skin
    scarf |= (np.abs(x + 0.02) > 0.335) & (y < 0.80)
    scarf |= (x < -0.17) & (y > 0.75) & (y < 1.42) & (z < np.interp(y, [0.80, 1.00, 1.20, 1.30, 1.40], [-0.02, -0.03, -0.045, -0.055, -0.055])) & ~skin & (blue | (x < -0.30) & (y < 1.25))
    scarf |= (x < -0.145) & (z < np.interp(y, [1.00, 1.15, 1.30], [-0.120, -0.100, -0.085])) & (y > 0.98) & (y < 1.32) & ~skin
    # Legs: columns below the skirt.
    for s, name in enumerate((LEG_LEFT, LEG_RIGHT)):
        shin, thigh = line(KNEE[s], ANKLE[s]), line(HIP[s], KNEE[s])
        side = (x > np.where(z > 0.12, 0.085, 0.040)) if s == 0 else (x < np.where(z > 0.12, -0.105, -0.065))
        leg = side & ((y < 0.17) | (y < 0.47) & (shin < 0.125) | (y < 0.565) & (np.minimum(shin, thigh) < np.where(z < 0.03, 0.185, 0.140)))
        leg &= ~((z > 0.165) & (y > 0.25) & (np.abs(x - 0.02) < 0.12))
        leg &= ~(red & (y > 0.27))
        part[leg] = name
        scarf &= ~(leg & (y < 0.36))
    part[scarf] = SCARF
    # Arms.
    right = np.interp(y, [0.80, 1.00, 1.10, 1.20, 1.30, 1.40], [-0.300, -0.285, -0.262, -0.238, -0.205, -0.195])
    left = np.interp(y, [0.80, 0.95, 1.10, 1.20, 1.30, 1.40], [0.280, 0.240, 0.175, 0.130, 0.112, 0.118])
    for s in (0, 1):
        near = np.minimum(line(SHOULDER[s], ELBOW[s]), line(ELBOW[s], FIST[s]))
        inside = (x > left) if s == 0 else (x < right)
        arm = inside & (y > 0.79) & (y < 1.415) & (near < 0.125) & ~(scarf & blue)
        part[arm] = ARM
    # Hair behind the head.
    part[(dark | (z < -0.20)) & (y > 1.36) & (y < 1.70) & (z < np.interp(y, [1.40, 1.50, 1.60, 1.70], [-0.13, -0.10, -0.050, -0.040])) & ~gold & ~skin & ~(blue & (y < 1.44))] = HAIR
    # The sword: a grip above the fist, the guard below, and the blade.
    grip = (line(POMMEL, (-0.415, 0.905, 0.110)) < 0.045) & (y < 1.04) & (line(ELBOW[1], FIST[1]) > 0.046) & (x < -0.405) & ~blue & ~skin & (z > 0.0)
    guard = (y < 0.885) & (y > 0.70) & (line((-0.385, 0.855, 0.145), GUARD) < 0.105) & (z > 0.115) & (x < -0.255) & gold
    blade = (line(GUARD, TIP) < 0.075) & (z > np.interp(y, [0.33, 0.70, 0.80], [0.30, 0.205, 0.170])) & (y < 0.82) & ~blue & ~red
    part[grip | guard | blade] = SWORD
    edges = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    for _ in range(12):
        votes = np.zeros((len(P), 8))
        np.add.at(votes, (edges[:, 0], part[edges[:, 1]]), 1)
        np.add.at(votes, (edges[:, 1], part[edges[:, 0]]), 1)
        votes[np.arange(len(P)), part] += 1.5
        part = votes.argmax(1)
    # Small islands take the part around them.
    for _ in range(3):
        same = part[edges[:, 0]] == part[edges[:, 1]]
        e = edges[same]
        label = connected_components(sparse.coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), (len(P), len(P))), False)[1]
        small = np.bincount(label)[label] < 420
        votes = np.zeros((label.max() + 1, 8))
        e = edges[~same]
        np.add.at(votes, (label[e[:, 0]], part[e[:, 1]]), 1)
        np.add.at(votes, (label[e[:, 1]], part[e[:, 0]]), 1)
        better = votes.argmax(1)[label]
        change = small & (votes.sum(1)[label] > 0)
        part[change] = better[change]
    return part


def separate(P, F, part):
    """Opens the figure where parts only touch."""
    a, y = part[F], P[F][:, :, 1].mean(1)
    has = lambda *names: np.isin(a, names).any(1)
    legs = (LEG_LEFT, LEG_RIGHT)
    wrong = has(SWORD) & (a != SWORD).any(1)
    wrong |= has(ARM) & has(SKIRT, SCARF, HAIR, *legs) | has(ARM) & has(BODY) & (y < 1.27)
    wrong |= has(LEG_LEFT) & has(LEG_RIGHT) | has(SCARF) & has(*legs)
    wrong |= has(HAIR) & has(SCARF, SKIRT) | has(HAIR) & has(BODY) & (y < 1.52)
    # The long panel in the middle hangs free.
    middle = np.abs(P[F][:, :, 0].mean(1) - 0.02) < 0.13
    wrong |= has(SKIRT) & has(*legs) & middle
    return F[~wrong]


def limb(a, b, size, ahead=(0, 0, 1.0), wide=1.0):
    """A bone from a down to b. In the game it has this size."""
    a, b = np.array(a, float), np.array(b, float)
    up = unit(a - b)
    z = np.array(ahead, float)
    z = unit(z - up * (z @ up))
    return frame(a, np.cross(up, z) * wide, up * np.linalg.norm(a - b) / size, z * wide)


def skeleton():
    rest = [np.eye(4) for _ in BONES]
    rest[B["hips"]] = moved(-0.005, 0.955, 0.045)
    # The chest looks a little to his right. The game turns it straight.
    left, right = np.array(SHOULDER[0]), np.array(SHOULDER[1])
    middle, low = (left + right) / 2, np.array((-0.008, 0.990, 0.035))
    x = unit((left - right) * (1, 0, 1))
    up = middle + (0, 0.02, 0) - low
    size = np.linalg.norm(up) / 0.385
    up = unit(up)
    z = unit(np.cross(x, up))
    rest[B["chest"]] = frame(low, np.cross(up, z), up * size, z)
    rest[B["head"]] = moved(-0.055, 1.425, 0.010, 1.14)
    for s, name in enumerate(("Left", "Right")):
        # Knuckles look to the outside, so the thumb is in front.
        rest[B["upperArm" + name]] = limb(SHOULDER[s], ELBOW[s], UPPER, z)
        rest[B["forearm" + name]] = limb(ELBOW[s], FIST[s], GRIP, (0.10, 0, 1.0) if s else (-0.15, 0, 1.0))
        toes = np.array((TOES[s][0] - ANKLE[s][0], 0, TOES[s][1] - ANKLE[s][2]))
        ahead = unit(unit(toes) + (0, 0, 0.6))
        rest[B["thigh" + name]] = limb(HIP[s], KNEE[s], THIGH, ahead)
        rest[B["shin" + name]] = limb(KNEE[s], ANKLE[s], SHIN, unit(unit(toes) + (0, 0, 0.3)))
        f = unit(toes)
        rest[B["foot" + name]] = frame(ANKLE[s], (f[2], 0, -f[0]), (0, 1, 0), f)
        for part in ("Front", "Back"):
            rest[B["skirt" + part + name + "0"]] = moved(-0.005, 0.955, 0.045)
            rest[B["skirt" + part + name + "1"]] = moved(-0.005, 0.955 - 0.36, 0.045)
    # The hair flies in the figure. In the game it hangs lower and moves with the wind.
    root, half, end = (np.array(v) for v in (HAIR_ROOT, HAIR_MIDDLE, HAIR_END))
    for name, at, way in (("hair0", root, half - root), ("hair1", half, end - half)):
        side, back = np.arctan2(way[0], -way[1]), np.arctan2(-way[2], -way[1])
        t = 0.80 * side, back - 0.42
        up = unit((-np.sin(t[0]) * np.cos(t[1]), np.cos(t[0]) * np.cos(t[1]), np.sin(t[1])))
        z = unit(np.array((0, 0, 1.0)) - up * up[2])
        rest[B[name]] = frame(at, np.cross(up, z) * 1.05, up * np.linalg.norm(half - root) / (0.165 * 1.14) * 1.14, z * 1.05)
    rest[B["sword"]] = sword_place()
    return rest


def sword_place():
    """The hand holds the origin, y goes to the point, the flat sides look to z."""
    fist, tip = np.array((-0.402, 0.885, 0.128)), np.array(TIP)
    up = unit(np.array((-0.215, 0.640, 0.310)) - fist)
    wide = unit(np.array((0.62, 0.78, 0.10)))
    wide = unit(wide - up * (wide @ up))
    return frame(fist, wide, up, np.cross(wide, up))


def follow(P, F, part):
    """How much each point follows each bone."""
    x, y, z = P.T
    w = np.zeros((len(P), len(BONES)))
    # Body: hips, chest, neck and head.
    bend = ramp(1.09, 1.25, y)
    away = np.hypot(x + 0.055, (z - 0.03) * 0.9)
    turn = ramp(1.485, 1.555, y) * (1 - ramp(0.135, 0.165, away))
    turn = np.where(y > 1.66, 1.0, turn)
    w[:, B["hips"]] = 1 - bend
    w[:, B["chest"]] = bend * (1 - turn)
    w[:, B["head"]] = bend * turn
    shoulder = part == BODY
    for s, name in enumerate(("Left", "Right")):
        sign = 1 - 2 * s
        # The plates on the shoulder go with the arm a little.
        out = ramp(0.105, 0.235, (x + 0.045) * sign) * ramp(1.28, 1.38, y) * shoulder * (1 - turn)
        share = 0.42 * out
        w *= (1 - share)[:, None]
        w[:, B["upperArm" + name]] += share
        mine = (part == ARM) & ((x + 0.03) * sign > 0)
        fore = ramp(-0.050, 0.050, ELBOW[s][1] - y)
        chest = 0.52 * ramp(1.32, 1.43, y)
        v = np.zeros_like(w)
        v[:, B["chest"]] = chest
        v[:, B["upperArm" + name]] = (1 - fore) * (1 - chest)
        v[:, B["forearm" + name]] = fore * (1 - chest)
        w[mine] = v[mine]
        leg = part == (LEG_RIGHT if s else LEG_LEFT)
        foot, knee = 1 - ramp(0.10, 0.17, y), ramp(0.43, 0.55, y)
        v = np.zeros_like(w)
        v[:, B["foot" + name]] = foot
        v[:, B["shin" + name]] = (1 - foot) * (1 - knee)
        v[:, B["thigh" + name]] = (1 - foot) * knee
        w[leg] = v[leg]
    # Cloth hangs from the belt.
    angle = np.arctan2(x + 0.005, z - 0.045)
    left, back = ramp(-0.45, 0.45, np.sin(angle)), 1 - ramp(-0.34, 0.34, np.cos(angle))
    for kind in (SKIRT, SCARF):
        held = ramp(0.93, 1.05, y)
        low = 0.85 * (1 - ramp(0.40, 0.62, y))
        b = back if kind == SKIRT else np.ones_like(back)
        v = np.zeros_like(w)
        v[:, B["hips"]] = held
        if kind == SCARF:
            # Over the back it follows the chest, then it falls freely.
            held = ramp(0.86, 1.16, y)
            v[:, B["hips"]] = 0
            v[:, B["chest"]] = held
            # The red end at the side goes with the front.
            b = np.where((x < -0.18) & (z > -0.10) & (y < 0.80), back, 1.0)
        for name, share in (("FrontLeft", left * (1 - b)), ("FrontRight", (1 - left) * (1 - b)), ("BackLeft", left * b), ("BackRight", (1 - left) * b)):
            v[:, B["skirt" + name + "0"]] = share * (1 - held) * (1 - low)
            v[:, B["skirt" + name + "1"]] = share * (1 - held) * low
        w[part == kind] = v[part == kind]
    # Hair: from the head to the ends.
    line = np.array((HAIR_ROOT, HAIR_MIDDLE, HAIR_END))
    first, t0 = to_segment(P, line[0], line[1])
    second, t1 = to_segment(P, line[1], line[2])
    along = np.where(first < second, t0, 1 + t1)
    v = np.zeros_like(w)
    loose = ramp(0.0, 0.55, along)
    v[:, B["head"]] = 1 - loose
    v[:, B["hair1"]] = loose * ramp(0.65, 1.35, along)
    v[:, B["hair0"]] = loose - v[:, B["hair1"]]
    w[part == HAIR] = v[part == HAIR]
    # Neighbours share a little, so no edge is hard.
    edges = np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]])
    number = np.maximum(1, np.bincount(edges.ravel(), minlength=len(P)))[:, None]
    joined = sparse.coo_matrix((np.ones(2 * len(edges)), (np.r_[edges[:, 0], edges[:, 1]], np.r_[edges[:, 1], edges[:, 0]])), (len(P), len(P))).tocsr()
    for _ in range(40):
        w = 0.5 * w + 0.5 * (joined @ w) / number
        w /= np.maximum(1e-9, w.sum(1, keepdims=True))
    w[part == SWORD] = 0
    w[part == SWORD, B["sword"]] = 1
    return w


def closer(P, part):
    """The scarf is wider than a door. Its ends come nearer to the body."""
    P = P.copy()
    m = (part == SCARF) & (P[:, 1] < 1.25)
    x = P[m, 0]
    P[m, 0] = np.sign(x) * np.where(np.abs(x) > 0.30, 0.30 + (np.abs(x) - 0.30) * 0.62, np.abs(x))
    z = P[m, 2]
    P[m, 2] = np.where(z < -0.22, -0.22 + (z + 0.22) * 0.72, z)
    return P


def add_tubes(P, F, w, uv, normal, spots, detail):
    """Legs below the skirt and the grip inside the fist: places that the figure does not show."""
    points, faces, weights, normals, places = [], [], [], [], []

    def tube(a, b, rings, share, spot):
        a, b = np.array(a, float), np.array(b, float)
        way = unit(b - a)
        side = unit(np.cross(way, (0, 0, 1.0)))
        other = np.cross(side, way)
        first = len(P) + len(points)
        for t, r in rings:
            for k in range(detail):
                q = 2 * np.pi * k / detail
                n = side * np.cos(q) + other * np.sin(q)
                points.append(a + (b - a) * t + n * r)
                normals.append(n)
                weights.append(share(t))
                places.append(spot)
        for i in range(len(rings) - 1):
            for k in range(detail):
                m = (k + 1) % detail
                p, q = first + i * detail, first + (i + 1) * detail
                faces.extend([(p + k, q + m, p + m), (p + k, q + k, q + m)])

    for s, name in enumerate(("Left", "Right")):
        def thigh(t, name=name):
            v = np.zeros(len(BONES))
            v[B["hips"]] = 0.7 * (1 - ramp(0.0, 0.30, t))
            v[B["thigh" + name]] = 1 - v[B["hips"]]
            return v
        tube(np.array(HIP[s]) + (0, 0.03, 0), np.array(KNEE[s]) + (0, 0.02, 0), [(0, 0.085), (0.35, 0.100), (0.75, 0.104), (1.0, 0.098)], thigh, spots["blue"])

    def sword(t):
        v = np.zeros(len(BONES))
        v[B["sword"]] = 1
        return v
    tube((-0.420, 0.935, 0.095), (-0.372, 0.835, 0.165), [(0, 0.0165), (0.5, 0.0175), (1.0, 0.0180)], sword, spots["gold"])
    n = len(points)
    return np.vstack([P, points]), np.vstack([F, faces]), np.vstack([w, weights]), np.vstack([uv, places]), np.vstack([normal, normals]), n


def main(source, program, target):
    P, N, UV, F, color = load(source)
    high, wide = color.shape[:2]
    # The dense figure: islands of the picture, needed to give the lighter ones their colors.
    place = np.unique(np.hstack([np.round(P, 6), np.round(UV, 6)]), axis=0, return_inverse=True)[1].ravel()
    n = place.max() + 1
    island = connected_components(sparse.coo_matrix((np.ones(2 * len(F)), (np.r_[place[F[:, 0]], place[F[:, 1]]], np.r_[place[F[:, 1]], place[F[:, 2]]])), (n, n)), False)[1][place[F[:, 0]]]
    spots, key = np.unique(np.round(P, 6), axis=0, return_inverse=True)
    solid = key.ravel()[F]
    solid = solid[(solid[:, 0] != solid[:, 1]) & (solid[:, 1] != solid[:, 2]) & (solid[:, 0] != solid[:, 2])]
    y, z = spots[:, 1], spots[:, 2]
    q, solid = lighter(spots, solid, 1 + 3 * ((y > 1.5) & (y < 1.7) & (z > 0)), 170000, program)
    q = q[:, :3]
    soft = cv2.GaussianBlur(color, (5, 5), 0)
    at = np.clip(UV[cKDTree(P).query(q)[1]], 0, 0.9999)
    part = parts_of(q, solid, soft[(at[:, 1] * high).astype(int), (at[:, 0] * wide).astype(int)])
    q, solid, part = close(q, separate(q, solid, part), part, 260)
    weights = follow(q, solid, part)
    x, y, z = q.T
    face = (y > 1.53) & (y < 1.69) & (z > 0.05) & (np.abs(x + 0.055) < 0.075)
    importance = 1 + 3.0 * (y > 1.48) * (part != HAIR) + 22 * face + 5 * ((part == ARM) & (y < 0.95)) + 1.0 * (part == BODY)

    # Quiet places of the picture for what is added.
    small = cv2.resize(color, (wide // 16, high // 16), interpolation=cv2.INTER_AREA).astype(np.float32)
    calm = np.abs(cv2.GaussianBlur(small, (7, 7), 0) - small).sum(2)
    def spot(tone):
        row, column = np.unravel_index((np.abs(small - tone).sum(2) + calm).argmin(), calm.shape)
        return np.array([(column + 0.5) / small.shape[1], (row + 0.5) / small.shape[0]])
    quiet = {"blue": spot((38, 36, 110)), "gold": spot((176, 120, 44))}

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
    own = (part[solid] == SWORD).all(1)
    for body, name, steel in FORMS:
        pieces = []
        for piece, count in ((solid[~own], body), (solid[own], steel)):
            used, index = np.unique(piece, return_inverse=True)
            p, f = lighter(q[used], index.reshape(-1, 3), importance[used], count, program)
            p = p[:, :3]
            origin = used[cKDTree(q[used]).query(p)[1]]
            source_, uv, smooth, new = dress(p, f, (P, N, UV, F, island))
            p = closer(p, part[origin])
            pieces.append((p[source_], new, weights[origin][source_], uv, smooth[source_]))
        (p, f, w, uv, m), (p2, f2, w2, uv2, m2) = pieces
        first = len(p)
        p, w, uv, m = np.vstack([p, p2]), np.vstack([w, w2]), np.vstack([uv, uv2]), np.vstack([m, m2])
        p, f, w, uv, m, _ = add_tubes(p, np.vstack([f, f2 + first]), w, uv, m, quiet, {"": 18, "_LOD1": 10}.get(name, 6))
        weapon = w[f[:, 0], B["sword"]] > 0.5
        best = np.argsort(-w, axis=1)[:, :4]
        share = np.take_along_axis(w, best, 1)
        share[share < 0.004] = 0
        share /= share.sum(1, keepdims=True)
        best[share <= 0] = 0
        for title, mask in (("Angkor Sun Warrior", ~weapon), ("Angkor Weapon", weapon)):
            used, index = np.unique(f[mask], return_inverse=True)
            count = len(used)
            corner = p[used].astype("<f4")
            print(title + name, int(mask.sum()), "triangles,", count, "corners")
            meshes.append({"name": title + name, "primitives": [{"material": 0, "indices": add(index.astype("<u4").tobytes(), componentType=5125, count=index.size, type="SCALAR"), "attributes": {
                "POSITION": add(corner.tobytes(), componentType=5126, count=count, type="VEC3", min=corner.min(0).tolist(), max=corner.max(0).tolist()),
                "NORMAL": add(m[used].astype("<f4").tobytes(), componentType=5126, count=count, type="VEC3"),
                "TEXCOORD_0": add(uv[used].astype("<f4").tobytes(), componentType=5126, count=count, type="VEC2"),
                "JOINTS_0": add(best[used].astype("u1").tobytes(), componentType=5121, count=count, type="VEC4"),
                "WEIGHTS_0": add(share[used].astype("<f4").tobytes(), componentType=5126, count=count, type="VEC4")}}]})
    inverse = add(np.array([np.linalg.inv(m).T for m in rest]).astype("<f4").tobytes(), componentType=5126, count=len(rest), type="MAT4")

    def packed(image):
        out = io.BytesIO()
        Image.fromarray(image).save(out, "PNG", compress_level=9)
        return add(out.getvalue())

    # Gold shines, cloth and skin do not. Green is how rough it is, blue how much metal.
    _, gold, _, _, _ = materials(cv2.resize(soft, (1024, 1024), interpolation=cv2.INTER_AREA))
    metal = cv2.GaussianBlur(cv2.morphologyEx(gold.astype(np.uint8) * 255, cv2.MORPH_OPEN, np.ones((3, 3), np.uint8)), (5, 5), 0) / 255.0
    form = np.dstack([np.zeros_like(metal), 0.72 - 0.38 * metal, 0.78 * metal])
    pictures = [packed(color), packed((form * 255).astype(np.uint8))]
    nodes = [{"name": "totoyo." + name, "matrix": m.T.ravel().round(6).tolist()} for name, m in zip(BONES, rest)]
    nodes += [{"name": m["name"], "mesh": i, "skin": 0} for i, m in enumerate(meshes)]
    tree = {"asset": {"version": "2.0", "generator": "ToToYo tools/rig_warrior.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": meshes,
            "skins": [{"joints": list(range(len(BONES))), "inverseBindMatrices": inverse}],
            "materials": [{"name": "Angkor Sun Warrior", "doubleSided": True,
                           "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 1}, "metallicFactor": 1.0, "roughnessFactor": 1.0}}],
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
