#!/usr/bin/env python3
"""Cuts the rank badges out of the owner's picture and puts them on one sheet for the game.

    python3 tools/build_ranks.py badges.png app/src/main/assets/pictures/ranks.png

The sheet has 4 x 4 squares. In reading order: Bronze, Silver, Gold, Platinum, Diamond, Master, Grand Master,
Legendary, Conqueror, then the titles Rookie, Expert, Ace, Elite, Season Champion. Needs numpy, OpenCV and Pillow.
"""
import sys

import cv2
import numpy as np
from PIL import Image

# left, top, right, bottom in the picture; the plates with the names stay outside
BOXES = [(32, 304, 178, 461), (224, 304, 358, 463), (396, 304, 528, 463), (566, 302, 694, 463), (718, 300, 870, 464), (892, 302, 1058, 463),
         (1084, 284, 1274, 459), (1288, 266, 1526, 462), (1312, 646, 1502, 777),
         (1080, 846, 1194, 957), (932, 846, 1052, 957), (790, 846, 914, 953), (650, 846, 772, 957), (24, 830, 176, 945)]
SQUARE = 384
# Right half of the outline, from the point at the top to the one at the bottom; the left half is its mirror image.
# These badges lie on glowing or dark ground that looks like themselves. Second value: nothing shines through.
OUTLINES = {
    0: ((107, 308), (117, 330), (127, 337), (151, 345), (169, 375), (169, 405), (162, 422), (172, 440), (152, 445), (137, 453), (107, 462)),
    1: ((290, 308), (300, 335), (320, 342), (334, 357), (336, 370), (350, 362), (348, 400), (342, 425), (340, 446), (325, 448), (307, 453), (290, 462)),
    2: ((461, 308), (472, 335), (492, 342), (505, 357), (507, 370), (521, 360), (519, 400), (515, 425), (515, 452), (495, 450), (477, 455), (461, 463)),
    3: ((629, 304), (640, 332), (660, 340), (674, 362), (690, 357), (685, 395), (683, 443), (663, 443), (645, 453), (629, 463)),
    4: ((794, 300), (803, 325), (810, 340), (831, 345), (843, 360), (867, 339), (861, 365), (853, 390), (843, 410), (846, 425), (831, 440), (812, 448), (794, 463)),
    7: ((1406, 266), (1416, 295), (1435, 320), (1452, 328), (1488, 301), (1481, 340), (1522, 317), (1521, 352), (1512, 375), (1502, 395), (1497, 415), (1481, 433),
        (1461, 443), (1437, 446), (1423, 452), (1406, 463)),
}
SOLID = (0, 1, 2, 3, 4)
OPEN = (13,)       # between the leaves of its wreath is nothing


def cut(sheet, box, number):
    x0, y0, x1, y1 = box
    grow = 3
    part = cv2.resize(sheet[y0:y1, x0:x1], None, fx=grow, fy=grow, interpolation=cv2.INTER_LANCZOS4)
    high, wide = part.shape[:2]
    light = part.max(axis=2).astype(np.float32)
    soft = cv2.GaussianBlur(light, (0, 0), 5)
    mask = np.full((high, wide), cv2.GC_PR_BGD, np.uint8)
    # Bright metal belongs to the badge, and so does everything that it surrounds.
    metal = (soft > 118).astype(np.uint8)
    metal = cv2.morphologyEx(metal, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (15, 15)))
    count, names, stats, _ = cv2.connectedComponentsWithStats(metal)
    main = 1 + int(np.argmax(stats[1:, cv2.CC_STAT_AREA]))
    keep = np.isin(names, [i for i in range(1, count) if i == main or stats[i, cv2.CC_STAT_AREA] > 0.03 * stats[main, cv2.CC_STAT_AREA]])
    outside = np.zeros((high + 2, wide + 2), np.uint8)
    room = cv2.copyMakeBorder((keep * 255).astype(np.uint8), 1, 1, 1, 1, cv2.BORDER_CONSTANT, value=0)
    cv2.floodFill(room, None, (0, 0), 128)
    inside = room[1:-1, 1:-1] != 128
    if number in OPEN:
        inside = keep
    limit = np.ones((high, wide), np.uint8)
    if number in OUTLINES:
        half = np.array(OUTLINES[number], np.float32)
        middle = half[0][0]
        around = np.vstack([half, np.column_stack([2 * middle - half[::-1, 0], half[::-1, 1]])])
        limit[:] = 0
        cv2.fillPoly(limit, [np.round((around - (x0, y0)) * grow).astype(np.int32)], 1)
        if number in SOLID:
            inside = inside | (cv2.erode(limit, np.ones((13, 13), np.uint8)) > 0)
        limit = cv2.dilate(limit, np.ones((9, 9), np.uint8))
    # The upper line of the plate with the name.
    middle = wide // 2
    limit[-15:, :middle - 27] = 0
    limit[-15:, middle + 27:] = 0
    inside = inside & (limit > 0)
    mask[inside] = cv2.GC_PR_FGD
    mask[cv2.erode(inside.astype(np.uint8), np.ones((9, 9), np.uint8)) > 0] = cv2.GC_FGD
    mask[cv2.dilate(inside.astype(np.uint8), np.ones((25, 25), np.uint8)) == 0] = cv2.GC_BGD
    mask[limit == 0] = cv2.GC_BGD
    mask[:4], mask[:, :4], mask[:, -4:] = cv2.GC_BGD, cv2.GC_BGD, cv2.GC_BGD
    cv2.grabCut(cv2.cvtColor(part, cv2.COLOR_RGB2BGR), mask, None, np.zeros((1, 65)), np.zeros((1, 65)), 4, cv2.GC_INIT_WITH_MASK)
    hard = np.isin(mask, (cv2.GC_FGD, cv2.GC_PR_FGD)).astype(np.uint8)
    count, names, stats, _ = cv2.connectedComponentsWithStats(hard)
    hard = np.isin(names, [i for i in range(1, count) if stats[i, cv2.CC_STAT_AREA] > 900]).astype(np.uint8)
    alpha = np.clip((cv2.GaussianBlur(hard.astype(np.float32), (0, 0), 2.2) - 0.42) * 2.6, 0, 1)
    # Sharper after growing, and colors run a little over the edge so that no dark line shows.
    sharp = np.clip(part.astype(np.float32) * 1.7 - cv2.GaussianBlur(part, (0, 0), 3.0).astype(np.float32) * 0.7, 0, 255)
    core = (alpha > 0.95).astype(np.float32)[..., None]
    around = cv2.GaussianBlur(sharp * core, (0, 0), 4) / np.maximum(cv2.GaussianBlur(core[..., 0], (0, 0), 4), 1e-3)[..., None]
    color = np.where(core > 0, sharp, np.clip(around, 0, 255))
    return np.dstack([color, alpha * 255]).astype(np.uint8)


def main(source, target):
    sheet = np.array(Image.open(source).convert("RGB"))
    out = Image.new("RGBA", (SQUARE * 4, SQUARE * 4), (0, 0, 0, 0))
    for i, box in enumerate(BOXES):
        badge = Image.fromarray(cut(sheet, box, i), "RGBA")
        badge = badge.crop(badge.getchannel("A").getbbox())
        size = min((SQUARE - 24) / badge.width, (SQUARE - 24) / badge.height)
        badge = badge.resize((round(badge.width * size), round(badge.height * size)), Image.LANCZOS)
        out.paste(badge, (i % 4 * SQUARE + (SQUARE - badge.width) // 2, i // 4 * SQUARE + (SQUARE - badge.height) // 2))
    out.save(target)


if __name__ == "__main__":
    main(*sys.argv[1:3])
