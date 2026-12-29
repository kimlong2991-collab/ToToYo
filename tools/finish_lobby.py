#!/usr/bin/env python3
"""Makes the picture for the game from the light that lobby_picture.cpp measured.

    python3 tools/finish_lobby.py day.raw content/lobby/day.png

Takes away the last noise, turns light into colors like a film does, and keeps in alpha what a point is:
0 sky, 128 solid, 255 water. Needs numpy, OpenCV and Pillow.
"""
import sys

import cv2
import numpy as np
from PIL import Image

data = open(sys.argv[1], 'rb').read()
w, h = np.frombuffer(data[:8], np.int32)
raw = np.frombuffer(data[8:], np.float32).reshape(h, w, 4)
light, kind = raw[..., :3].copy(), raw[..., 3]


def film(x):  # after Hable: soft shadows, no hard white
    a = np.maximum(x, 0) * 1.05
    y = (a * (2.51 * a + 0.03)) / (a * (2.43 * a + 0.59) + 0.14)
    return np.clip(y, 0, 1) ** (1 / 2.2)


bloom = np.maximum(light - 1.1, 0)
soft = sum(cv2.GaussianBlur(np.minimum(bloom, 6), (0, 0), s * w / 2560) * k for s, k in ((6, .10), (28, .08), (90, .06)))
color = film(light + soft)
eight = (color * 255 + 0.5).astype(np.uint8)
strength = float(sys.argv[3]) if len(sys.argv) > 3 else 3
if strength > 0:
    clean = cv2.fastNlMeansDenoisingColored(eight, None, strength, strength + 1, 5, 15)
else:
    clean = eight
out = clean.astype(np.float32) / 255
grey = out.mean(-1, keepdims=True)
out = np.clip(grey + (out - grey) * 1.12, 0, 1)
out = np.clip(out + 0.35 * (out - cv2.GaussianBlur(out, (0, 0), 1.4 * w / 2560)), 0, 1)
alpha = np.clip(cv2.GaussianBlur(kind, (0, 0), 0.6), 0, 1)
Image.fromarray(np.dstack([(out * 255 + .5).astype(np.uint8), (np.round(alpha * 16) * 15.9375).astype(np.uint8)])).save(sys.argv[2], optimize=True)
