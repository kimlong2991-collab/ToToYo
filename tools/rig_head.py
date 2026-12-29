#!/usr/bin/env python3
"""Turns the bust of a man into the head of the male hero.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/rig_head.py face.glb ./simplify content/characters/male_head.glb

The clothes of the game stay as they are, only head and hair come from the file. The hair of the bust ends in a flat
cut: here it gets longer, runs out in points, and follows the bones of the hair. The alpha of the color picture tells
hair (0) from the rest (1), so that hair colors work.
"""
import sys

import cv2
import numpy as np
from PIL import Image

from glb_kit import Source, Target, at, dress, islands, lighter, pieces, ramp, sewn, turned, unit, welded

HEAD_SCALE = 1.14
HEAD = np.array([0, 1.347, 0])
SIZE, CHIN = 0.318, -0.354             # of the bust: one meter of the head for this much, and where the chin is
KNOT_ROOT, STEP = np.array([0.0, 0.235, -0.074]), 0.165  # like kHairRoot and kHairStep in character/skeleton.h
FORMS = ((15000, ""), (4200, "_LOD1"), (1100, "_LOD2"))
JOINTS = ["totoyo.head", "totoyo.hair0", "totoyo.hair1", "totoyo.hair2", "totoyo.hair3"]


def main(source, program, target):
    s = Source(source)
    p = s.parts[0]
    P, N, UV, F = turned(-1, p["place"]), turned(-1, p["normal"]), p["uv"], p["tri"]
    color = np.asarray(s.picture(1)).astype(np.float32) / 255
    high, wide = color.shape[:2]
    soft = cv2.GaussianBlur(color, (0, 0), 2.0)
    r, g, b = soft[..., 0], soft[..., 1], soft[..., 2]
    top, low = soft.max(2), soft.min(2)
    # Hair is dark and has almost no color. Ribbon, gold and skin are not.
    dark = (top < 0.50) & (top - low < 0.16) & (r < b * 1.45 + 0.03)
    # The flat end and the stand below the neck, which is grey.
    n = unit(np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]))
    middle = P[F].mean(1)
    spot = np.clip(UV[F].mean(1), 0, 0.9999)
    tone = soft[(spot[:, 1] * high).astype(int), (spot[:, 0] * wide).astype(int)]
    grey = (np.ptp(tone, axis=1) < 0.07) & (tone.max(1) > 0.17) & (middle[:, 1] < -0.43)
    grey |= (middle[:, 1] < -0.455) & (np.abs(middle[:, 0]) < 0.20) & (middle[:, 2] > -0.27)
    F = F[~(((np.abs(n[:, 1]) > 0.75) & (middle[:, 1] < -0.470)) | (middle[:, 1] < -0.4985) | grey)]
    q, tri = sewn(*welded(P, F), 0.003)
    name = pieces(tri, len(q))
    tri = tri[np.bincount(name)[name] > 60]
    from scipy.spatial import cKDTree
    where = np.clip(UV[cKDTree(P).query(q)[1]], 0, 0.9999)
    hair = cv2.GaussianBlur(dark.astype(np.float32), (0, 0), 3)[(where[:, 1] * high).astype(int), (where[:, 0] * wide).astype(int)]
    # Eyes and brows are dark too, but they belong to the face.
    face = (np.abs(q[:, 0]) < 0.19) & (q[:, 2] > 0.13) & (q[:, 1] < 0.12) & (q[:, 1] > CHIN - 0.02)
    hair = np.where(face, 0, hair)
    x, y, z = q.T
    about = 1 + 7.0 * face + 2.5 * ((y > 0.24) & (hair < 0.4))
    high_form = (P, N, UV, F, islands(P, UV, F))

    def local(c, h):
        """To meters of the head, and the longer hair."""
        x, y, z = c.T
        a = np.arctan2(x, -z)
        back = h * ramp(0.06, -0.10, z)            # behind the ears it goes down the back
        fall = ramp(-0.10, -0.50, y)
        strand = 0.5 + 0.5 * np.sin(a * 17 + 2.0 * np.sin(a * 5)) * np.cos(a * 7.3 + z * 20)
        longer = fall ** 1.6 * (back * (0.62 + 0.42 * strand) + (h - back) * 0.16 * strand)
        thin = 1 - 0.42 * back * fall ** 2
        out = np.stack([x * thin, y - longer, z * (1 - 0.30 * back * fall)], 1)
        # Below the neck it must lie behind the shoulders.
        d = np.stack([out[:, 0], out[:, 1] - CHIN, out[:, 2]], 1) * SIZE + [0, 0.103, -0.012]
        below = ramp(0.11, -0.05, d[:, 1]) * ramp(0.02, -0.03, d[:, 2]) * h
        d[:, 2] -= 0.078 * below
        return d

    def follow(d, h):
        w = np.zeros((len(d), 5))
        hang = h * ramp(0.10, -0.02, d[:, 1]) * ramp(0.01, -0.03, d[:, 2])
        t = np.clip((KNOT_ROOT[1] - d[:, 1]) / STEP, 0, 3.999)
        for k in range(4):
            w[:, 1 + k] = hang * np.clip(1 - np.abs(t - 0.5 - k), 0, 1)
        w[:, 4] += hang * (t > 3.5)
        w[:, 1:] *= np.minimum(1, hang / np.maximum(1e-6, w[:, 1:].sum(1)))[:, None]
        w[:, 0] = 1 - w[:, 1:].sum(1)
        return w

    def curtain(across, along):
        """Hair behind the neck, where the bust has none."""
        u, v = np.meshgrid(np.linspace(0, 1, across), np.linspace(0, 1, along), indexing="ij")
        places, tris, uvs = [], [], []
        for layer in range(2):
            x = (u - 0.5) * (0.150 - 0.02 * layer) * (1 - 0.30 * v)
            end = 0.44 + 0.05 * np.sin(u * 23 + layer * 2) + 0.03 * np.sin(u * 61)
            y = 0.205 - 0.02 * layer - v * end
            z = -0.088 - 0.014 * layer - 0.062 * ramp(0.12, -0.05, y) + 0.030 * (np.abs(u - 0.5) * 2) ** 2 + 0.004 * np.sin(u * 40 + layer)
            number = np.arange(across * along).reshape(across, along) + layer * across * along
            a, b, c, d = number[:-1, :-1].ravel(), number[1:, :-1].ravel(), number[1:, 1:].ravel(), number[:-1, 1:].ravel()
            places.append(np.stack([x, y, z], -1).reshape(-1, 3)), uvs.append(np.stack([u, v], -1).reshape(-1, 2)), tris.append(np.vstack([np.column_stack([a, b, c]), np.column_stack([a, c, d])]))
        d = np.vstack(places)
        n = unit(np.column_stack([d[:, 0] * 6, np.full(len(d), 0.15), np.full(len(d), -1.0)]))
        return d, n, np.vstack(uvs), np.vstack(tris)

    def strands():
        rng = np.random.default_rng(7)
        line = np.zeros(128)
        for size, k in ((128, 0.5), (48, 0.6), (16, 0.5)):
            line += np.interp(np.linspace(0, size, 128), np.arange(size + 1), rng.random(size + 1)) * k
        line = (line - line.min()) / np.ptp(line)
        rows = np.linspace(0, 1, 128)[:, None]
        light = 0.35 + 0.65 * line[None] * (1 - 0.35 * rows)
        return Image.fromarray((np.dstack([light * 0.235, light * 0.200, light * 0.275, np.full((128, 128), 0.004)]) * 255 + 0.5).astype(np.uint8), "RGBA")

    grow = np.diag([HEAD_SCALE] * 3 + [1.0])
    rest = [at(*HEAD) @ grow] + [at(*HEAD) @ grow @ at(*KNOT_ROOT) @ at(0, -STEP * k, 0) for k in range(4)]
    out = Target(list(zip(JOINTS, rest)))
    # A little warmer and lighter skin, so that the hands of the game fit to it.
    mask = 1 - np.clip(cv2.GaussianBlur(dark.astype(np.float32), (0, 0), 1.2), 0, 1)
    pale = np.clip(color ** 0.86 * [1.05, 1.02, 0.97], 0, 1)
    done = color * (1 - mask[..., None]) + pale * mask[..., None]
    sheet = np.dstack([done, np.clip(mask, 0.004, 1)])
    shine = np.asarray(s.picture(2)).astype(np.float32) / 255
    form = np.dstack([np.zeros((high, wide)), np.clip(np.maximum(shine[..., 1], 0.62 * (1 - mask)), 0.38, 1), shine[..., 2] * (mask > 0.5)])
    out.material(out.picture(Image.fromarray((sheet * 255 + 0.5).astype(np.uint8), "RGBA")), out.picture(Image.fromarray((form * 255).astype(np.uint8)).resize((512, 512), Image.LANCZOS)))
    tress = out.material(out.picture(strands()), None, 0.0, 0.62)
    for (most, lod), across in zip(FORMS, (21, 11, 6)):
        c, f = lighter(q, tri, about, most, program)
        c = c[:, :3]
        first, uv, normal, f = dress(c, f, high_form)
        h = hair[cKDTree(q).query(c)[1]]
        d = local(c, h)
        out.mesh("Head" + lod, (d * HEAD_SCALE + HEAD)[first], normal[first], uv, f, follow(d, h)[first])
        d, n, uv, f = curtain(across, across)
        out.mesh("Tress" + lod, d * HEAD_SCALE + HEAD, n, uv, f, follow(d, np.ones(len(d))), tress)
    out.write(target, "ToToYo tools/rig_head.py")


if __name__ == "__main__":
    main(*sys.argv[1:4])
