#!/usr/bin/env python3
"""Paints the lobby skies and writes the downloadable game data pack.

    python3 tools/build_data_pack.py output_folder

Everything is drawn by this script, so the pack is fully original.
Needs: pip install numpy opencv-python-headless
"""
import hashlib
import struct
import sys
from pathlib import Path

import cv2
import numpy as np

VERSION = 1
WIDTH, HEIGHT = 2048, 512       # 360 degrees around, 0 to 75 degrees up

THEMES = {
    "day": dict(top=(24, 92, 214), low=(150, 214, 252), light=(255, 255, 255),
                mid=(214, 234, 252), dark=(148, 186, 232), rim=(255, 252, 232), stars=0),
    "sunset": dict(top=(66, 44, 132), low=(255, 176, 112), light=(255, 226, 186),
                   mid=(250, 152, 132), dark=(146, 84, 148), rim=(255, 244, 196), stars=60),
    "night": dict(top=(8, 12, 44), low=(48, 66, 142), light=(150, 168, 226),
                  mid=(82, 98, 170), dark=(38, 48, 108), rim=(206, 220, 255), stars=1500),
}


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def wrapped_noise(rng, cells_x, cells_y):
    grid = rng.random((cells_y + 3, cells_x)).astype(np.float32)
    grid = np.concatenate([grid[:, -2:], grid, grid[:, :2]], axis=1)
    k = WIDTH // cells_x
    big = cv2.resize(grid, (grid.shape[1] * k, HEIGHT + 2 * k), interpolation=cv2.INTER_CUBIC)
    return big[:HEIGHT, 2 * k:2 * k + WIDTH]


