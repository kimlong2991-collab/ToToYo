#!/usr/bin/env python3
"""Turns the figure of a turtle with a rider into an animal that players ride.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/rig_turtle.py figure.glb ./simplify content/models/turtle.glb

The figure is one solid piece. The tool takes the rider away, because a player sits there, lays a saddle cloth over the
place, and lets six legs, neck, head, lanterns and plants follow joints. The turtle looks to +z and stands on y = 0.
"""
import sys

import cv2
import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt, gaussian_filter, median_filter
from scipy.spatial import cKDTree

from glb_kit import Source, Target, at, dress, islands, lighter, pieces, ramp, sewn, turned, unit, welded

SIZE = 3.9    # meters for the length 1 of the figure
LOW = 0.3269  # its feet
FORMS = ((17000, ""), (5200, "_LOD1"), (1500, "_LOD2"))
# Hip and foot of the legs on its left side: front, middle, back.
LEGS = (((0.165, -0.105, 0.225), (0.215, -0.300, 0.310), 0.105), ((0.205, -0.130, -0.115), (0.320, -0.300, -0.165), 0.110), ((0.130, -0.160, -0.335), (0.180, -0.300, -0.425), 0.085))


def capsule(p, a, b, ra, rb):
    a, b = np.array(a), np.array(b)
    t = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - (a + t[:, None] * (b - a)), axis=1) / (ra + (rb - ra) * t), t


def rider(p):
    x, y, z = p.T
    both = np.column_stack([np.abs(x), y, z])
    r = (y > 0.128) & (z < 0.085) & ~((z < -0.06) & (y < 0.142))
    r |= (z < -0.14) & (y > 0.120) & (np.abs(x) < 0.09)
    r |= (z > -0.052) & (z < 0.062) & (y > 0.055) & (np.abs(x) < 0.085)
    r |= capsule(both, (0.035, 0.100, -0.005), (0.105, 0.060, 0.085), 0.064, 0.050)[0] < 1
    r |= capsule(both, (0.105, 0.060, 0.085), (0.185, -0.030, 0.135), 0.046, 0.028)[0] < 1
    r |= (both[:, 0] > 0.165) & (both[:, 0] < 0.262) & (z > 0.10) & (z < 0.205) & (y > -0.069) & (y < -0.028)
    r |= (z > -0.055) & (z < 0.050) & (y > 0.004) & (both[:, 0] > 0.04) & (both[:, 0] < 0.135)
    return r


CELLS, STEP = 170, 0.0045


def cell(x, z):
    return np.clip((x / STEP + CELLS / 2).astype(int), 0, CELLS - 1), np.clip(((z - 0.08) / STEP + CELLS / 2).astype(int), 0, CELLS - 1)


def ground(p, tri):
    """How high the back is at each place, without ropes and other thin things."""
    height = np.full((CELLS, CELLS), -9.0)
    c = np.vstack([p[tri].reshape(-1, 3), p[tri].mean(1)])
    c = c[(c[:, 1] < 0.075) & (c[:, 1] > -0.14) & (np.abs(c[:, 0]) < 0.37) & (np.abs(c[:, 2] - 0.08) < 0.37)]
    np.maximum.at(height, cell(c[:, 0], c[:, 2]), c[:, 1])
    near = distance_transform_edt(height < -5, return_distances=False, return_indices=True)
    height = height[tuple(near)]
    return gaussian_filter(np.maximum(gaussian_filter(median_filter(height, 9), 3), median_filter(height, 5) - 0.006), 1.6)


def sheet(shape, across, along, solid=False):
    u, v = np.meshgrid(np.linspace(0, 1, across), np.linspace(0, 1, along), indexing="ij")
    x, y, z = shape(u, v)
    top = np.stack([x, y, z], -1)
    n = np.cross(np.gradient(top, axis=1), np.gradient(top, axis=0)).reshape(-1, 3)
    out = -1 if solid and np.sum(n * (top.reshape(-1, 3) - top.reshape(-1, 3).mean(0))) < 0 else 1
    number = np.arange(across * along).reshape(across, along)
    a, b, c, d = number[:-1, :-1].ravel(), number[1:, :-1].ravel(), number[1:, 1:].ravel(), number[:-1, 1:].ravel()
    return top.reshape(-1, 3), unit(n * out), np.stack([u, v], -1).reshape(-1, 2), np.vstack([np.column_stack([a, c, b]), np.column_stack([a, d, c])])[:, ::out]


