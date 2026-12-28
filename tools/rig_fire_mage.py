#!/usr/bin/env python3
"""Turns the fire mage statue into a character that the game can move.

The model came as one frozen surface without bones: a sorceress who holds a staff. This script
cuts the staff free, puts the bones of the game into the body, decides how much every point
follows each bone, and adds a picture of what glows.

    python3 tools/rig_fire_mage.py model.glb app/src/main/assets/characters/mage.glb

Needs numpy, scipy and Pillow. Joint names start with "totoyo." so that the game moves them with its own
animation instead of clips from the file.
"""
import io
import json
import struct
import sys

import numpy as np
from scipy.spatial import cKDTree
from PIL import Image

SCALE = 1.16                      # to the size of a hero
MIDDLE = np.array([0.095, 0.0, -0.005])  # of the body in the file, on the ground
BONES = """hips chest head upperArmLeft upperArmRight forearmLeft forearmRight thighLeft thighRight shinLeft
shinRight footLeft footRight skirtFrontLeft0 skirtFrontRight0 skirtBackLeft0 skirtBackRight0 skirtFrontLeft1
skirtFrontRight1 skirtBackLeft1 skirtBackRight1 sleeveLeft sleeveRight staff""".split()
B = {name: i for i, name in enumerate(BONES)}
UPPER, GRIP = 0.27, 0.300         # lengths of the arm in the game: to the elbow, on to the fist


def ramp(a, b, x):
    t = np.clip((np.asarray(x, float) - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def unit(v):
    v = np.asarray(v, float)
    return v / np.linalg.norm(v, axis=-1, keepdims=True)


def load(path):
    data = open(path, "rb").read()
    n = struct.unpack("<I", data[12:16])[0]
    tree = json.loads(data[20:20 + n])
    start = 28 + n

    def numbers(index, kind, width):
        a = tree["accessors"][index]
        v = tree["bufferViews"][a["bufferView"]]
        at = start + v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(data, kind, a["count"] * width, at).reshape(-1, width).astype("f8" if kind == "<f4" else "i8")

    p = tree["meshes"][0]["primitives"][0]
    a = p["attributes"]
    v = tree["bufferViews"][tree["images"][0]["bufferView"]]
    picture = data[start + v.get("byteOffset", 0):][:v["byteLength"]]
    return numbers(a["POSITION"], "<f4", 3), numbers(a["NORMAL"], "<f4", 3), numbers(a["TEXCOORD_0"], "<f4", 2), numbers(p["indices"], "<u4", 1).reshape(-1, 3), picture


def frame(origin, x, y, z):
    m = np.eye(4)
    m[:3, 0], m[:3, 1], m[:3, 2], m[:3, 3] = x, y, z, origin
    return m


def moved(x, y, z, size=1.0):
    return frame((x, y, z), (size, 0, 0), (0, size, 0), (0, 0, size))


def to_segment(p, a, b):
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * (b - a)), axis=1), t


