#!/usr/bin/env python3
"""Makes the 3D models of the admin page small.

The tool tests/show_export.cpp draws everything with the real drawing code of the game and writes down
what goes to the graphics chip. This script packs that for the web:

    show_export app/src/main/assets /tmp/show
    python3 scripts/pack_show.py /tmp/show server/web/show

Pictures become WebP, numbers become small gzip files. What several models share is stored once.
server/build.rs builds the folder into the server. It is part of ToToYo-server.zip, not of the repo.
"""
import gzip
import hashlib
import io
import json
import pathlib
import sys

from PIL import Image

if len(sys.argv) != 3:
    sys.exit(__doc__)
source, target = map(pathlib.Path, sys.argv[1:])
target.mkdir(parents=True, exist_ok=True)
for old in target.iterdir():
    old.unlink()
files = {}


def keep(data, end):
    name = hashlib.sha256(data).hexdigest()[:12] + end
    files[name] = data
    return name


def squeeze(data):
    return gzip.compress(bytes(data), 9, mtime=0)


# In a file of points the same place of every point stands together. That packs much better.
def columns(data, stride):
    return b"".join(bytes(data[i::stride]) for i in range(stride))


pictures = {}


def picture(name, use):
    if name in pictures:
        return pictures[name]
    size, wrap = name.split("-")[1:]
    w, h = map(int, size.split("x"))
    image = Image.frombytes("RGBA", (w, h), (source / (name + ".rgba")).read_bytes())
    # Only photos lose a little. In the others every channel is a number of its own.
    photo = use in ("uColorPicture", "uGlowPicture", "uMetalPicture", "uNormalPicture")
    if photo and w > 1024:
        # Every channel alone: a picture may keep its colors where its alpha is 0.
        image = Image.merge("RGBA", [c.resize((1024, 1024 * h // w), Image.LANCZOS) for c in image.split()])
    out = io.BytesIO()
    if photo and w > 4:
        image.save(out, "WEBP", quality=90 if use == "uNormalPicture" else 84, method=6, exact=True)
    else:
        image.save(out, "WEBP", lossless=True, quality=100, method=6, exact=True)
    pictures[name] = [keep(out.getvalue(), ".webp"), 1 if wrap == "r" else 0]
    return pictures[name]


# These are set by the page itself.
OWN = {"uViewProjection", "uEye", "uShadowMatrix", "uTime"}
index = {"programs": [], "models": {}, "looks": json.loads((source / "looks.json").read_text())}
for i in range(len(list(source.glob("program*.vert")))):
    index["programs"].append([(source / f"program{i}.{end}").read_text() for end in ("vert", "frag")])

for file in sorted(source.glob("*.json")):
    if file.stem == "looks":
        continue
    model = json.loads(file.read_text())
    data = memoryview(file.with_suffix(".bin").read_bytes())
    for d in model["draws"]:
        stride, (at, size) = d["stride"], d["points"]
        points = data[at:at + size]
        d["points"] = [keep(squeeze(columns(points, stride)), ".gz"), size // stride]
        at, count = d["indices"]
        # Steps from one number to the next are small.
        numbers = memoryview(bytes(data[at:at + count * 4])).cast("I")
        wide = max(numbers) > 65535
        before, steps = 0, bytearray()
        for n in numbers:
            steps += ((n - before) & (0xFFFFFFFF if wide else 0xFFFF)).to_bytes(4 if wide else 2, "little")
            before = n
        d["indices"] = [keep(squeeze(columns(steps, 4 if wide else 2)), ".gz"), count, 4 if wide else 2]
        d["pictures"] = {k: picture(v, k) for k, v in d["pictures"].items()}
        d["numbers"] = {k: v for k, v in d["numbers"].items() if k not in OWN and k not in d["moving"]}
        d["moving"] = {k: [keep(squeeze(columns(data[a:a + n * f * 4], 4)), ".gz"), n, f] for k, (a, n, f) in d["moving"].items()}
        if "colors" in d:
            all3 = [data[a:a + size] for a in d["colors"]]
            places = [p for p in range(stride) if any(bytes(all3[0][p::stride]) != bytes(o[p::stride]) for o in all3[1:])]
            d["colors"] = [places, keep(squeeze(b"".join(bytes(one[p::stride]) for one in all3 for p in places)), ".gz")]
    name = keep(squeeze(json.dumps(model, separators=(",", ":")).encode()), ".gz")
    index["models"][file.stem] = name
files["index.gz"] = squeeze(json.dumps(index, separators=(",", ":")).encode())
for name, data in files.items():
    (target / name).write_bytes(data)
print(len(files), "files,", sum(map(len, files.values())) // 1024, "KB")