def saddle(height):
    """A cloth that lies on whatever is below it, a cushion behind the rider, and two reins."""
    def lay(u, v):
        x = (u - 0.5) * 0.50
        side = ramp(0.09, 0.17, np.abs(x))
        z = -0.062 + v * (0.176 + 0.092 * side)
        y = gaussian_filter(height[cell(x, z)], 1.2) + 0.015 - 0.010 * ramp(0.88, 1.0, np.abs(2 * u - 1)) - 0.008 * ramp(0.90, 1.0, np.abs(2 * v - 1))
        return x, y, z

    def cushion(u, v):
        a, b = u * 2 * np.pi, (v - 0.5) * np.pi
        power = lambda t, k: np.sign(t) * np.abs(t) ** k
        return 0.118 * power(np.cos(b), 0.35) * power(np.cos(a), 0.45), 0.088 + 0.050 * power(np.cos(b), 0.35) * power(np.sin(a), 0.6), -0.064 + 0.020 * power(np.sin(b), 0.7) - 0.10 * (0.05 * power(np.sin(a), 0.6))

    def rein(side):
        way = np.array([(0.040 * side, 0.145, 0.085), (0.052 * side, 0.090, 0.140), (0.075 * side, 0.025, 0.200), (0.098 * side, -0.030, 0.262), (0.108 * side, -0.085, 0.310)])
        def shape(u, v):
            t = u * (len(way) - 1)
            curve = lambda q: np.stack([np.interp(q, np.arange(len(way)), gaussian_filter(np.interp(np.linspace(0, 4, 41), np.arange(5), way[:, k]), 2, mode="nearest")[::10]) for k in range(3)], -1)
            m, d = curve(t), unit(curve(np.minimum(t + 0.05, 4)) - curve(np.maximum(t - 0.05, 0)))
            one = unit(np.cross(d, [1.0, 0.0, 0.0]))
            two = np.cross(d, one)
            r = 0.0052 * (1 + 0.12 * np.sin(u * 150 + v * 2 * np.pi))
            q = m + one * (np.cos(v * 2 * np.pi) * r)[..., None] + two * (np.sin(v * 2 * np.pi) * r)[..., None]
            return q[..., 0], q[..., 1], q[..., 2]
        return shape

    pieces_ = [sheet(lay, 45, 21), sheet(cushion, 25, 11, True), sheet(rein(1), 22, 7, True), sheet(rein(-1), 22, 7, True)]
    pieces_[1][2][:] = pieces_[1][2] * [1, 0.30] + [0, 0.03]
    for k in (2, 3):
        pieces_[k][2][:] = [0.5, 0.053]  # the gold of the border
    first = np.cumsum([0] + [len(q[0]) for q in pieces_])
    return np.vstack([q[0] for q in pieces_]), np.vstack([q[1] for q in pieces_]), np.vstack([q[2] for q in pieces_]), np.vstack([q[3] + f for q, f in zip(pieces_, first)])


def cloth():
    """Dark red silk with golden borders and a row of diamonds, 256 x 256. The width of the picture goes across the back."""
    v, u = np.mgrid[0:256, 0:256] / 255.0
    base = np.array([0.40, 0.055, 0.06])
    weave = 0.90 + 0.10 * np.sin(u * 800) * np.sin(v * 800) + np.random.default_rng(4).normal(0, 0.03, u.shape)
    c = base * weave[..., None]
    gold = np.array([0.78, 0.55, 0.22])
    edge = np.minimum(np.minimum(u, 1 - u) * 2.2, np.minimum(v, 1 - v))
    line = ((edge > 0.045) & (edge < 0.062)) | ((edge > 0.115) & (edge < 0.126))
    row = (edge > 0.062) & (edge < 0.115) & (np.abs((u * 34) % 1 - 0.5) + np.abs((v * 17) % 1 - 0.5) < 0.42)
    p, q = (u * 9) % 1 - 0.5, (v * 4.5) % 1 - 0.5
    flower = (edge > 0.14) & ((np.abs(np.abs(p) + np.abs(q) - 0.36) < 0.035) | (np.hypot(p, q) < 0.10 + 0.07 * np.abs(np.cos(2 * np.arctan2(q, p)))))
    shine = (0.75 + 0.25 * np.sin((u * 3 + v * 2) * 260))[..., None]
    for m in (line, row, flower):
        c = np.where(m[..., None], gold * shine, c)
    c *= (0.55 + 0.45 * ramp(0.0, 0.04, edge))[..., None]
    return Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8))


JOINTS = ["turtle.body", "turtle.neck", "turtle.head"] + [f"turtle.leg{i}{k}{s}" for i in range(3) for s in "LR" for k in "ab"] + ["turtle.lampL", "turtle.lampR", "turtle.plants", "turtle.tail"]


def rest():
    body = [at(0, -0.10, 0), at(0, -0.03, 0.235), at(0, 0.055, 0.345)]
    for hip, foot, _ in LEGS:
        for s in (1, -1):
            ankle = np.array(hip) + (np.array(foot) - hip) * 0.72
            body += [at(hip[0] * s, *hip[1:]), at(ankle[0] * s, *ankle[1:])]
    return body + [at(0.228, -0.002, -0.276), at(-0.228, -0.002, -0.276), at(0, 0.03, -0.36), at(0, -0.19, -0.40)]