def main(source, target):
    P, N, UV, F, picture = load(source)
    P = (P - MIDDLE) * SCALE
    image = Image.open(io.BytesIO(picture)).convert("RGB")
    pixels = np.asarray(image) / 255.0
    high, wide = pixels.shape[:2]
    color = pixels[np.clip((UV[:, 1] * high).astype(int), 0, high - 1), np.clip((UV[:, 0] * wide).astype(int), 0, wide - 1)]
    place = lambda x, y, z: (np.array([x, y, z]) - MIDDLE) * SCALE
    point = {"shoulder": (place(0.235, 1.165, -0.045), place(-0.045, 1.165, -0.045)), "elbow": (place(0.405, 1.02, -0.06), place(-0.220, 1.00, -0.06)),
             "fist": (place(0.405, 1.120, 0.140), place(-0.225, 0.965, 0.165))}

    # ---- the staff: everything close to a straight line that is not skin
    a, b = place(-0.62, 0.845, 0.21), place(0.53, 1.155, 0.115)
    for _ in range(6):
        d, t = to_segment(P, a, b)
        near = (d < 0.034) & (color.max(1) < 0.36) & (t > 0) & (t < 1)
        center = P[near].mean(0)
        way = np.linalg.svd(P[near] - center, full_matrices=False)[2][0]
        way *= np.sign(way @ (b - a))
        a, b = center + way * ((a - center) @ way), center + way * ((b - center) @ way)
    out = ((P - center) @ way)
    away = np.linalg.norm(P - center - out[:, None] * way, axis=1)
    knob = out < ((point["fist"][1] - center) @ way) - 0.28
    skin = (color[:, 0] > 0.42) & (color[:, 2] > 0.26) & (color[:, 0] > color[:, 2])
    fists = [np.abs(out - (point["fist"][i] - center) @ way) for i in (0, 1)]
    beside = np.minimum(*fists)  # along the rod, from the nearest fist
    of_staff = (away < 0.036) & (beside > 0.052) | (away < 0.050) & ~skin & (beside < 0.10) | knob & (away < 0.085)
    staff_faces = of_staff[F].sum(1) >= 2
    print("staff:", staff_faces.sum(), "triangles, radius", round(float(np.median(away[near])), 4), "direction", way.round(3))

    # ---- loose crumbs away
    key = np.unique(np.round(P / 1e-4).astype(int), axis=0, return_inverse=True)[1].ravel()

    def pieces(faces):
        parent = np.arange(key.max() + 1)

        def root(i):
            while parent[i] != i:
                parent[i] = parent[parent[i]]
                i = parent[i]
            return i
        for f in key[faces]:
            r = [root(i) for i in f]
            parent[r[1]] = parent[r[2]] = r[0]
        return np.array([root(i) for i in key[faces][:, 0]])

    body = F[~staff_faces]
    label = pieces(body)
    names, count = np.unique(label, return_counts=True)
    print("pieces of the body:", sorted(count.tolist(), reverse=True)[:8])
    body = body[np.isin(label, names[count > 100])]
    staff = F[staff_faces]

    # ---- which part of the body is an arm
    x = np.abs(P[:, 0]) / SCALE
    y = P[:, 1] / SCALE
    border = np.interp(y, [0.40, 0.50, 0.65, 0.75, 0.85, 0.95, 1.05, 1.15, 1.17], [0.42, 0.36, 0.30, 0.25, 0.215, 0.185, 0.14, 0.125, 0.30])
    arm = (x > border) & (y < 1.19) & (y > 0.40) & ((y > 0.62) | (P[:, 2] > 0.03))  # the coat is behind
    crossing = (arm[body].sum(1) % 3 != 0) & (P[body][:, :, 1].mean(1) / SCALE < 1.02)
    print("wrong bridges between arm and body:", crossing.sum())
    body = body[~crossing]

    weights = np.zeros((len(P), len(BONES)))
    side = (P[:, 0] < 0).astype(int)  # 0 left, 1 right
    pick = lambda name: np.array([B[name + "Left"], B[name + "Right"]])[side]
    row = np.arange(len(P))

    # Trunk, head and the plates on the shoulders.
    bend = ramp(0.90, 1.02, P[:, 1])
    weights[:, B["hips"]] = 1 - bend
    weights[:, B["chest"]] = bend
    turn = ramp(1.225, 1.30, y + 0.10 * (x < 0.105) * ramp(1.24, 1.30, y)) * (1 - ramp(0.105, 0.135, x) * (y < 1.42))
    for name in ("hips", "chest"):
        weights[:, B[name]] *= 1 - turn
    weights[:, B["head"]] = turn
    plate = ramp(0.10, 0.24, x) * ramp(1.12, 1.17, y) * (1 - turn) * 0.55
    weights *= (1 - plate)[:, None]
    weights[row, pick("upperArm")] += plate

    # Arms, with sleeves that hang from them.
    rest = [np.eye(4) for _ in BONES]
    for s, name in enumerate(("Left", "Right")):
        shoulder, elbow, fist = point["shoulder"][s], point["elbow"][s], point["fist"][s]
        mine = arm & (side == s)
        d1, t1 = to_segment(P, shoulder, elbow)
        d2, t2 = to_segment(P, elbow, fist)
        fore = ramp(-0.045, 0.045, d1 - d2)
        line = elbow + t2[:, None] * (fist - elbow)
        drop = (line[:, 1] - P[:, 1]) + 0.5 * np.maximum(0, np.abs(P[:, 0] - line[:, 0]) - 0.06)
        hang = ramp(0.075, 0.26, drop) * 0.92 * np.maximum(fore, ramp(0.10, 0.20, drop))
        hand = (np.linalg.norm(P - fist, axis=1) < 0.075) & skin
        hang[hand] = 0
        fore[hand] = 1
        top = 0.45 * (1 - ramp(0.0, 0.35, t1)) * (1 - fore)  # the shoulder itself moves less
        w = np.zeros_like(weights)
        w[:, B["chest"]] = top
        w[:, B["upperArm" + name]] = (1 - fore) * (1 - top) * (1 - hang)
        w[:, B["forearm" + name]] = fore * (1 - hang)
        w[:, B["sleeve" + name]] = hang
        w[:, B["chest"]] *= 1 - hang
        weights[mine] = w[mine]
        # Bones: y goes back to the shoulder, x is the hinge of the elbow, z the side of the thumb.
        y1 = unit(shoulder - elbow)
        down = fist - elbow
        z1 = unit(down - (down @ y1) * y1)
        rest[B["upperArm" + name]] = frame(shoulder, np.cross(y1, z1), y1 * np.linalg.norm(shoulder - elbow) / UPPER, z1)
        y2 = unit(elbow - fist)
        thumb = way if s == 1 else -way
        z2 = unit(thumb - (thumb @ y2) * y2)
        rest[B["forearm" + name]] = frame(elbow, np.cross(y2, z2), y2 * np.linalg.norm(elbow - fist) / GRIP, z2)
        tip = P[mine & (hang > 0.8)].mean(0)
        y3 = unit(elbow - tip)
        z3 = unit(np.array([0, 0, 1.0]) - y3[2] * y3)
        rest[B["sleeve" + name]] = frame(elbow, np.cross(y3, z3), y3, z3)
        # Legs stand wide apart.
        sign = 1 - 2 * s
        hip, ankle = np.array([0.143 * sign, 0.90, -0.030]), np.array([0.246 * sign, 0.087, -0.102])
        up = unit(hip - ankle)
        ahead = unit(np.array([0, 0, 1.0]) - up[2] * up)
        knee = hip + (ankle - hip) * 0.43 / 0.815
        grow = np.linalg.norm(hip - ankle) / 0.815
        rest[B["thigh" + name]] = frame(hip, np.cross(up, ahead), up * grow, ahead)
        rest[B["shin" + name]] = frame(knee, np.cross(up, ahead), up * grow, ahead)
        rest[B["foot" + name]] = moved(*ankle)
    rest[B["hips"]] = moved(0, 0.93, 0)
    rest[B["chest"]] = moved(0, 0.975, 0)
    rest[B["head"]] = moved(0, 1.347, 0, 1.14)
    for name in ("FrontLeft", "FrontRight", "BackLeft", "BackRight"):
        rest[B["skirt" + name + "0"]] = moved(0, 0.93, 0)
        rest[B["skirt" + name + "1"]] = moved(0, 0.93 - 0.36, 0)

    # The robe below the belt. Four panels move it, the same way as the built-in robes.
    # Below it are real legs: tubes around a line from the ankle to the hip.
    along = np.interp(y, [0.10, 0.16, 0.40, 0.60], [0.213, 0.203, 0.174, 0.145])
    behind = np.interp(y, [0.10, 0.16, 0.40, 0.60], [-0.092, -0.100, -0.071, -0.046])
    tube = np.hypot(x - along, P[:, 2] / SCALE + MIDDLE[2] - behind) < np.interp(y, [0.12, 0.15, 0.17, 0.24, 0.34, 0.60], [0.085, 0.058, 0.050, 0.058, 0.076, 0.080])
    boot = (y < 0.112) | (tube & (y < 0.56))
    down = 0.95 - P[:, 1]
    robe = ~arm & (down > 0) & ~boot
    angle = np.arctan2(P[:, 0], P[:, 2] + 0.02)
    left = ramp(-0.34, 0.34, np.sin(angle))
    back = 1 - ramp(-0.34, 0.34, np.cos(angle))
    low = ramp(0.20, 0.50, down)
    held = 1 - ramp(0.02, 0.16, down)
    skirt = np.zeros_like(weights)
    skirt[:, B["hips"]] = held
    for name, share in (("FrontLeft", left * (1 - back)), ("FrontRight", (1 - left) * (1 - back)), ("BackLeft", left * back), ("BackRight", (1 - left) * back)):
        skirt[:, B["skirt" + name + "0"]] = share * (1 - low) * (1 - held)
        skirt[:, B["skirt" + name + "1"]] = share * low * (1 - held)
    weights[robe] = skirt[robe]
    foot = 1 - ramp(0.095, 0.150, P[:, 1])
    knee_ = ramp(0.43, 0.55, P[:, 1])
    top = 0.6 * ramp(0.58, 0.70, P[:, 1])
    weights[boot] = 0
    weights[row[boot], pick("foot")[boot]] = foot[boot]
    weights[row[boot], pick("shin")[boot]] = ((1 - foot) * (1 - knee_))[boot]
    weights[row[boot], pick("thigh")[boot]] = ((1 - foot) * knee_ * (1 - top))[boot]
    weights[boot, B["hips"]] = top[boot]

    # Neighbours share a little, so no edge is hard. Fists, boots and staff stay as they are.
    edges = np.concatenate([body[:, [0, 1]], body[:, [1, 2]], body[:, [2, 0]]])
    size = key.max() + 1
    mean = np.zeros((size, len(BONES)))
    np.add.at(mean, key, weights)
    mean /= np.maximum(1, np.bincount(key, minlength=size))[:, None]
    fixed = np.zeros(size, bool)
    fixed[key[boot | (skin & arm)]] = True
    link = key[edges]
    # A sleeve that touches the robe must not pull at it.
    group = np.zeros(size, int)
    group[key[arm]] = 1
    group[key[boot]] = 2
    link = link[(group[link[:, 0]] == group[link[:, 1]]) | (mean[link[:, 0], B["chest"]] > 0.05)]
    number = np.maximum(1, np.bincount(link.ravel(), minlength=size))[:, None]
    for _ in range(6):
        total = np.zeros_like(mean)
        np.add.at(total, link[:, 0], mean[link[:, 1]])
        np.add.at(total, link[:, 1], mean[link[:, 0]])
        mean = np.where(fixed[:, None], mean, 0.5 * mean + 0.5 * total / number)
    # The robe has a lining close behind the cloth. Both layers get the same weights, so the lining stays inside.
    spot = np.zeros((size, 3))
    spot[key] = P
    cloth = np.zeros(size, bool)
    cloth[key[robe]] = True
    cloth &= group == 0
    ids = np.flatnonzero(cloth)
    tree = cKDTree(spot[ids])
    together = np.array([mean[ids[near]].mean(0) for near in tree.query_ball_point(spot[ids], 0.055)])
    rim = ramp(0.02, 0.10, 0.95 - spot[ids, 1])[:, None]
    mean[ids] = mean[ids] * (1 - rim) + together * rim
    # The lining also moves a little further inside.
    facing = np.zeros((size, 3))
    np.add.at(facing, key, N)
    facing = facing[ids] / np.maximum(1e-6, np.linalg.norm(facing[ids], axis=1))[:, None]
    out = spot[ids] * (1, 0, 1)
    out /= np.maximum(1e-6, np.linalg.norm(out, axis=1))[:, None]
    inside = ramp(0.15, 0.60, -(facing * out).sum(1))
    shift = np.zeros((size, 3))
    shift[ids] = facing * (0.016 * inside * rim[:, 0])[:, None]
    P = P + shift[key]
    weights = mean[key]

    # ---- close the holes where the staff went through the fists
    P, N, UV, weights = list(P), list(N), list(UV), list(weights)
    count = {}
    for f in body:
        for i, j in ((f[0], f[1]), (f[1], f[2]), (f[2], f[0])):
            e = (key[i], key[j])
            count[e] = (i, j)
    border_edges = {e[0]: (e[1], ij) for e, ij in count.items() if (e[1], e[0]) not in count}
    extra = []
    seen = set()
    skin_uv = UV[int(np.where(skin & (np.linalg.norm(np.array(P) - point["fist"][1], axis=1) < 0.06))[0][0])]
    for first in list(border_edges):
        loop, at = [], first
        while at in border_edges and at not in seen:
            seen.add(at)
            loop.append(border_edges[at][1])
            at = border_edges[at][0]
        if len(loop) < 3 or len(loop) > 120:
            continue
        ids = [i for i, _ in loop]
        middle = np.mean([P[i] for i in ids], axis=0)
        nearest = min(np.linalg.norm(middle - point["fist"][s]) for s in (0, 1))
        new = len(P)
        P.append(middle)
        N.append(unit(np.sum([N[i] for i in ids], axis=0) + 1e-6))
        UV.append(skin_uv if nearest < 0.12 else UV[ids[0]])
        weights.append(np.mean([weights[i] for i in ids], axis=0))
        extra += [(j, i, new) for i, j in loop]
    print("closed holes with", len(extra), "triangles")

    # ---- the staff in its own space: the fist holds 0, the knob points to +y
    grip = (point["fist"][1] - center) @ way
    y4 = -way
    z4 = unit(np.array([0, 0, 1.0]) - y4[2] * y4)
    own = np.linalg.inv(frame(center + way * grip, np.cross(y4, z4), y4, z4))
    # Of the rod only the end with the knob is used. The rest is made new and round.
    along = (own[:3, :3] @ np.array(P)[:len(key)].T + own[:3, 3:4])[1]
    staff = staff[(along[staff] > 0.36).all(1)]
    ids = np.unique(staff)
    base = len(P)
    swap = np.zeros(len(N), int)
    for k, i in enumerate(ids):
        swap[i] = base + k
        P.append((own @ [*P[i], 1])[:3])
        N.append(own[:3, :3] @ N[i])
        UV.append(UV[i])
        w = np.zeros(len(BONES))
        w[B["staff"]] = 1
        weights.append(w)
    staff = [tuple(swap[i] for i in f) for f in staff]
    lengths = np.append(np.array(P[base:])[:, 1], -0.93)
    black_uv = UV[int(np.where(near & (np.abs(along[:len(near)] + 0.1) < 0.05))[0][0])]
    first = len(P)
    # A clean rod through both fists.
    for level in np.linspace(lengths.min() + 0.004, 0.41, 9):
        for k in range(10):
            a_ = 2 * np.pi * k / 10
            n_ = np.array([np.cos(a_), 0, np.sin(a_)])
            P.append(n_ * 0.0215 + [0, level, 0])
            N.append(n_)
            UV.append(black_uv)
            w = np.zeros(len(BONES))
            w[B["staff"]] = 1
            weights.append(w)
    for r in range(8):
        for k in range(10):
            p, q = first + r * 10 + k, first + r * 10 + (k + 1) % 10
            staff += [(p, q + 10, q), (p, p + 10, q + 10)]
    print("staff from", lengths.min().round(2), "to", lengths.max().round(2))

    # ---- write
    P, N, UV, weights = np.array(P), unit(np.array(N) + 1e-9), np.array(UV), np.array(weights)
    best = np.argsort(-weights, axis=1)[:, :4]
    share = np.take_along_axis(weights, best, 1)
    share /= share.sum(1, keepdims=True)
    best[share < 1e-4] = 0
    robe_faces = np.concatenate([body, np.array(extra, int)])
    staff_faces = np.array(staff, int)
    lit = np.asarray(image.resize((512, 512), Image.LANCZOS)) / 255.0
    r, g, b_ = lit[..., 0], lit[..., 1], lit[..., 2]
    flame = ramp(0.80, 0.93, r) * ramp(0.42, 0.65, r - b_) * np.maximum(ramp(0.55, 0.75, g), ramp(0.55, 0.70, r - g) * 0.8 + 0.2)
    glow = Image.fromarray((np.clip(lit * flame[..., None], 0, 1) * 255).astype("u1"))
    packed = io.BytesIO()
    glow.save(packed, "PNG", optimize=True)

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

    def shape(faces, name):
        used, small = np.unique(faces, return_inverse=True)
        n = len(used)
        q = P[used].astype("<f4")
        return {"name": name, "primitives": [{"material": 0, "indices": add(small.ravel().astype("<u4").tobytes(), componentType=5125, count=small.size, type="SCALAR"), "attributes": {
            "POSITION": add(q.tobytes(), componentType=5126, count=n, type="VEC3", min=q.min(0).tolist(), max=q.max(0).tolist()),
            "NORMAL": add(N[used].astype("<f4").tobytes(), componentType=5126, count=n, type="VEC3"),
            "TEXCOORD_0": add(UV[used].astype("<f4").tobytes(), componentType=5126, count=n, type="VEC2"),
            "JOINTS_0": add(best[used].astype("u1").tobytes(), componentType=5121, count=n, type="VEC4"),
            "WEIGHTS_0": add(share[used].astype("<f4").tobytes(), componentType=5126, count=n, type="VEC4")}}]}

    meshes = [shape(robe_faces, "Fire Mage"), shape(staff_faces, "Fire Staff")]
    inverse = add(np.array([np.linalg.inv(m).T for m in rest]).astype("<f4").tobytes(), componentType=5126, count=len(rest), type="MAT4")
    pictures = [add(picture), add(packed.getvalue())]
    # In other programs the skeleton shows the pose of the statue.
    nodes = [{"name": "totoyo." + name, "matrix": m.T.ravel().round(6).tolist()} for name, m in zip(BONES, rest)]
    nodes += [{"name": m["name"], "mesh": i, "skin": 0} for i, m in enumerate(meshes)]
    tree = {"asset": {"version": "2.0", "generator": "ToToYo tools/rig_fire_mage.py"}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": meshes,
            "skins": [{"joints": list(range(len(BONES))), "inverseBindMatrices": inverse}],
            "materials": [{"name": "Fire Mage", "doubleSided": True, "emissiveFactor": [1, 1, 1], "emissiveTexture": {"index": 1},
                           "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.55}}],
            "textures": [{"source": 0}, {"source": 1}], "images": [{"bufferView": i, "mimeType": "image/png"} for i in pictures],
            "accessors": accessors, "bufferViews": views, "buffers": [{"byteLength": len(binary)}]}
    text = json.dumps(tree, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    binary += b"\0" * (-len(binary) % 4)
    with open(target, "wb") as f:
        f.write(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(binary)) + struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(binary), 0x4E4942) + binary)
    print("written:", len(robe_faces) + len(staff_faces), "triangles")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
