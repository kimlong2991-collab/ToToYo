#!/usr/bin/env python3
"""Makes the sailing ship of the sky out of a detailed model with hundreds of parts.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/make_ship.py ship.glb ./simplify content/models/ship.glb

All parts become one mesh with one picture, in three forms for near and far. The sails and flags get joints, so the wind
moves them. The bow looks to +z, the deck in the middle is at y = 0.
"""
import re
import sys

import numpy as np
from PIL import Image

from glb_kit import Source, Target, at, dress, facing, islands, lighter, pieces, ramp, turned, unit, welded

SIZE, DECK = 1.45, 3.05
SAILS, FLAGS = ("Fore_Sail", "Main_Angkor_Sail", "Mizzen_Sail"), ("Fore_Sail_Royal_Flag", "Main_Angkor_Sail_Royal_Flag", "Mizzen_Sail_Royal_Flag", "Stern_Royal_Flag")
# triangles for the wood and gold, for each sail, for each flag; parts smaller than this are left out
FORMS = ((30000, 700, 220, 0.10, ""), (9000, 260, 90, 0.34, "_LOD1"), (2600, 90, 30, 0.95, "_LOD2"))
W, H = 2048, 1024
JOINTS = ["ship.body"] + [f"ship.sail{i}" for i in range(3)] + [f"ship.flag{i}{k}" for i in range(4) for k in "abc"]