def follow(p):
    x, y, z = p.T
    w = np.zeros((len(p), len(JOINTS)))
    free = np.ones(len(p))
    for i, (hip, foot, wide) in enumerate(LEGS):
        for s, sign in enumerate((1, -1)):
            r, t = capsule(p, (hip[0] * sign, *hip[1:]), (foot[0] * sign, *foot[1:]), wide, wide * 0.98)
            leg = ramp(0.10, 0.52, t) * (1 - ramp(0.92, 1.12, r)) * (x * sign > 0.05)
            leg = np.maximum(leg, ((y < -0.255) & (r < 1.25) & (x * sign > 0.08)).astype(float))
            low = ramp(0.58, 0.86, t)
            w[:, 3 + i * 4 + s * 2] = leg * (1 - low)
            w[:, 4 + i * 4 + s * 2] = leg * low
            free -= leg
    free = np.clip(free, 0, 1)
    neck = ramp(0.215, 0.315, z) * ramp(-0.17, -0.07, y) * free
    head = neck * ramp(0.300, 0.385, z) * ramp(-0.10, 0.0, y)
    w[:, 1], w[:, 2] = neck - head, head
    free = free - neck
    for k, sign in ((15, 1), (16, -1)):
        lamp = ((x * sign > 0.196) & (x * sign < 0.262) & (z < -0.244) & (z > -0.306) & (y > -0.070) & (y < -0.004)).astype(float) * free
        w[:, k] = lamp
        free = free - lamp
    plants = ramp(0.035, 0.12, y) * ramp(0.29, 0.335, -z) * free
    tail = (np.abs(x) < 0.05) * ramp(0.40, 0.47, -z) * (y < -0.15) * free
    w[:, 17], w[:, 18] = plants, tail
    w[:, 0] = np.clip(free - plants - tail, 0, 1)
    return w / w.sum(1, keepdims=True)


def main(source, program, target):
    s = Source(source)
    p = s.parts[0]
    P, N, UV, F = turned(-1, p["place"]), turned(-1, p["normal"]), p["uv"], p["tri"]
    gone = rider(P)[F].all(1)
    print("rider:", int(gone.sum()), "triangles")
    dense = F[~gone]
    q, tri = sewn(*welded(P, dense), 0.0035)
    name = pieces(tri, len(q))
    count = np.bincount(name)
    middle = np.array([q[tri[name == i]].reshape(-1, 3).mean(0) if count[i] else [0, 9, 0] for i in range(len(count))])
    lamps = (count > 1000) & (np.abs(middle[:, 0]) > 0.18) & (middle[:, 1] < 0)
    keep = lamps | (count > 6000)
    print("pieces kept:", count[keep])
    tri = tri[keep[name]]
    high = (P, N, UV, dense, islands(P, UV, dense))
    # What stands up out of the cloth: the last bits of the rider, and his reins.
    back = ground(q, tri)
    x, y, z = q.T
    over = (np.abs(x) < 0.25) & (z > -0.058) & (z < 0.245) & (y > back[cell(x, z)] + np.where(z < 0.11, 0.006, 0.016)) & (y < 0.2)
    over &= (np.abs(x) < 0.13) | (z < 0.20)
    tri = tri[~over[tri].any(1)]
    name = pieces(tri, len(q))
    tri = tri[np.bincount(name)[name] > 600]
    top, up, place, flat = saddle(back)
    x, y, z = q.T
    important = 1 + 5.0 * ((z > 0.30) & (y > -0.12)) + 0.8 * (y > -0.05)
    out = Target(list(zip(JOINTS, rest())))
    color = np.asarray(s.picture(1).resize((1536, 1536), Image.LANCZOS)).astype(float) / 255
    # A little lighter and clearer: the figure was made for a dark room.
    grey = color.mean(-1, keepdims=True)
    color = np.clip(np.maximum(0, grey + (color - grey) * 1.18) ** 0.84 * 1.06, 0, 1)
    form = np.asarray(s.picture(2).resize((512, 512), Image.LANCZOS)).astype(float)
    form = np.dstack([np.zeros((512, 512)), np.clip(form[..., 1], 110, 255), np.zeros((512, 512))]).astype(np.uint8)
    skin = out.material(out.picture(Image.fromarray((color * 255).astype(np.uint8))), out.picture(Image.fromarray(form)))
    silk = out.material(out.picture(cloth()), None, 0.15, 0.62)
    for most, lod in FORMS:
        c, f = lighter(q, tri, important, most, program)
        c = c[:, :3]
        first, uv, normal, f = dress(c, f, high)
        c, n = c[first], normal[first]
        out.mesh("Turtle" + lod, (c + [0, LOW, 0]) * SIZE, n, uv, f, follow(c), skin)
        seat = follow(top) * np.array([1, 1, 0] + [0] * 16)
        seat[:, 0] = 1 - seat[:, 1]
        if lod != "_LOD2":
            out.mesh("Saddle" + lod, (top + [0, LOW, 0]) * SIZE, up, place, flat, seat, silk)
    for m in out.rest:
        m[:3, 3] = (m[:3, 3] + [0, LOW, 0]) * SIZE
    out.write(target, "ToToYo tools/rig_turtle.py")


if __name__ == "__main__":
    main(*sys.argv[1:4])
