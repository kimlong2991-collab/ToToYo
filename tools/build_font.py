#!/usr/bin/env python3
"""Builds app/src/main/assets/ui.font: text and icons as one distance-field picture.

Run it only after changing a font or an icon:  python3 tools/build_font.py
Needs: pip install pillow numpy opencv-python-headless
"""
import math
import struct
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).parent
OUT = HERE.parent / "app/src/main/assets/ui.font"
ATLAS = 1152
GLYPH_PX = 64       # size of one em in the atlas
SPREAD = 9          # distance range around an edge, in atlas pixels
SCALE = 8           # glyphs are drawn this much larger first
CHARS = [chr(c) for c in range(32, 127)]


def distance_field(mask):
    """mask: large 0/255 picture whose size is a multiple of SCALE."""
    inside = cv2.distanceTransform((mask > 127).astype(np.uint8), cv2.DIST_L2, 5)
    outside = cv2.distanceTransform((mask <= 127).astype(np.uint8), cv2.DIST_L2, 5)
    signed = (inside - outside) / SCALE
    small = cv2.resize(signed, (mask.shape[1] // SCALE, mask.shape[0] // SCALE),
                       interpolation=cv2.INTER_AREA)
    return np.clip(127.5 + small / SPREAD * 127.5, 0, 255).astype(np.uint8)


def text_glyphs(path, space=1.0):
    em = GLYPH_PX * SCALE
    font = ImageFont.truetype(str(path), em)
    glyphs = []
    for char in CHARS:
        advance = font.getlength(char) / em * (space if char == " " else 1.0)
        left, top, right, bottom = font.getbbox(char, anchor="ls")
        if right <= left or bottom <= top:
            glyphs.append((ord(char), None, 0.0, 0.0, advance))
            continue
        pad = SPREAD * SCALE
        width = math.ceil((right - left + 2 * pad) / SCALE) * SCALE
        height = math.ceil((bottom - top + 2 * pad) / SCALE) * SCALE
        picture = Image.new("L", (width, height), 0)
        ImageDraw.Draw(picture).text((pad - left, pad - top), char, 255, font, anchor="ls")
        glyphs.append((ord(char), distance_field(np.asarray(picture)),
                       (left - pad) / em, (top - pad) / em, advance))
    kerning = []
    single = {c: font.getlength(c) for c in CHARS}
    for a in CHARS:
        for b in CHARS:
            k = (font.getlength(a + b) - single[a] - single[b]) / em
            if abs(k) > 0.008:
                kerning.append((ord(a), ord(b), k))
    capital = -font.getbbox("H", anchor="ls")[1] / em
    return glyphs, kerning, capital


# ---- Icons: original shapes on a 100 x 100 board. "+" adds a shape, "-" cuts it out. ----

def circle(x, y, r):
    return [(x + r * math.cos(a), y + r * math.sin(a))
            for a in np.linspace(0, 2 * math.pi, 72, endpoint=False)]


def ellipse(x, y, rx, ry, turn=0.0):
    c, s = math.cos(turn), math.sin(turn)
    points = [(rx * math.cos(a), ry * math.sin(a))
              for a in np.linspace(0, 2 * math.pi, 72, endpoint=False)]
    return [(x + px * c - py * s, y + px * s + py * c) for px, py in points]


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def person(x, y, k):
    head = circle(x, y - 24 * k, 15 * k)
    body = [(x + 27 * k * math.cos(a), y + 26 * k + 30 * k * math.sin(a))
            for a in np.linspace(math.pi, 2 * math.pi, 40)]
    return head, body


def limb(start, end, r):
    angle = math.atan2(end[1] - start[1], end[0] - start[0])
    points = [(start[0] + r * math.cos(a), start[1] + r * math.sin(a))
              for a in np.linspace(angle + math.pi / 2, angle + math.pi * 1.5, 12)]
    return points + [(end[0] + r * math.cos(a), end[1] + r * math.sin(a))
                     for a in np.linspace(angle - math.pi / 2, angle + math.pi / 2, 12)]


def figure(head, limbs):
    return [("+", circle(*head, 11))] + [("+", limb(*part)) for part in limbs]


def gear():
    shape = []
    for i in range(8):
        a = i * math.pi / 4
        for offset, r in ((-0.26, 33), (-0.17, 44), (0.17, 44), (0.26, 33)):
            shape.append((50 + r * math.cos(a + offset), 50 + r * math.sin(a + offset)))
    return [("+", shape), ("-", circle(50, 50, 14))]


def team():
    ops = []
    for x, y, k in ((22, 54, 0.72), (78, 54, 0.72)):
        ops += [("+", part) for part in person(x, y, k)]
    head, body = person(50, 56, 1.0)
    cut_head, cut_body = person(50, 56, 1.18)
    return ops + [("-", cut_head), ("-", cut_body), ("+", head), ("+", body)]


def arc(x, y, inner, outer, start, end):
    """A bent bar around a middle, for sound."""
    angles = [start + (end - start) * i / 14 for i in range(15)]
    return [(x + outer * math.cos(a), y + outer * math.sin(a)) for a in angles] + [(x + inner * math.cos(a), y + inner * math.sin(a)) for a in reversed(angles)]


MIC = [("+", limb((50, 24), (50, 44), 17)), ("+", arc(50, 45, 25, 32, 0.0, math.pi)), ("+", box(46, 74, 54, 88)), ("+", box(30, 86, 70, 94))]
SPEAKER = [("+", [(6, 36), (22, 36), (46, 14), (46, 86), (22, 64), (6, 64)])]


ICONS = [
    ("gear", gear()),
    ("cart", [("+", [(6, 16), (22, 16), (26, 28), (94, 28), (82, 62), (34, 62), (38, 70),
                     (84, 70), (84, 78), (32, 78), (16, 24), (6, 24)]),
              ("+", circle(42, 88, 8)), ("+", circle(74, 88, 8))]),
    ("gift", [("+", box(14, 46, 86, 90)), ("+", box(8, 28, 92, 42)),
              ("-", box(44, 28, 56, 90)), ("+", ellipse(34, 18, 17, 10, 0.5)),
              ("+", ellipse(66, 18, 17, 10, -0.5)), ("-", ellipse(34, 18, 8, 4, 0.5)),
              ("-", ellipse(66, 18, 8, 4, -0.5))]),
    ("person", [("+", part) for part in person(50, 50, 1.35)]),
    ("sword", [("+", [(90, 8), (92, 26), (42, 76), (26, 60), (76, 10)]),
               ("+", [(14, 54), (20, 48), (54, 82), (48, 88)]),
               ("+", [(26, 66), (36, 76), (18, 94), (8, 84)])]),
    ("paw", [("+", ellipse(50, 68, 24, 20)), ("+", ellipse(18, 46, 10, 14, -0.3)),
             ("+", ellipse(38, 26, 10, 15, -0.1)), ("+", ellipse(62, 26, 10, 15, 0.1)),
             ("+", ellipse(82, 46, 10, 14, 0.3))]),
    ("team", team()),
    ("download", [("+", box(41, 8, 59, 44)), ("+", [(24, 42), (76, 42), (50, 70)]),
                  ("+", [(10, 62), (22, 62), (22, 80), (78, 80), (78, 62), (90, 62), (90, 92),
                         (10, 92)])]),
    ("play", [("+", [(22, 10), (88, 50), (22, 90)])]),
    ("back", [("+", [(62, 10), (78, 24), (50, 50), (78, 76), (62, 90), (20, 50)])]),
    ("check", [("+", [(8, 54), (22, 40), (40, 58), (78, 16), (92, 30), (40, 86)])]),
    ("lock", [("+", box(18, 44, 82, 92)), ("+", circle(50, 40, 27)), ("-", circle(50, 40, 15)),
              ("+", box(18, 48, 82, 92)), ("-", circle(50, 66, 8)), ("-", box(46, 66, 54, 82))]),
    ("coin", [("+", circle(50, 50, 44)), ("-", circle(50, 50, 35)),
              ("+", [(28, 28), (72, 28), (69, 42), (57, 42), (57, 76), (43, 76), (43, 42),
                     (31, 42)])]),
    ("pause", [("+", box(20, 12, 42, 88)), ("+", box(58, 12, 80, 88))]),
    ("close", [("+", [(20, 8), (50, 38), (80, 8), (92, 20), (62, 50), (92, 80), (80, 92),
                      (50, 62), (20, 92), (8, 80), (38, 50), (8, 20)])]),
    ("sky", [("+", circle(66, 34, 22)), ("-", circle(36, 58, 25)), ("-", box(20, 60, 96, 90)),
             ("+", circle(36, 60, 20)), ("+", circle(60, 64, 17)), ("+", circle(78, 72, 12)),
             ("+", circle(20, 72, 12)), ("+", box(20, 68, 78, 84))]),
    ("info", [("+", circle(50, 50, 44)), ("-", circle(50, 27, 7)), ("-", box(43, 41, 57, 78))]),
    # Little figures: a head and limbs with round ends.
    ("run", figure((60, 14), [((56, 30), (46, 56), 9), ((46, 56), (66, 68), 6.5),
                              ((66, 68), (62, 92), 6), ((46, 56), (34, 76), 6.5),
                              ((34, 76), (12, 78), 6), ((56, 33), (38, 38), 5.5),
                              ((38, 38), (28, 54), 5), ((56, 33), (72, 46), 5.5),
                              ((72, 46), (86, 36), 5)])),
    ("jump", figure((50, 22), [((50, 38), (50, 58), 9), ((50, 58), (34, 70), 6.5),
                               ((34, 70), (38, 90), 6), ((50, 58), (68, 68), 6.5),
                               ((68, 68), (62, 86), 6), ((50, 40), (30, 30), 5.5),
                               ((30, 30), (22, 10), 5), ((50, 40), (70, 30), 5.5),
                               ((70, 30), (78, 10), 5)])),
    ("crouch", figure((60, 28), [((56, 44), (40, 66), 9.5), ((40, 66), (64, 64), 6.5),
                                 ((64, 64), (60, 90), 6), ((40, 66), (46, 88), 6.5),
                                 ((46, 88), (24, 90), 6), ((56, 47), (76, 56), 5.5),
                                 ((76, 56), (88, 48), 5)])),
    ("prone", figure((82, 48), [((68, 60), (40, 66), 8.5), ((40, 66), (22, 70), 6.5),
                                ((22, 70), (6, 72), 6), ((40, 66), (26, 56), 6),
                                ((26, 56), (12, 60), 5.5), ((68, 62), (76, 76), 5.5),
                                ((76, 76), (92, 76), 5)])),
    ("parachute", [("+", [(50 + 44 * math.cos(a), 44 + 38 * math.sin(a))
                          for a in np.linspace(math.pi, 2 * math.pi, 40)]),
                   ("-", ellipse(20, 46, 12, 7)), ("-", ellipse(50, 46, 13, 8)),
                   ("-", ellipse(80, 46, 12, 7)),
                   ("+", limb((8, 44), (47, 78), 1.8)), ("+", limb((92, 44), (53, 78), 1.8)),
                   ("+", limb((37, 44), (49, 78), 1.8)), ("+", limb((63, 44), (51, 78), 1.8)),
                   ("+", box(42, 74, 58, 94))]),
    ("map", [("+", [(6, 20), (34, 10), (34, 80), (6, 90)]), ("+", [(38, 10), (62, 20), (62, 90),
                                                                  (38, 80)]),
             ("+", [(66, 20), (94, 10), (94, 80), (66, 90)])]),
    ("bullet", [("+", ellipse(74, 26, 24, 14, -0.785)), ("+", [(56, 24), (76, 44), (36, 84), (16, 64)]),
                ("-", [(24, 56), (28, 52), (48, 72), (44, 76)]),
                ("+", [(12, 68), (16, 64), (36, 84), (32, 88)])]),
    ("aim", [("+", circle(50, 50, 36)), ("-", circle(50, 50, 28)), ("+", box(46, 4, 54, 34)),
             ("+", box(46, 66, 54, 96)), ("+", box(4, 46, 34, 54)), ("+", box(66, 46, 96, 54)),
             ("+", circle(50, 50, 5))]),
    ("reload", [("+", circle(50, 52, 38)), ("-", circle(50, 52, 26)),
                ("-", [(50, 52), (58, 0), (100, 0), (100, 44)]),
                ("+", [(50, 2), (76, 20), (50, 38)])]),
    ("grenade", [("+", ellipse(46, 62, 27, 32)), ("+", box(34, 16, 58, 32)),
                 ("+", [(56, 14), (74, 20), (84, 48), (76, 52), (66, 28), (56, 26)]),
                 ("-", circle(28, 16, 7)), ("+", circle(24, 18, 11)), ("-", circle(24, 18, 6)),
                 ("-", box(16, 50, 76, 54)), ("-", box(16, 68, 76, 72)), ("-", box(44, 34, 48, 96))]),
    ("medkit", [("+", box(36, 14, 64, 34)), ("-", box(43, 21, 57, 34)), ("+", box(8, 28, 92, 86)),
                ("-", box(43, 36, 57, 78)), ("-", box(29, 50, 71, 64))]),
    ("bag", [("+", ellipse(50, 16, 14, 12)), ("-", ellipse(50, 16, 7, 6)),
             ("+", ellipse(50, 42, 32, 28)), ("+", box(18, 42, 82, 92)),
             ("-", box(28, 56, 72, 60)), ("-", box(28, 56, 32, 80)), ("-", box(68, 56, 72, 80)),
             ("-", box(28, 76, 72, 80)), ("+", box(6, 52, 14, 84)), ("+", box(86, 52, 94, 84))]),
    ("rifle", [("+", [(2, 44), (22, 40), (62, 40), (62, 44), (98, 44), (98, 49), (66, 49), (66, 53),
                      (52, 53), (56, 74), (46, 76), (40, 54), (36, 54), (32, 68), (24, 68), (26, 53),
                      (18, 52), (4, 60)]), ("+", box(34, 32, 50, 38)), ("+", box(39, 36, 45, 42))]),
    ("pistol", [("+", [(12, 28), (88, 28), (88, 46), (46, 46), (42, 58), (34, 58), (28, 82), (8, 82),
                       (14, 46), (12, 40)]), ("+", box(80, 22, 86, 30))]),
    ("fist", [("+", [(20, 38), (80, 38), (84, 62), (72, 78), (72, 92), (34, 92), (34, 78), (18, 64)]),
              ("+", circle(27, 36, 9.5)), ("+", circle(43, 32, 10)), ("+", circle(59, 32, 10)),
              ("+", circle(74, 36, 9.5)), ("-", box(34, 34, 36, 52)), ("-", box(50, 32, 52, 52)),
              ("-", box(66, 34, 68, 52)), ("-", box(20, 56, 58, 59))]),
    ("target", [("+", circle(50, 50, 44)), ("-", circle(50, 50, 34)), ("+", circle(50, 50, 24)),
                ("-", circle(50, 50, 14)), ("+", circle(50, 50, 7))]),
    ("shirt", [("+", [(34, 10), (6, 24), (14, 50), (27, 45), (27, 92), (73, 92), (73, 45), (86, 50),
                      (94, 24), (66, 10)]), ("-", ellipse(50, 10, 13, 10))]),
    ("turtle", [("+", [(12, 62), (15, 44), (25, 29), (40, 20), (54, 20), (67, 28), (76, 43), (79, 62)]),
                ("+", [(70, 62), (78, 48), (82, 36), (90, 31), (98, 37), (98, 47), (90, 52), (86, 66)]), ("-", circle(91, 40, 2.6)),
                ("+", [(18, 66), (36, 66), (34, 88), (18, 88)]), ("+", [(56, 66), (74, 66), (77, 88), (60, 88)]), ("+", [(4, 74), (14, 62), (18, 70)]),
                ("+", box(12, 63, 80, 72)), ("-", box(14, 60, 76, 63)), ("-", [(37, 30), (55, 30), (61, 44), (46, 54), (31, 44)]), ("+", [(40, 33), (52, 33), (57, 43), (46, 50), (35, 43)])]),
    ("trash", [("+", box(38, 6, 62, 16)), ("+", box(12, 14, 88, 26)),
               ("+", [(18, 32), (82, 32), (76, 94), (24, 94)]), ("-", box(34, 42, 40, 84)),
               ("-", box(47, 42, 53, 84)), ("-", box(60, 42, 66, 84))]),
    ("plus", [("+", box(41, 12, 59, 88)), ("+", box(12, 41, 88, 59))]),
    ("infinity", [("+", ellipse(29, 50, 26, 22)), ("-", ellipse(29, 50, 15, 11)),
                  ("+", ellipse(71, 50, 26, 22)), ("-", ellipse(71, 50, 15, 11))]),
    ("can", [("+", [(30, 8), (70, 8), (76, 18), (76, 84), (70, 94), (30, 94), (24, 84), (24, 18)]),
             ("-", [(58, 24), (36, 54), (48, 54), (40, 80), (64, 46), (52, 46)])]),
    ("star", [("+", [(50 + r * math.sin(i * math.pi / 5), 53 - r * math.cos(i * math.pi / 5))
                     for i, r in enumerate([48, 20] * 5)])]),
    ("gem", [("+", [(26, 14), (74, 14), (96, 42), (50, 92), (4, 42)]), ("-", [(20, 40), (36, 40), (46, 72)]),
             ("-", [(80, 40), (64, 40), (54, 72)])]),
    ("lean left", figure((28, 24), [((34, 38), (50, 62), 9), ((50, 62), (42, 90), 6.5),
                                    ((50, 62), (64, 90), 6.5), ((34, 40), (20, 54), 5.5),
                                    ((36, 40), (52, 44), 5.5)])
     + [("+", [(70, 34), (92, 18), (92, 50)])]),
    ("lean right", figure((72, 24), [((66, 38), (50, 62), 9), ((50, 62), (58, 90), 6.5),
                                     ((50, 62), (36, 90), 6.5), ((66, 40), (80, 54), 5.5),
                                     ((64, 40), (48, 44), 5.5)])
     + [("+", [(30, 34), (8, 18), (8, 50)])]),
    ("motorcycle", [("+", circle(21, 68, 19)), ("-", circle(21, 68, 10)), ("+", circle(79, 68, 19)),
                    ("-", circle(79, 68, 10)), ("+", limb((21, 68), (40, 46), 4.5)),
                    ("+", limb((79, 68), (66, 26), 4)), ("+", limb((66, 26), (54, 22), 4)),
                    ("+", [(6, 38), (36, 38), (46, 42), (56, 32), (68, 34), (70, 46), (60, 66), (40, 66), (32, 50), (8, 46)]),
                    ("+", circle(74, 38, 7))]),
    ("horn", [("+", [(8, 38), (28, 38), (60, 14), (60, 86), (28, 62), (8, 62)]),
              ("+", circle(68, 50, 24)), ("-", circle(66, 50, 17)), ("+", box(56, 26, 60, 74)),
              ("+", circle(80, 50, 5)), ("-", box(60, 0, 70, 100)),
              ("+", limb((80, 26), (94, 14), 4)), ("+", limb((82, 50), (97, 50), 4)),
              ("+", limb((80, 74), (94, 86), 4))]),
    ("exit", [("+", box(12, 8, 58, 92)), ("-", box(22, 18, 58, 82)), ("+", box(38, 43, 76, 57)),
              ("+", [(70, 26), (96, 50), (70, 74)])]),
    ("scope", [("+", box(14, 38, 86, 62)), ("+", box(4, 30, 26, 70)), ("+", box(70, 26, 96, 74)),
               ("+", box(42, 26, 58, 40)), ("+", box(34, 60, 42, 80)), ("+", box(58, 60, 66, 80)),
               ("+", box(26, 78, 74, 88)), ("-", box(74, 34, 79, 66))]),
    ("footsteps", [("+", ellipse(32, 60, 14, 21, 0.10)), ("+", ellipse(34, 86, 10, 10)), ("-", box(16, 74, 50, 78)),
                   ("+", ellipse(68, 28, 14, 21, -0.10)), ("+", ellipse(66, 54, 10, 10)), ("-", box(50, 42, 84, 46))]),
    ("airdrop", [("+", box(14, 50, 86, 94)), ("-", box(20, 64, 80, 68)), ("-", box(47, 50, 53, 94)),
                 ("+", [(50 + r * math.sin(i * math.pi / 5), 25 - r * math.cos(i * math.pi / 5))
                        for i, r in enumerate([24, 10] * 5)])]),
    ("door", [("+", box(22, 6, 78, 94)), ("-", box(32, 16, 68, 94)), ("+", [(34, 18), (60, 28), (60, 98), (34, 92)]), ("-", circle(53, 60, 4.5))]),
    ("boat", [("+", [(4, 56), (24, 62), (76, 62), (97, 44), (88, 78), (74, 86), (26, 86), (12, 76)]), ("+", box(30, 32, 34, 62)), ("+", box(62, 32, 66, 62)),
              ("+", [(24, 34), (32, 22), (64, 22), (72, 34)]), ("+", limb((8, 94), (92, 94), 3))]),
    # Somebody who dances, with two notes.
    ("dance", figure((46, 17), [((46, 32), (50, 56), 8), ((44, 34), (22, 24), 4.5), ((22, 24), (12, 8), 4.5), ((48, 34), (68, 44), 4.5), ((68, 44), (84, 32), 4.5),
                                ((48, 57), (32, 72), 6), ((32, 72), (38, 94), 5.5), ((53, 57), (72, 68), 6), ((72, 68), (68, 92), 5.5)])),
    ("chat", [("+", [(14, 16), (86, 16), (94, 24), (94, 62), (86, 70), (46, 70), (24, 92), (26, 70), (14, 70), (6, 62), (6, 24)]),
              ("-", circle(28, 43, 6.5)), ("-", circle(50, 43, 6.5)), ("-", circle(72, 43, 6.5))]),
    ("mic", MIC),
    ("mic off", MIC + [("-", limb((14, 10), (90, 90), 9)), ("+", limb((14, 10), (90, 90), 4))]),
    ("speaker", SPEAKER + [("+", arc(48, 50, 26, 34, -0.75, 0.75)), ("+", arc(48, 50, 41, 49, -0.80, 0.80))]),
    ("speaker off", SPEAKER + [("+", limb((66, 38), (92, 64), 4.5)), ("+", limb((92, 38), (66, 64), 4.5))]),
]


def icon_glyphs():
    em = GLYPH_PX * SCALE
    pad = SPREAD * SCALE
    size = em + 2 * pad
    glyphs = []
    for index, (_, operations) in enumerate(ICONS):
        picture = Image.new("L", (size, size), 0)
        draw = ImageDraw.Draw(picture)
        for sign, points in operations:
            draw.polygon([(pad + x * em / 100, pad + y * em / 100) for x, y in points],
                         fill=255 if sign == "+" else 0)
        glyphs.append((index, distance_field(np.asarray(picture)), -pad / em, -pad / em, 1.0))
    return glyphs, [], 1.0


def main():
    faces = [# Wider spaces, because thick outlines eat into the gaps.
             text_glyphs(HERE / "fonts/Aileron-BlackItalic.otf", space=1.7),
             text_glyphs(HERE / "fonts/Aileron-Bold.otf"), icon_glyphs()]

    # Pack tallest first, in rows.
    atlas = np.zeros((ATLAS, ATLAS), np.uint8)
    places = {}
    boxes = [(field.shape[0], field.shape[1], face, i, field)
             for face, (glyphs, _, _) in enumerate(faces)
             for i, (_, field, *_rest) in enumerate(glyphs) if field is not None]
    x = y = row = 1
    for height, width, face, i, field in sorted(boxes, key=lambda b: (-b[0], -b[1], b[2], b[3])):
        if x + width + 1 > ATLAS:
            x, y, row = 1, y + row + 1, 0
        if y + height + 1 > ATLAS:
            raise SystemExit("The atlas is full: lower GLYPH_PX")
        atlas[y:y + height, x:x + width] = field
        places[(face, i)] = (x, y, width, height)
        x += width + 1
        row = max(row, height)

    out = bytearray(b"TFT1")
    out += struct.pack("<HHff", ATLAS, len(faces), GLYPH_PX, SPREAD)
    for face, (glyphs, kerning, capital) in enumerate(faces):
        out += struct.pack("<HHf", len(glyphs), len(kerning), capital)
        for i, (code, _, left, top, advance) in enumerate(glyphs):
            out += struct.pack("<HHHHHfff", code, *places.get((face, i), (0, 0, 0, 0)),
                               left, top, advance)
        for a, b, k in kerning:
            out += struct.pack("<HHf", a, b, k)
    out += atlas.tobytes()
    OUT.write_bytes(out)
    print(f"{OUT.name}: {len(out)} bytes, atlas used to row {y + row} of {ATLAS}")


if __name__ == "__main__":
    main()
