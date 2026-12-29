#!/usr/bin/env python3
"""Makes the haunted house of the Forest map ready for phones.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/make_haunted_house.py house.glb ./simplify content/models/haunted.glb

It cuts the closed door open (the game builds real rooms behind it, see WorldMap::buildHaunted),
opens the fence in two places, makes a near and a far form, shrinks the pictures and adds one for the
light in the windows. Needs numpy and Pillow. One unit of the file is 64 meters in the game.
"""
import io
import json
import os
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

Image.MAX_IMAGE_PIXELS = None
SCALE, GROUND = 64.0, 0.022


def load(path):
    data = open(path, "rb").read()
    n = struct.unpack("<I", data[12:16])[0]
    tree = json.loads(data[20:20 + n])
    start = 28 + n

    def numbers(index):
        a = tree["accessors"][index]
        v = tree["bufferViews"][a["bufferView"]]
        width = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        kind = {5126: "<f4", 5123: "<u2", 5125: "<u4"}[a["componentType"]]
        at = start + v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(data, kind, a["count"] * width, at).reshape(-1, width)

    def picture(index):
        v = tree["bufferViews"][tree["images"][tree["textures"][index]["source"]]["bufferView"]]
        return Image.open(io.BytesIO(data[start + v.get("byteOffset", 0):][:v["byteLength"]])).convert("RGB")

    p = tree["meshes"][0]["primitives"][0]
    a = p["attributes"]
    m = tree["materials"][p["material"]]
    turn = lambda v: np.stack([v[:, 0], -v[:, 2], v[:, 1]], 1).astype("f8")
    return (turn(numbers(a["POSITION"])), turn(numbers(a["NORMAL"])), numbers(a["TEXCOORD_0"]).astype("f8"), numbers(p["indices"]).reshape(-1, 3).astype("i8"),
            picture(m["pbrMetallicRoughness"]["baseColorTexture"]["index"]), picture(m["normalTexture"]["index"]))


def split(place, normal, uv, tri, which):
    """Cuts every chosen triangle into four."""
    a, b, c = tri[which].T
    n = len(place)
    k = len(a)
    mid = lambda v, i, j: (v[i] + v[j]) / 2
    more = [np.concatenate([v, mid(v, a, b), mid(v, b, c), mid(v, c, a)]) for v in (place, normal, uv)]
    ab, bc, ca = n + np.arange(k), n + k + np.arange(k), n + 2 * k + np.arange(k)
    new = np.concatenate([np.stack(t, 1) for t in ((a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca))])
    return (*more, np.concatenate([tri[~which], new]))


def simplify(tool, place, tri, most):
    with tempfile.TemporaryDirectory() as folder:
        a, b = os.path.join(folder, "a"), os.path.join(folder, "b")
        with open(a, "wb") as f:
            f.write(struct.pack("<2i", len(place), len(tri)))
            f.write(np.concatenate([place, np.ones((len(place), 1))], 1).astype("<f4").tobytes())
            f.write(tri.astype("<i4").tobytes())
        subprocess.run([tool, a, b, str(most)], check=True)
        data = open(b, "rb").read()
    n, m = struct.unpack("<2i", data[:8])
    corners = np.frombuffer(data, "<f4", n * 4, 8).reshape(-1, 4)
    return corners[:, :3].astype("f8"), corners[:, 3].astype("i8"), np.frombuffer(data, "<i4", m * 3, 8 + 16 * n).reshape(-1, 3)


