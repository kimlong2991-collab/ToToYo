"""Shared by the tools that make models for the game out of large .glb files: reads them, makes them lighter,
keeps their pictures and writes them with joints. Needs numpy, scipy and Pillow, and tools/simplify.cpp."""
import io
import json
import struct

import numpy as np
import scipy.sparse as sparse
from PIL import Image
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

from rig_angel import close, dress, lighter, ramp, unit  # noqa: F401

KINDS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


class Source:
    """A .glb file: parts with places in the world, and its pictures."""

    def __init__(self, path):
        data = open(path, "rb").read()
        n = struct.unpack("<I", data[12:16])[0]
        self.tree, self.blob, self.parts = json.loads(data[20:20 + n]), data[28 + n:], []
        for root in self.tree["scenes"][self.tree.get("scene", 0)]["nodes"]:
            self._walk(root, np.eye(4))

    def numbers(self, index):
        a = self.tree["accessors"][index]
        view = self.tree["bufferViews"][a["bufferView"]]
        kind, width = np.dtype(KINDS[a["componentType"]]), WIDTH[a["type"]]
        at, step = view.get("byteOffset", 0) + a.get("byteOffset", 0), view.get("byteStride", 0) or kind.itemsize * width
        raw = np.frombuffer(self.blob, np.uint8, step * (a["count"] - 1) + kind.itemsize * width, at)
        rows = np.lib.stride_tricks.as_strided(raw, (a["count"], kind.itemsize * width), (step, 1)).copy()
        return rows.view(kind).reshape(-1, width)

    def picture(self, image):
        v = self.tree["bufferViews"][self.tree["images"][image]["bufferView"]]
        return Image.open(io.BytesIO(self.blob[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]])).convert("RGB")

    def color(self, material):
        """Color as a picture shows it (0 to 1), its picture or None, metal, rough."""
        about = self.tree["materials"][material]
        p = about.get("pbrMetallicRoughness", {})
        picture = p.get("baseColorTexture")
        return (np.array(p.get("baseColorFactor", [1, 1, 1, 1])[:3]) ** (1 / 2.2), None if picture is None else self.tree["textures"][picture["index"]]["source"],
                p.get("metallicFactor", 1.0), p.get("roughnessFactor", 1.0), about.get("name", ""))

    def _walk(self, index, above):
        node = self.tree["nodes"][index]
        if "matrix" in node:
            own = np.array(node["matrix"], float).reshape(4, 4).T
        else:
            x, y, z, w = node.get("rotation", [0, 0, 0, 1])
            own = np.eye(4)
            own[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                                    [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * node.get("scale", [1, 1, 1])
            own[:3, 3] = node.get("translation", [0, 0, 0])
        m = above @ own
        if "mesh" in node:
            for p in self.tree["meshes"][node["mesh"]]["primitives"]:
                a = p["attributes"]
                place = self.numbers(a["POSITION"]).astype(float)
                tri = self.numbers(p["indices"]).reshape(-1, 3).astype(int)
                if np.linalg.det(m[:3, :3]) < 0:
                    tri = tri[:, ::-1]
                self.parts.append({"name": node.get("name", ""), "place": place @ m[:3, :3].T + m[:3, 3], "normal": unit(self.numbers(a["NORMAL"]) @ np.linalg.inv(m[:3, :3])),
                                   "uv": self.numbers(a["TEXCOORD_0"]).astype(float) if "TEXCOORD_0" in a else None, "tri": tri, "material": p.get("material", 0)})
        for child in node.get("children", []):
            self._walk(child, m)


def islands(place, uv, tri):
    """The number of the piece of the picture that each triangle belongs to."""
    k = np.unique(np.hstack([np.round(place, 6), np.round(uv, 6)]), axis=0, return_inverse=True)[1].ravel()[tri]
    return pieces(k, k.max() + 1)


def pieces(tri, count):
    return connected_components(sparse.coo_matrix((np.ones(2 * len(tri)), (np.r_[tri[:, 0], tri[:, 1]], np.r_[tri[:, 1], tri[:, 2]])), (count, count)), False)[1][tri[:, 0]]


def welded(place, tri):
    """Joins corners at the same place."""
    spots, k = np.unique(np.round(place, 6), axis=0, return_inverse=True)
    t = k.ravel()[tri]
    return spots, t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]


def facing(place, normal, tri):
    """Turns triangles around whose front is not where their light comes from."""
    n = np.cross(place[tri[:, 1]] - place[tri[:, 0]], place[tri[:, 2]] - place[tri[:, 0]])
    wrong = (n * normal[tri].sum(1)).sum(1) < 0
    return np.where(wrong[:, None], tri[:, ::-1], tri)


def open_corners(tri):
    e = np.sort(np.vstack([tri[:, [0, 1]], tri[:, [1, 2]], tri[:, [2, 0]]]), 1)
    k, c = np.unique(e, axis=0, return_counts=True)
    return k[c == 1]


def sewn(place, tri, reach):
    """Joins the pieces of a figure whose edges only nearly meet, step by step from near to far."""
    place = place.copy()
    for r in np.linspace(reach * 0.25, reach, 8):
        for _ in range(3):
            edges = open_corners(tri)
            rim = np.unique(edges)
            joined = set(map(tuple, edges.tolist()))
            tree = cKDTree(place[rim])
            far, near = tree.query(place[rim], 5, distance_upper_bound=r)
            to = np.arange(len(place))
            used = np.zeros(len(place), bool)
            order = np.argsort(np.where(np.isfinite(far[:, 1]), far[:, 1], 9))
            for i in order:
                a = rim[i]
                if used[a]:
                    continue
                for d, n in zip(far[i, 1:], near[i, 1:]):
                    if not np.isfinite(d):
                        break
                    b = rim[n]
                    if b != a and not used[b] and (min(a, b), max(a, b)) not in joined:
                        used[a] = used[b] = True
                        to[b] = a
                        place[a] = (place[a] + place[b]) / 2
                        break
            if not used.any():
                break
            tri = to[tri]
            tri = tri[(tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2])]
    # No triangle twice.
    tri = tri[np.unique(np.sort(tri, 1), axis=0, return_index=True)[1]]
    used, tri = np.unique(tri, return_inverse=True)
    print("open edges left:", len(open_corners(tri.reshape(-1, 3))))
    return place[used], tri.reshape(-1, 3)


