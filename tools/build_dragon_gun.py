"""Makes content/models/khmerdragon.glb, the rifle "Khmer Dragon - Royal Angkor", out of its painting (gold, blue enamel and
blue flames on a clear ground, muzzle on the left).

    c++ -O2 -std=c++17 tools/simplify.cpp -o simplify
    python3 tools/build_dragon_gun.py painting.png body.png ./simplify content/models/khmerdragon.glb

body.png is the same painting with its colors pulled over the edge. The gun gets round where it is thin and high where there
is gold. Everything finer is in the pictures. Joints: gun.body, gun.magazine, gun.sight. The alpha of the color picture holds
the flames around the gun, see Effects::flames.
"""
import sys

import cv2
import numpy as np
from PIL import Image
from scipy import ndimage as nd
from skimage import measure

from glb_kit import Target, at
from rig_angel import lighter, unit

WIDE, HIGH = 2048, 683
LONG = 1.024             # meters
SIZE = LONG / WIDE       # of a pixel
MIDDLE = (0.659 - LONG / 2, -0.010)  # z and y of the middle of the painting, seen from the hand
GRID = 2.6               # pixels between the points of the volume
FORMS = ((5200, 1500, 700), (1700, 420, 200), (520, 130, 70))  # triangles: body, magazine, sight


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def inside(points):
    """How far each pixel is within the outline. Below 0: outside."""
    m = np.zeros((HIGH, WIDE), np.uint8)
    cv2.fillPoly(m, [np.array(points, np.int32)], 1)
    return (cv2.distanceTransform(m, cv2.DIST_L2, 5) - cv2.distanceTransform(1 - m, cv2.DIST_L2, 5)).astype(np.float32)