def main(source, program, target):
    s = Source(source)
    count = len(s.tree["materials"])
    looks = [s.color(i) for i in range(count)]
    sheet, form = np.zeros((H, W, 3)), np.zeros((H, W, 3))
    # Where each material is in the picture: x, y, wide, high.
    room, x = {}, 0
    for i, (tint, picture, metal, rough, name) in enumerate(looks):
        if picture is not None and "Pennant" not in name:
            room[i] = (x, 0, 512, 512)
            x += 512
        elif picture is not None:
            room[i] = (0, 512, 1024, 512)
    x = 1024
    for i, look in enumerate(looks):
        if look[1] is None:
            room[i] = (x, 512, 64, 64)
            x += 64
    for i, (tint, picture, metal, rough, name) in enumerate(looks):
        a, b, w, h = room[i]
        image = np.ones((h, w, 3)) if picture is None else np.asarray(s.picture(picture).resize((w, h), Image.LANCZOS)) / 255.0
        lift = 0.90 if "Gold" in name else 0.72  # clearer in the open sky
        sheet[b:b + h, a:a + w] = np.clip(image * tint, 0, 1) ** lift
        form[b:b + h, a:a + w] = (0, np.clip(rough, 0.25, 1), metal * 0.85)
    for p in s.parts:
        p["place"], p["normal"] = turned(1, p["place"]), turned(1, p["normal"])
        p["tri"] = facing(p["place"], p["normal"], p["tri"])
        a, b, w, h = room[p["material"]]
        uv = p["uv"] if looks[p["material"]][1] is not None else np.full((len(p["place"]), 2), 0.5)
        lo, hi = uv.min(0), uv.max(0)
        if (lo < -0.01).any() or (hi > 1.01).any():
            uv = np.abs((uv + 1) % 2 - 1)  # mirrored, so nothing is cut
        uv = np.clip(uv, 0.004, 0.996)
        p["uv"] = (uv * [w, h] + [a, b]) / [W, H]
    out = Target([(n, np.eye(4)) for n in JOINTS])

    def joined(some):
        first = np.cumsum([0] + [len(p["place"]) for p in some])
        return (np.vstack([p["place"] for p in some]), np.vstack([p["normal"] for p in some]), np.vstack([p["uv"] for p in some]), np.vstack([p["tri"] + f for p, f in zip(some, first)]))

    def light(group, most):
        P, N, UV, F = group
        q, t = welded(P, F)
        c, f = lighter(q, t, np.ones(len(q)), most, program)
        c = c[:, :3]
        first, uv, normal, f = dress(c, f, (P, N, UV, F, islands(P, UV, F)))
        return c[first], normal[first], uv, f

    flags = [joined([p for p in s.parts if p["name"] == n]) for n in FLAGS]
    cloths = [joined([p for p in s.parts if p["name"].startswith(n + "_") and re.search("Cloth|Boltrope", p["name"])]) for n in SAILS]
    rest = [p for p in s.parts if p["name"] not in FLAGS and not re.search("Sail.*(Cloth|Boltrope)", p["name"])]
    # A flag hangs at its front edge and streams to the stern. In the game the ship sails to +z.
    for i, f in enumerate(flags):
        hi, lo = f[0].max(0), f[0].min(0)
        for k in range(3):
            out.rest[4 + i * 3 + k] = at((hi[0] + lo[0]) / 2, (hi[1] + lo[1]) / 2, hi[2] - (hi[2] - lo[2]) * (0.08 + 0.30 * k))
    for i, f in enumerate(cloths):
        out.rest[1 + i] = at(*f[0].mean(0))
    for wood, sail, flag, small, lod in FORMS:
        places, normals, uvs, tris, weights = [], [], [], [], []
        base = 0

        def add(piece, weight):
            nonlocal base
            c, n, uv, f = piece
            places.append(c), normals.append(n), uvs.append(uv), tris.append(f + base), weights.append(weight(c))
            base += len(c)

        def stiff(c):
            w = np.zeros((len(c), len(JOINTS)))
            w[:, 0] = 1
            return w

        chosen = [p for p in rest if np.linalg.norm(np.ptp(p["place"], axis=0)) > small]
        total = sum(len(p["tri"]) for p in chosen)
        for m in range(count):
            some = [p for p in chosen if p["material"] == m]
            if some:
                own = sum(len(p["tri"]) for p in some)
                add(light(joined(some), max(24, int(wood * own / total))), stiff)
        for i, group in enumerate(cloths):
            lo, hi = group[0].min(0), group[0].max(0)

            def belly(c, i=i, lo=lo, hi=hi):
                w = stiff(c)
                a, b = (c[:, 2] - lo[2]) / (hi[2] - lo[2]) * 2 - 1, (c[:, 1] - lo[1]) / (hi[1] - lo[1]) * 2 - 1
                w[:, 1 + i] = np.clip((1 - a ** 2) * (1 - b ** 4), 0, 1)
                w[:, 0] = 1 - w[:, 1 + i]
                return w
            add(light(group, sail), belly)
        for i, group in enumerate(flags):
            lo, hi = group[0].min(0), group[0].max(0)

            def stream(c, i=i, lo=lo, hi=hi):
                t = (hi[2] - c[:, 2]) / (hi[2] - lo[2])
                w = np.zeros((len(c), len(JOINTS)))
                one, two, three = ramp(0.0, 0.16, t), ramp(0.26, 0.50, t), ramp(0.56, 0.80, t)
                w[:, 0], w[:, 4 + i * 3], w[:, 5 + i * 3], w[:, 6 + i * 3] = 1 - one, one - two, two - three, three
                return w
            add(light(group, flag), stream)
        out.mesh("Ship" + lod, (np.vstack(places) - [0, DECK, 0]) * SIZE, np.vstack(normals), np.vstack(uvs), np.vstack(tris), np.vstack(weights), 0)
    for m in out.rest[1:]:
        m[:3, 3] = (m[:3, 3] - [0, DECK, 0]) * SIZE
    color = out.picture(Image.fromarray((np.clip(sheet, 0, 1) * 255).astype(np.uint8)))
    out.material(color, out.picture(Image.fromarray((form * 255).astype(np.uint8)).resize((W // 4, H // 4), Image.NEAREST)))
    out.write(target, "ToToYo tools/make_ship.py")


if __name__ == "__main__":
    main(*sys.argv[1:4])