def paint(name, theme, seed):
    rng = np.random.default_rng(seed)
    color = {k: np.array(v, np.float32) for k, v in theme.items() if k != "stars"}
    up = np.linspace(1, 0, HEIGHT, dtype=np.float32)[:, None]       # 1 at the top row
    picture = color["low"] + (color["top"] - color["low"]) * (up[..., None] ** 0.62)
    picture = np.repeat(picture, WIDTH, axis=1)

    for _ in range(theme["stars"]):
        x, y = rng.integers(0, WIDTH), int(HEIGHT * 0.8 * rng.random() ** 1.2)
        size, power = rng.choice([1, 1, 1, 2]), rng.uniform(60, 200) * (1 - y / HEIGHT)
        picture[y:y + size, x:x + size] += power
    if name == "night":
        yy, xx = np.mgrid[0:HEIGHT, 0:WIDTH].astype(np.float32)
        band = np.exp(-((yy - 190 - 90 * np.sin(xx / WIDTH * 2 * np.pi)) / 80) ** 2)
        dust = wrapped_noise(rng, 32, 8) * 0.6 + wrapped_noise(rng, 128, 32) * 0.4
        picture += (band * dust)[..., None] * np.array([44, 40, 92], np.float32)
        moon = np.hypot(xx - 1180, yy - 130)
        picture += (np.exp(-moon / 70) * 90)[..., None] * np.array([0.8, 0.9, 1.0], np.float32)
        disc = smooth(moon, 40, 37)[..., None]
        picture = picture * (1 - disc) + np.array([246, 244, 224], np.float32) * disc

    # High, thin streaks.
    streaks = wrapped_noise(rng, 16, 64) * 0.65 + wrapped_noise(rng, 64, 128) * 0.35
    streaks = smooth(streaks, 0.56, 0.9) * smooth(up, 0.35, 0.7) * 0.4
    picture += (color["mid"] - picture) * streaks[..., None]

    # Cumulus clouds: each one is a heap of puffs, shaded like painted anime clouds.
    rough = wrapped_noise(rng, 128, 32) + 0.6 * wrapped_noise(rng, 256, 64)
    clouds = []
    for i in range(38):
        depth = rng.random()                                        # 0 far away, 1 near
        base = HEIGHT * (0.985 - 0.62 * depth ** 1.7)
        clouds.append((depth, rng.uniform(0, WIDTH), base, 40 + 150 * depth ** 0.8))
    for depth, cx, base, wide in sorted(clouds):
        x0, x1 = int(cx - wide * 1.7), int(cx + wide * 1.7)
        y0, y1 = max(0, int(base - wide * 1.3)), min(HEIGHT, int(base + wide * 0.25))
        if y1 - y0 < 8:
            continue
        yy, xx = np.mgrid[y0:y1, x0:x1].astype(np.float32)
        columns = np.arange(x0, x1) % WIDTH
        grain = rough[y0:y1][:, columns]
        height = np.full(xx.shape, -1e3, np.float32)
        for _ in range(int(16 + 22 * depth)):
            along = np.clip(rng.normal(0, 0.45), -1.15, 1.15)
            arch = max(0.12, 1 - abs(along) ** 1.5)
            r = wide * rng.uniform(0.18, 0.42) * (0.5 + 0.5 * arch)
            px = cx + along * wide
            py = base - r * 0.55 - rng.random() * wide * 0.62 * arch
            d2 = (xx - px) ** 2 + (yy - py) ** 2 + (grain - 0.8) * r * r * 0.16
            height = np.maximum(height, np.sqrt(np.maximum(r * r - d2, 0)) - (d2 > r * r) * 1e3)
        solid = (height > -100).astype(np.float32)
        height = np.where(height > -100, height, 0)
        soft = cv2.GaussianBlur(height, (0, 0), 1.5 + wide * 0.03)
        gy, gx = np.gradient(soft)
        lit = (gy * 0.85 + gx * 0.45) / np.sqrt(1 + gx * gx + gy * gy)
        lit += (base - yy) / wide * 0.45 - 0.12
        shade = color["dark"] + (color["mid"] - color["dark"]) * smooth(lit, -0.12, 0.08)[..., None]
        shade += (color["light"] - shade) * smooth(lit, 0.26, 0.40)[..., None]
        alpha = cv2.GaussianBlur(solid, (0, 0), 0.9)
        rim = smooth(lit, 0.45, 0.8) * (1 - smooth(cv2.GaussianBlur(solid, (0, 0), 3.5), 0.6, 0.95))
        shade += (color["rim"] - shade) * rim[..., None]
        alpha *= smooth(yy, base + wide * 0.18, base - wide * 0.10)     # misty flat base
        haze = (0.55 * (1 - depth))
        shade += (picture[y0:y1][:, columns] - shade) * haze
        area = picture[y0:y1][:, columns]
        picture[np.ix_(range(y0, y1), columns)] = area + (shade - area) * alpha[..., None]

    # Fade to the horizon color, then dither so gradients show no steps.
    ground = smooth(up, 0.10, 0.0)[..., None] * 0.85
    picture += (color["low"] - picture) * ground
    picture += rng.random(picture.shape) - 0.5
    return np.clip(np.rint(picture), 0, 255).astype(np.uint8)


def main():
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    entries = []
    for seed, (name, theme) in enumerate(THEMES.items(), 11):
        picture = paint(name, theme, seed)
        cv2.imwrite(str(out / f"preview-{name}.jpg"), picture[..., ::-1])
        entries.append((f"sky/{name}", struct.pack("<HH", WIDTH, HEIGHT) + picture.tobytes()))

    # Pack layout: "TTYPAK1\0", count, then per file: name[48], offset, size. Then the files.
    offset = 12 + len(entries) * 56
    header = b"TTYPAK1\0" + struct.pack("<I", len(entries))
    for name, data in entries:
        header += struct.pack("<48sII", name.encode(), offset, len(data))
        offset += len(data)
    pack = header + b"".join(data for _, data in entries)
    path = out / f"totoyo-data-{VERSION}.pak"
    path.write_bytes(pack)
    print(f"{path.name}\nsize   {len(pack)}\nsha256 {hashlib.sha256(pack).hexdigest()}")


if __name__ == "__main__":
    main()