def turned(quarter, place):
    """Around the height, in quarters."""
    for _ in range(quarter % 4):
        place = np.stack([place[:, 2], place[:, 1], -place[:, 0]], 1)
    return place


class Target:
    """Collects meshes with joints and writes the file."""

    def __init__(self, joints):
        self.names, self.rest = [j[0] for j in joints], [np.array(j[1], float) for j in joints]
        self.blob, self.views, self.access, self.meshes, self.images, self.materials, self.textures = bytearray(), [], [], [], [], [], []

    def _put(self, raw):
        self.blob += b"\0" * (-len(self.blob) % 4)
        self.views.append({"buffer": 0, "byteOffset": len(self.blob), "byteLength": len(raw)})
        self.blob += raw
        return len(self.views) - 1

    def _numbers(self, array, kind, form, limits=False):
        about = {"bufferView": self._put(array.tobytes()), "componentType": kind, "count": len(array), "type": form}
        if limits:
            about.update(min=array.min(0).tolist(), max=array.max(0).tolist())
        self.access.append(about)
        return len(self.access) - 1

    def picture(self, image):
        out = io.BytesIO()
        image.save(out, "PNG", optimize=True)
        self.images.append({"bufferView": self._put(out.getvalue()), "mimeType": "image/png"})
        self.textures.append({"source": len(self.images) - 1})
        return len(self.textures) - 1

    def material(self, color, form=None, metal=1.0, rough=1.0, glow=None, cutoff=0):
        pbr = {"baseColorTexture": {"index": color}, "metallicFactor": metal, "roughnessFactor": rough}
        if form is not None:
            pbr["metallicRoughnessTexture"] = {"index": form}
        self.materials.append({"doubleSided": True, "pbrMetallicRoughness": pbr})
        if cutoff:
            self.materials[-1].update(alphaMode="MASK", alphaCutoff=cutoff)
        if glow is not None:
            self.materials[-1].update(emissiveTexture={"index": glow}, emissiveFactor=[1, 1, 1])
        return len(self.materials) - 1

    def mesh(self, name, place, normal, uv, tri, weight, material=0):
        used, tri = np.unique(facing(place, normal, tri), return_inverse=True)
        best = np.argsort(-weight[used], axis=1)[:, :4]
        best = np.pad(best, ((0, 0), (0, 4 - best.shape[1])))
        share = np.take_along_axis(weight[used], best, 1)
        share[share < 0.01] = 0
        share /= share.sum(1, keepdims=True)
        best[share <= 0] = 0
        self.meshes.append({"name": name, "primitives": [{"material": material, "indices": self._numbers(tri.reshape(-1).astype("<u4"), 5125, "SCALAR"), "attributes": {
            "POSITION": self._numbers(place[used].astype("<f4"), 5126, "VEC3", True), "NORMAL": self._numbers(unit(normal[used]).astype("<f4"), 5126, "VEC3"),
            "TEXCOORD_0": self._numbers(uv[used].astype("<f4"), 5126, "VEC2"), "JOINTS_0": self._numbers(best.astype("u1"), 5121, "VEC4"), "WEIGHTS_0": self._numbers(share.astype("<f4"), 5126, "VEC4")}}]})
        print(name, tri.size // 3, "triangles", len(used), "corners")

    def write(self, path, tool):
        inverse = self._numbers(np.array([np.linalg.inv(m).T.ravel() for m in self.rest]).astype("<f4"), 5126, "MAT4")
        nodes = [{"name": n, "matrix": m.T.ravel().round(6).tolist()} for n, m in zip(self.names, self.rest)]
        nodes += [{"name": m["name"], "mesh": i, "skin": 0} for i, m in enumerate(self.meshes)]
        self.blob += b"\0" * (-len(self.blob) % 4)
        tree = {"asset": {"version": "2.0", "generator": tool}, "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}], "nodes": nodes, "meshes": self.meshes,
                "skins": [{"joints": list(range(len(self.names))), "inverseBindMatrices": inverse}], "materials": self.materials, "textures": self.textures, "images": self.images,
                "accessors": self.access, "bufferViews": self.views, "buffers": [{"byteLength": len(self.blob)}]}
        text = json.dumps(tree, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        with open(path, "wb") as f:
            f.write(struct.pack("<3I", 0x46546C67, 2, 28 + len(text) + len(self.blob)) + struct.pack("<2I", len(text), 0x4E4F534A) + text + struct.pack("<2I", len(self.blob), 0x004E4942) + self.blob)
        print("written:", path, (28 + len(text) + len(self.blob)) // 1024, "KB")


def at(x, y, z):
    m = np.eye(4)
    m[:3, 3] = x, y, z
    return m
