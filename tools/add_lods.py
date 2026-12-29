#!/usr/bin/env python3
"""Adds lighter forms for the distance to a rigged .glb, without touching anything that is already in it.

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/add_lods.py content/characters/mage.glb ./simplify content/characters/mage.glb 9000,2600

Many players in one picture need this: the full form is only for the own hero.
"""
import json
import struct
import sys

import numpy as np
from scipy.spatial import cKDTree

from glb_kit import dress, islands, lighter, sewn, welded

KINDS = {5121: "<u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


def main(source, program, target, sizes):
    data = open(source, "rb").read()
    length = struct.unpack("<I", data[12:16])[0]
    tree = json.loads(data[20:20 + length])
    body = bytearray(data[28 + length:28 + length + struct.unpack("<I", data[20 + length:24 + length])[0]])

    def numbers(index):
        a = tree["accessors"][index]
        view = tree["bufferViews"][a["bufferView"]]
        wide = WIDE[a["type"]]
        out = np.frombuffer(bytes(body), KINDS[a["componentType"]], a["count"] * wide, view.get("byteOffset", 0) + a.get("byteOffset", 0))
        return out.reshape(-1, wide) if wide > 1 else out

    def put(array, kind, form, limits=False):
        raw = np.asarray(array).astype(KINDS[kind])
        tree["bufferViews"].append({"buffer": 0, "byteOffset": len(body), "byteLength": raw.nbytes})
        body.extend(raw.tobytes())
        body.extend(b"\0" * (-len(body) % 4))
        entry = {"bufferView": len(tree["bufferViews"]) - 1, "componentType": kind, "count": len(raw), "type": form}
        if limits:
            entry.update(min=raw.min(0).tolist(), max=raw.max(0).tolist())
        tree["accessors"].append(entry)
        return len(tree["accessors"]) - 1

    whole = sum(tree["accessors"][m["primitives"][0]["indices"]]["count"] // 3 for m in tree["meshes"])
    for lod, most in enumerate(sizes, 1):
        for node in [n for n in tree["nodes"] if "mesh" in n and "_LOD" not in n["name"]]:
            part = tree["meshes"][node["mesh"]]["primitives"][0]
            at = part["attributes"]
            tri, place, normal, uv = numbers(part["indices"]).reshape(-1, 3).astype(int), numbers(at["POSITION"]).astype(float), numbers(at["NORMAL"]).astype(float), numbers(at["TEXCOORD_0"]).astype(float)
            joint, weight = numbers(at["JOINTS_0"]), numbers(at["WEIGHTS_0"])
            q, f = sewn(*welded(place, tri), 0.002)
            # The head keeps more of its form.
            high = q[:, 1] > np.quantile(q[:, 1], 0.02) + 0.78 * np.ptp(q[:, 1])
            c, f = lighter(q, f, 1 + 2.0 * high, max(120, int(most * len(tri) / whole)), program)
            first, places, normals, f = dress(c[:, :3], f, (place, normal, uv, tri, islands(place, uv, tri)))
            near = cKDTree(place).query(c[:, :3])[1][first]
            made = {"POSITION": put(c[:, :3][first], 5126, "VEC3", True), "NORMAL": put(normals[first], 5126, "VEC3"),
                    "TEXCOORD_0": put(places, 5126, "VEC2"), "JOINTS_0": put(joint[near], 5121, "VEC4"), "WEIGHTS_0": put(weight[near], 5126, "VEC4")}
            tree["meshes"].append({"name": f"{node['name']}_LOD{lod}", "primitives": [{"material": part["material"], "indices": put(f.reshape(-1), 5125, "SCALAR"), "attributes": made}]})
            tree["nodes"].append({"name": f"{node['name']}_LOD{lod}", "mesh": len(tree["meshes"]) - 1, "skin": node["skin"]})
            tree["scenes"][0]["nodes"].append(len(tree["nodes"]) - 1)
            print(node["name"], "form", lod, len(f), "triangles")
    tree["buffers"][0]["byteLength"] = len(body)
    text = json.dumps(tree, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    with open(target, "wb") as file:
        file.write(struct.pack("<4sII", b"glTF", 2, 28 + len(text) + len(body)) + struct.pack("<I4s", len(text), b"JSON") + text + struct.pack("<I4s", len(body), b"BIN\0") + body)


if __name__ == "__main__":
    main(*sys.argv[1:4], [int(n) for n in sys.argv[4].split(",")])
