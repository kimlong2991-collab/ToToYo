#!/usr/bin/env python3
"""Takes the painted bar and its texts out of the owner's loading picture. The game draws a real bar there.

    python3 tools/build_loading.py picture.png app/src/main/assets/pictures/loading.png

Needs numpy, OpenCV and Pillow.
"""
import sys

import cv2
import numpy as np
from PIL import Image

# left, top, right, bottom of what goes away
PARTS = [(738, 784, 934, 834), (262, 838, 1374, 877), (1372, 838, 1452, 878), (518, 880, 1148, 920)]


def main(source, target):
    picture = np.array(Image.open(source).convert("RGB"))
    mask = np.zeros(picture.shape[:2], np.uint8)
    for x0, y0, x1, y1 in PARTS:
        mask[y0:y1, x0:x1] = 255
    clean = cv2.inpaint(picture, mask, 7, cv2.INPAINT_TELEA)
    # The filled places get the grain of the picture back, so that they do not look like wax.
    grain = np.random.default_rng(3).normal(0, 3.0, picture.shape[:2])[..., None]
    soft = cv2.GaussianBlur(mask, (0, 0), 2)[..., None] / 255.0
    out = np.clip(clean + grain * soft, 0, 255).astype(np.uint8)
    Image.fromarray(np.where(mask[..., None] > 0, out, picture)).save(target)


if __name__ == "__main__":
    main(*sys.argv[1:3])