def main(painting, body, program, target):
    paint = np.asarray(Image.open(painting).convert("RGBA").resize((WIDE, HIGH), Image.LANCZOS)).astype(np.float32) / 255
    color = np.asarray(Image.open(body).convert("RGB").resize((WIDE, HIGH), Image.LANCZOS)).astype(np.float32) / 255
    alpha, rgb = paint[..., 3], paint[..., :3]
    hsv = cv2.cvtColor(rgb, cv2.COLOR_RGB2HSV)
    light = rgb @ np.array([0.3, 0.59, 0.11], np.float32)
    fire = step(185, 197, hsv[..., 0]) * (1 - step(222, 232, hsv[..., 0])) * step(0.35, 0.6, hsv[..., 1]) * step(0.62, 0.85, hsv[..., 2])
    fire = np.maximum(fire, step(0.80, 0.95, hsv[..., 2]) * step(175, 185, hsv[..., 0]) * (1 - step(222, 232, hsv[..., 0])) * step(0.12, 0.3, hsv[..., 1]))
    gold = step(18, 26, hsv[..., 0]) * (1 - step(54, 64, hsv[..., 0])) * step(0.35, 0.55, hsv[..., 1]) * step(0.30, 0.50, hsv[..., 2]) * (alpha > 0.5)

    # The solid gun: no flames, no crumbs, no holes but the one for the finger.
    solid = ((alpha > 0.80) & (cv2.GaussianBlur(fire, (0, 0), 2.0) < 0.42)).astype(np.uint8)
    solid = cv2.morphologyEx(solid, cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (15, 15)))
    solid = cv2.morphologyEx(solid, cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (7, 7)))
    name, _ = nd.label(solid)
    solid = nd.binary_fill_holes(name == np.argmax(np.bincount(name.ravel())[1:]) + 1)
    ring = nd.label((alpha < 0.3) & (inside([(1165, 322), (1282, 322), (1282, 408), (1165, 408)]) > 0))
    solid &= ~nd.binary_opening(ring[0] > 0, iterations=3)
    # Flames cover the front of the magazine in the painting. The metal below them is whole.
    solid |= inside([(1000, 420), (1153, 408), (1143, 470), (1122, 525), (1082, 605), (1027, 682), (985, 660)]) > 0
    solid = solid.astype(np.uint8)

    # Half as thick as the gun is high at this place, but never more than a hand can hold.
    deep = cv2.distanceTransform(solid, cv2.DIST_L2, 5)
    around = np.where(solid > 0, cv2.GaussianBlur(cv2.dilate(deep, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (61, 61))), (0, 0), 14), 0)
    half = np.minimum(around * SIZE * 1.02, 0.0225)
    edge = np.maximum(np.minimum(around, 0.016 / SIZE), 4)
    dome = np.sqrt(np.clip(1 - (1 - np.clip(deep / edge, 0, 1)) ** 2, 0, 1))
    raised = cv2.GaussianBlur(gold, (0, 0), 3.0) * 0.0062 + cv2.GaussianBlur(light * solid, (0, 0), 2.0) * 0.0022
    height = half * dome + raised * np.clip(deep / 10, 0, 1)
    # The magazine and the sight are not as thick as the body.
    magazine = inside([(955, 338), (985, 334), (1175, 384), (1165, 420), (1135, 540), (1100, 600), (1040, 690), (1000, 690), (835, 625), (835, 590), (930, 470), (978, 360)])
    sight = inside([(1070, -20), (1262, -20), (1256, 104), (1240, 112), (1090, 112), (1078, 104)])
    height *= 1 - 0.18 * (magazine > 0)

    wide, high = int(WIDE / GRID), int(HIGH / GRID)
    cell = SIZE * GRID
    layers = int(0.034 / cell) + 2
    z = (np.arange(-layers, layers + 1) * cell).astype(np.float32)

    def coarse(a):
        return cv2.resize(a.astype(np.float32), (wide, high), interpolation=cv2.INTER_AREA)

    outside = cv2.distanceTransform(1 - solid, cv2.DIST_L2, 5) * SIZE
    field2 = coarse(np.where(solid > 0, height, -outside))
    # The body has a well where the magazine goes in, so both parts overlap a little.
    keep = {"body": np.minimum(-magazine + 14, -sight + 3), "magazine": magazine + 1, "sight": sight + 1}
    joints = Target([("gun.body", np.eye(4)), ("gun.magazine", np.eye(4)), ("gun.sight", np.eye(4))])

    def place_of(p):
        """Points in pixels and meters of depth to meters, muzzle to +z."""
        return np.stack([p[:, 2], (HIGH / 2 - p[:, 1]) * SIZE + MIDDLE[1], (WIDE / 2 - p[:, 0]) * SIZE + MIDDLE[0]], 1)

    # Pictures. The finest relief comes from the painting itself.
    fine = cv2.GaussianBlur(raised, (0, 0), 2.0) + cv2.GaussianBlur(light, (0, 0), 1.8) * 0.0010
    fine -= cv2.GaussianBlur(fine, (0, 0), 16)
    gx, gy = cv2.Sobel(fine, cv2.CV_32F, 1, 0, scale=1 / 8) / SIZE, cv2.Sobel(fine, cv2.CV_32F, 0, 1, scale=1 / 8) / SIZE
    bump = unit(np.stack([-gx * 0.55, gy * 0.55, np.ones_like(gx)], -1).reshape(-1, 3)).reshape(HIGH, WIDE, 3)
    flame = np.clip(fire * alpha, 0, 1) * (1 - cv2.GaussianBlur(solid.astype(np.float32), (0, 0), 3.0) * 0.62)
    flame = np.clip(flame + 0.55 * cv2.GaussianBlur(flame, (0, 0), 7), 0, 1)
    burn = cv2.GaussianBlur(fire, (0, 0), 1.0)
    jewel = ((hsv[..., 0] < 8) | (hsv[..., 0] > 345)) * step(0.7, 0.85, hsv[..., 1]) * step(0.45, 0.7, hsv[..., 2]) * (alpha > 0.5)
    glow = color * (0.95 * burn + 0.80 * cv2.GaussianBlur(jewel.astype(np.float32), (0, 0), 1.0) + 0.30 * gold + 0.10)[..., None]
    rough = 0.50 - 0.12 * gold - 0.14 * step(200, 215, hsv[..., 0]) * (1 - gold)
    metal = 0.12 + 0.50 * gold
    form = np.stack([np.zeros_like(rough), rough, metal], -1)

    def picture(a, small):
        a = np.clip(a, 0, 1)
        if small:
            a = cv2.resize(a, (1024, 342), interpolation=cv2.INTER_AREA)
        return joints.picture(Image.fromarray((a * 255 + 0.5).astype(np.uint8)))

    material = joints.material(picture(np.dstack([color, flame]), False), picture(form, True), glow=picture(glow, True))
    joints.materials[material]["normalTexture"] = {"index": picture(bump * 0.5 + 0.5, True)}

    for part, (name, region) in enumerate(keep.items()):
        limit = coarse(region) * SIZE
        flat = np.minimum(field2, limit)
        volume = np.minimum(np.minimum(field2[..., None] - np.abs(z), limit[..., None]), flat[..., None] + cell)
        v, f, _, _ = measure.marching_cubes(volume, 0.0)
        p = np.stack([(v[:, 1] + 0.5) * WIDE / wide, (v[:, 0] + 0.5) * HIGH / high, (v[:, 2] - layers) * cell], 1)
        where = place_of(p)
        for form_, counts in enumerate(FORMS):
            c, t = lighter(where, f, np.ones(len(where)), counts[part], program)
            q = c[:, :3]
            n = np.zeros_like(q)
            face = np.cross(q[t[:, 1]] - q[t[:, 0]], q[t[:, 2]] - q[t[:, 0]])
            middle = where[f].mean((0, 1))
            if ((q[t].mean(1) - middle) * face).sum() < 0:
                face, t = -face, t[:, ::-1]
            for k in range(3):
                np.add.at(n, t[:, k], face)
            n = unit(n)
            # The painting lies on both sides. Points at the edge take their color from a little further inside.
            u = (WIDE / 2 - (q[:, 2] - MIDDLE[0]) / SIZE) / WIDE
            w = (HIGH / 2 - (q[:, 1] - MIDDLE[1]) / SIZE) / HIGH
            weight = np.zeros((len(q), 3))
            weight[:, part] = 1
            joints.mesh("gun_" + name + (f"_LOD{form_}" if form_ else ""), q, n, np.stack([u, w], 1), t, weight, material)
            # Along the painting, for the relief.
            mesh = joints.meshes[-1]["primitives"][0]["attributes"]
            used = np.unique(t)
            normal = n[used]
            along = np.tile([0.0, 0.0, -1.0], (len(used), 1))
            along = unit(along - normal * (along * normal).sum(1, keepdims=True))
            up = np.cross(normal, along)
            hand = np.where(up[:, 1] >= 0, 1.0, -1.0)
            mesh["TANGENT"] = joints._numbers(np.hstack([along, hand[:, None]]).astype("<f4"), 5126, "VEC4")
    joints.write(target, "ToToYo tools/build_dragon_gun.py")
    return solid, flame, height


if __name__ == "__main__":
    out = main(*sys.argv[1:5])
    if len(sys.argv) > 5:
        for name, a in zip(("solid", "flame", "height"), out):
            cv2.imwrite(f"{sys.argv[5]}/{name}.png", (a / a.max() * 255).astype(np.uint8))