def main(source, tool, target):
    place, normal, uv, tri, color, bumps = load(source)
    place[:, 1] -= place[:, 1].min()

    def inside(t, low, high):
        c = place[t].mean(1)
        return ((c > low) & (c < high)).all(1)

    # The door and what is just behind and around it.
    door = np.array([-0.0245, 0.0800, 0.085]), np.array([0.0255, 0.186, 0.1285])
    for _ in range(4):
        t = place[tri]
        near = (t.max(1) > door[0]).all(1) & (t.min(1) < door[1]).all(1)
        long = np.linalg.norm(t - np.roll(t, 1, 1), axis=2).max(1) > 0.006
        place, normal, uv, tri = split(place, normal, uv, tri, near & long)
    c = place[tri].mean(1)
    arch = c[:, 1] < 0.150 + np.sqrt(np.maximum(0, 1 - ((c[:, 0] - 0.0005) / 0.025) ** 2)) * 0.036
    gone = inside(tri, *door) & arch
    # Two gaps in the fence.
    gone |= inside(tri, np.array([0.075, 0.034, 0.10]), np.array([0.135, 0.15, 0.20]))
    gone |= inside(tri, np.array([-0.02, 0.034, -0.40]), np.array([0.045, 0.15, -0.262]))
    tri = tri[~gone]
    place = (place - [0, GROUND, 0]) * SCALE
    print("without the door:", len(tri), "triangles")

    blob, views, access = bytearray(), [], []

    def put(array, kind, form, limits=False):
        while len(blob) % 4:
            blob.append(0)
        raw = array.tobytes() if hasattr(array, "tobytes") else array
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(raw)})
        blob.extend(raw)
        if kind is None:
            return len(views) - 1
        access.append({"bufferView": len(views) - 1, "componentType": kind, "count": len(array), "type": form})
        if limits:
            access[-1].update(min=array.min(0).tolist(), max=array.max(0).tolist())
        return len(access) - 1

    nodes, meshes = [], []
    for lod, most in enumerate((26000, 8000)):
        at, first, faces = simplify(tool, place, tri, most)
        used, faces = np.unique(faces, return_inverse=True)
        faces = faces.reshape(-1, 3)
        n = normal[first[used]]
        n = n / np.maximum(1e-9, np.linalg.norm(n, axis=1, keepdims=True))
        print("form", lod, len(faces), "triangles", len(used), "corners")
        meshes.append({"name": f"haunted_LOD{lod}", "primitives": [{"material": 0, "indices": put(faces.reshape(-1).astype("<u4"), 5125, "SCALAR"), "attributes": {
            "POSITION": put(at[used].astype("<f4"), 5126, "VEC3", True), "NORMAL": put(n.astype("<f4"), 5126, "VEC3"), "TEXCOORD_0": put(uv[first[used]].astype("<f4"), 5126, "VEC2")}}]})
        nodes.append({"name": f"haunted_LOD{lod}", "mesh": lod})

    small = color.resize((1024, 1024), Image.LANCZOS)
    p = np.asarray(color.resize((512, 512), Image.LANCZOS)).astype("f4")
    # Only the warm windows and lanterns shine: bright, and much more red than blue.
    shine = np.clip((p[..., 0] - 150) / 70, 0, 1) * np.clip((p[..., 0] - p[..., 2] - 90) / 60, 0, 1)
    glow = Image.fromarray((p * shine[..., None]).clip(0, 255).astype("u1"))
    # The stone of the file is very dark. Much lighter, it can still be read in the shade of the forest.
    q = np.asarray(small).astype("f4") / 255
    small = Image.fromarray((255 * np.clip(q ** 0.64 * 0.86 + [0.17, 0.15, 0.135], 0, 1)).astype("u1"))
    images = []
    for name, im in (("color", small), ("bumps", bumps.resize((1024, 1024), Image.LANCZOS)), ("glow", glow)):
        out = io.BytesIO()
        im.save(out, "PNG")
        images.append({"name": name, "mimeType": "image/png", "bufferView": put(out.getvalue(), None, None)})
    tree = {"asset": {"version": "2.0", "generator": "tools/make_haunted_house.py"}, "scene": 0, "scenes": [{"nodes": [0, 1]}], "nodes": nodes, "meshes": meshes,
            "materials": [{"pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0.0, "roughnessFactor": 0.85}, "normalTexture": {"index": 1}, "emissiveTexture": {"index": 2}, "emissiveFactor": [1, 1, 1], "doubleSided": True}],
            "textures": [{"source": i} for i in range(3)], "images": images, "accessors": access, "bufferViews": views}
    while len(blob) % 4:
        blob.append(0)
    tree["buffers"] = [{"byteLength": len(blob)}]
    text = json.dumps(tree, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    os.makedirs(os.path.dirname(target) or ".", exist_ok=True)
    with open(target, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(blob)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(blob), b"BIN\0") + blob)
    print(target, os.path.getsize(target), "bytes")


if __name__ == "__main__":
    main(*sys.argv[1:4])
