"""Ages and paints a human head into Tom and the two deputies. Run with Blender:

    blender --background --factory-startup --python-exit-code 1 --python Tools/make_heads.py [-- Tom]

The head, its pores and its eyes are Epic's MetaHuman files, exported from Unreal into Art/Faces. The skin, hair, wrinkles
and the shape of each face are ours. Writes Head_<name>.glb to Art/Models and its size to Tools/models.json.
"""
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
FACES, OUT = os.path.join(HERE, "..", "Art", "Faces"), os.path.join(HERE, "..", "Art", "Models")
INSIDE = False  # Also the teeth and the inside of the mouth, for a head that talks.
BEFORE, LAST_SCALE = None, None  # For voices/make_talk.py: the points as they came from Epic, and the last stretch they went through.
N = 2048
W, U = np.mgrid[0:N, 0:N].astype(np.float32) / N  # Across, and down from the top, as on a flattened face.
X = np.abs(U - 0.5)
# On that flattened face: eyes at 0.38, nose tip 0.49, mouth 0.586, chin 0.68, jaw 0.77, ears 0.36 from the middle.


def spot(x, w, wide, high, turn=0.0):
    """A soft patch on both sides of the face."""
    a, b = X - x, W - w
    c, s = math.cos(turn), math.sin(turn)
    return np.exp(-((a * c + b * s) / wide) ** 2 - ((b * c - a * s) / high) ** 2)


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def bumps(rng, size, seed=0):
    """Smooth random blotches between 0 and 1."""
    grid = rng.random((size + 1, size + 1)).astype(np.float32)
    x, y = U * size, W * size
    i, j = x.astype(int), y.astype(int)
    fx, fy = x - i, y - j
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    return (grid[j, i] * (1 - fx) + grid[j, i + 1] * fx) * (1 - fy) + (grid[j + 1, i] * (1 - fx) + grid[j + 1, i + 1] * fx) * fy


def blur(x, n):
    k = np.hanning(2 * n + 3)[1:-1]
    k /= k.sum()
    pad = np.pad(x, n, mode="edge")
    pad = np.apply_along_axis(lambda r: np.convolve(r, k, "valid"), 1, pad)
    return np.apply_along_axis(lambda r: np.convolve(r, k, "valid"), 0, pad).astype(np.float32)


def crease(points, width, wobble=0.0, rng=None):
    """A line pressed into the skin along some points, on both sides of the face."""
    out = np.full((N // 2, N // 2), 9.0, np.float32)
    x, w = X[::2, ::2], W[::2, ::2]
    for (x0, w0), (x1, w1) in zip(points, points[1:]):
        dx, dw = x1 - x0, w1 - w0
        t = np.clip(((x - x0) * dx + (w - w0) * dw) / (dx * dx + dw * dw + 1e-12), 0, 1)
        out = np.minimum(out, np.hypot(x - x0 - t * dx, w - w0 - t * dw))
    return np.repeat(np.repeat(np.exp(-(out / width) ** 2), 2, 0), 2, 1)


def hairs(rng, where, count, length, lean, thick=1):
    """Short hairs, thickest where the mask is strong. Lean gives their direction at each place."""
    drawn = np.zeros((N, N), np.float32)
    p = where[::8, ::8].astype(np.float64).ravel()
    cells = rng.choice(len(p), count, p=p / p.sum())
    u = ((cells % (N // 8)) + rng.random(count)) * 8
    w = ((cells // (N // 8)) + rng.random(count)) * 8
    a = lean(u / N, w / N) + rng.normal(0, 0.28, count)
    size = length * N * rng.uniform(0.5, 1.2, count)
    bend = rng.normal(0, 0.35, count)
    dark = rng.uniform(0.45, 1, count)
    for t in np.linspace(0, 1, 26):
        x, y = u + np.cos(a + bend * t) * size * t, w + np.sin(a + bend * t) * size * t
        fade = dark * (1 - t ** 3)
        for dx in range(thick):
            i, j = np.clip((x + dx).astype(int), 0, N - 1), np.clip(y.astype(int), 0, N - 1)
            np.maximum.at(drawn, (j, i), fade)
    return drawn


def load(name, colour=True):
    image = bpy.data.images.load(os.path.join(FACES, name + ".png"))
    image.colorspace_settings.name = "Non-Color"
    data = np.empty(image.size[0] * image.size[1] * 4, np.float32)
    image.pixels.foreach_get(data)
    return data.reshape(image.size[1], image.size[0], 4)[::-1, :, :3]


def tiled(picture, times):
    n = picture.shape[0]
    return picture[(W * n * times).astype(int) % n, (U * n * times).astype(int) % n]


def picture(name, pixels, colour, size=N):
    image = bpy.data.images.new(name, size, size)
    image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    data = np.clip(pixels, 0, 1)
    if colour:
        data = np.where(data <= 0.0031308, data * 12.92, 1.055 * data ** (1 / 2.4) - 0.055)
    image.pixels.foreach_set(np.dstack([data[::-1], np.ones(pixels.shape[:2])]).astype(np.float32).ravel())
    image.pack()
    return image


def surface(name, colour, normal=None, rough=0.5):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    shader = nodes["Principled BSDF"]
    node = nodes.new("ShaderNodeTexImage")
    node.image = colour
    links.new(node.outputs["Color"], shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = rough
    if normal:
        node = nodes.new("ShaderNodeTexImage")
        node.image = normal
        turn = nodes.new("ShaderNodeNormalMap")
        links.new(node.outputs["Color"], turn.inputs["Color"])
        links.new(turn.outputs["Normal"], shader.inputs["Normal"])
    return m


def brow_lean(u, w):
    side = np.sign(u - 0.5)
    x = np.abs(u - 0.5)
    # Up near the nose, lying down towards the temple.
    a = -1.25 + 1.15 * np.clip((x - 0.05) / 0.07, 0, 1) + 0.35 * np.clip((x - 0.13) / 0.04, 0, 1)
    return np.where(side > 0, a, np.pi - a)


def paint(face, rng):
    old, skin = face["age"], np.array(face["skin"], np.float32)
    blotch, fine, spots = bumps(rng, 9), bumps(rng, 60), bumps(rng, 26)
    nose = spot(0, 0.485, 0.07, 0.055)
    cheek, ear = spot(0.20, 0.52, 0.085, 0.07), spot(0.36, 0.46, 0.05, 0.12)
    socket = spot(0.12, 0.385, 0.075, 0.040)
    bag = spot(0.115, 0.425, 0.050, 0.013, 0.12)
    lips = spot(0, 0.586, 0.078, 0.030) ** 0.9
    lips = ramp(lips * (1 - 0.35 * ramp(np.abs(W - 0.586), 0.022, 0.036)), 0.35, 0.75)

    colour = np.ones((N, N, 3), np.float32) * skin
    colour *= (0.86 + 0.20 * blotch + 0.10 * fine)[..., None]
    red = np.clip(0.55 * nose + 0.50 * cheek * (0.5 + 0.8 * blotch) + 0.6 * ear + 0.2 * spot(0, 0.68, 0.06, 0.03), 0, 1) * (0.45 + 0.55 * old)
    colour *= 1 - red[..., None] * np.array((0.04, 0.34, 0.36))
    colour *= 1 - (np.clip(0.55 * socket + 0.45 * bag, 0, 1) * (0.4 + 0.6 * old))[..., None] * np.array((0.40, 0.50, 0.42))
    # The edge of the eyelids, and lashes seen from a distance.
    lid = np.exp(-((W - 0.380 - 0.05 * (X - 0.12) ** 2 * 8) / 0.0065) ** 2) * ramp(X, 0.052, 0.066) * (1 - ramp(X, 0.165, 0.178))
    colour *= 1 - 0.72 * lid[..., None]
    if old > 0.5:
        marks = ramp(spots, 0.78, 0.86) * bumps(rng, 40) * (0.3 + 0.7 * ramp(X, 0.08, 0.25))
        colour *= 1 - 0.32 * marks[..., None] * np.array((0.7, 1, 1.1))
    mouth = np.array(face["lips"], np.float32) * (0.85 + 0.3 * fine)[..., None]
    colour = colour * (1 - lips[..., None] * 0.8) + mouth * lips[..., None] * 0.8

    # The skin itself: pores everywhere, and lines where a face has folded for years.
    deep = np.zeros((N, N), np.float32)
    for i, w in enumerate((0.205, 0.236, 0.268, 0.296)):
        deep += 0.75 * crease([(0, w + 0.006), (0.05, w - 0.002), (0.10, w + 0.002), (0.16, w + 0.014), (0.21, w + 0.034)], 0.0030) * (0.6 + 0.8 * bumps(rng, 14)) * (1 - ramp(X, 0.13, 0.22))
    deep += 0.55 * crease([(0.020, 0.306), (0.019, 0.322), (0.024, 0.340)], 0.0048) + 0.35 * crease([(0.0, 0.356), (0.03, 0.359)], 0.0042)
    for end in ((0.232, 0.362), (0.240, 0.383), (0.236, 0.405), (0.225, 0.424)):
        deep += 0.42 * crease([(0.188, 0.383 + (end[1] - 0.383) * 0.25), ((0.188 + end[0]) / 2, 0.385 + (end[1] - 0.383) * 0.72), end], 0.0026) * (1 - 0.7 * ramp(X, 0.205, 0.24))
    deep += 0.55 * crease([(0.066, 0.406), (0.080, 0.421), (0.098, 0.431), (0.120, 0.435), (0.142, 0.432), (0.164, 0.423)], 0.0056)
    deep += 0.28 * crease([(0.072, 0.424), (0.092, 0.446), (0.118, 0.457), (0.146, 0.457)], 0.0070)
    fold = crease([(0.086, 0.498), (0.108, 0.530), (0.122, 0.570), (0.122, 0.606)], 0.0052)
    deep += 1.35 * fold + 0.7 * crease([(0.092, 0.606), (0.098, 0.640), (0.100, 0.668)], 0.0042)
    deep += 0.6 * crease([(0, 0.632), (0.045, 0.638)], 0.0042)
    for w in (0.80, 0.86, 0.915):
        deep += 0.7 * crease([(0, w + 0.012), (0.10, w), (0.24, w - 0.028)], 0.0042)
    deep *= old
    height = -deep * 3.4 + 0.9 * bag * old * 2.5 + (fine - 0.5) * 0.35 + (bumps(rng, 130) - 0.5) * 0.35
    colour *= 1 - np.clip(0.30 * deep, 0, 0.5)[..., None] * np.array((0.8, 1.0, 1.0))

    # Hair. A mask says where, and each hair is drawn.
    grey = np.array(face["hair"], np.float32)
    line = 0.165 + 0.030 * np.cos(np.clip(X / 0.20, 0, 1) * np.pi) + 0.55 * np.clip(X - 0.215, 0, 1) ** 1.0
    scalp = (1 - ramp(W + 0.018 * (bumps(rng, 50) - 0.5), line - 0.012, line + 0.018))
    side = ramp(X, 0.248, 0.272) * (1 - ramp(W, 0.40, 0.47)) * (1 - ramp(X, 0.40, 0.42))
    ears = ramp(X, 0.262, 0.285) * (1 - ramp(X, 0.408, 0.424)) * ramp(W, 0.345, 0.375) * (1 - ramp(W, 0.55, 0.58))
    back = ramp(X, 0.405, 0.425) * (1 - ramp(W + 0.02 * (bumps(rng, 50) - 0.5), 0.50, 0.56))
    scalp = np.clip(scalp + side + back, 0, 1) * (1 - ears)
    scalp = blur(scalp, 9)
    down = lambda u, w: np.where(u > 0.5, 1, -1) * 0.25 + np.pi / 2 * np.where(w > 0.12, 1, 0.8) + (np.where(u > 0.5, -1, 1) * 0.5) * (np.abs(u - 0.5) > 0.2)
    drawn = hairs(rng, scalp + 1e-9, 52000, 0.020, down, 2)
    cover = np.clip(scalp * 0.62 + drawn * 0.8 * (scalp > 0.1), 0, 1)
    shade = grey * (0.45 + 0.85 * drawn * (0.6 + 0.8 * bumps(rng, 220)))[..., None]
    colour = colour * (1 - cover[..., None]) + shade * cover[..., None]
    height += drawn * 1.0

    x = np.clip((X - 0.028) / 0.135, 0, 1)
    arch = 0.333 - 0.018 * np.sin(np.clip(x * 1.15, 0, 1) * np.pi * 0.62) + 0.020 * x ** 3
    band = np.exp(-((W - arch) / (0.0125 * (1.1 - 0.55 * x))) ** 2) * ramp(X, 0.026, 0.045) * (1 - ramp(X, 0.150, 0.172))
    brow = hairs(rng, band + 1e-9, 2600 if old > 0.5 else 2000, 0.021 if old > 0.5 else 0.015, brow_lean, 2)
    cover = np.clip(brow * 0.9 + blur(band, 6) * 0.30, 0, 1)
    colour = colour * (1 - cover[..., None]) + np.array(face["brows"], np.float32) * (0.5 + 0.7 * brow)[..., None] * cover[..., None]
    height += brow * 2.2

    jaw = ramp(W, 0.535, 0.60) * (1 - ramp(W, 0.80, 0.86)) * (1 - ramp(X, 0.275, 0.315))
    jaw *= 1 - (1 - ramp(X, 0.125, 0.19)) * (1 - ramp(W, 0.535, 0.545))
    lip_top = spot(0, 0.542, 0.088, 0.017)
    jaw = np.clip(jaw * ramp(W - 0.585 + 0.9 * np.clip(X - 0.16, 0, 1) * -1.0 + 0.10 * ramp(X, 0.09, 0.16), 0.01, 0.06) + lip_top + side * 0.4, 0, 1) * (1 - lips)
    jaw *= 1 - 0.8 * crease([(0.086, 0.498), (0.108, 0.530), (0.118, 0.560)], 0.010)
    if face["stubble"]:
        dots = hairs(rng, jaw + 1e-9, 60000, 0.0032, lambda u, w: np.full(len(u), np.pi / 2), 2)
        cover = np.clip(dots * 0.75 + jaw * 0.24, 0, 1) * face["stubble"]
        beard = np.array(face["beard"], np.float32) * (0.55 + 0.9 * dots * bumps(rng, 300))[..., None]
        colour = colour * (1 - cover[..., None]) + beard * cover[..., None]
        height += dots * 0.8 * face["stubble"]
    if face["moustache"]:
        band = spot(0, 0.546, 0.082, 0.0145) * (1 - 0.8 * spot(0, 0.520, 0.018, 0.020)) + 0.8 * spot(0.092, 0.566, 0.014, 0.018)
        out = lambda u, w: np.where(u > 0.5, np.pi / 2 - 0.75, np.pi / 2 + 0.75)
        drawn = hairs(rng, np.clip(band, 0, 1) ** 1.4 + 1e-9, 5200, 0.020, out, 2)
        cover = np.clip(drawn + band * 0.6, 0, 1)
        colour = colour * (1 - cover[..., None]) + np.array(face["brows"], np.float32) * (0.4 + 0.9 * drawn)[..., None] * cover[..., None]
        height += drawn * 2.6 + band * 3

    # From heights to a normal map, with Epic's pores on top.
    height = height.astype(np.float32)
    dx, dy = np.gradient(blur(height, 1), axis=1), np.gradient(blur(height, 1), axis=0)
    pores = tiled(load("T_SkinMicroNormal"), 9)[..., :2] * 2 - 1
    wide = tiled(load("T_Pores_Neutral_Normal3C"), 5)
    wide = (wide[..., 2:3] - wide[..., 2:3].mean()) * 0.0
    hairy = np.clip(scalp, 0, 1)[..., None]
    flat = pores * (0.30 + 0.30 * (nose + cheek))[..., None] * (1 - 0.7 * hairy) + wide
    normal = np.dstack([-dx * 0.75 + flat[..., 0], dy * 0.75 + flat[..., 1], np.ones((N, N))])
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    return colour, normal * 0.5 + 0.5, {"bag": bag, "fold": fold, "socket": socket}


def fat_on(co):
    """Full cheeks, jowls, a double chin and a thick neck. Works from where a point is, and stays clear of the lips."""
    x, y, z = np.abs(co[:, 0]), co[:, 1], co[:, 2]
    side = np.sign(co[:, 0])

    def around(at, size):
        return np.exp(-sum(((c - a) / s) ** 2 for c, a, s in zip((x, y, z), at, size)))
    jowl, cheek, chin = around((0.058, -0.066, 1.529), (0.028, 0.048, 0.036)), around((0.060, -0.080, 1.566), (0.028, 0.036, 0.026)), around((0, -0.082, 1.489), (0.050, 0.036, 0.016))
    neck = np.clip((1.512 - z) / 0.030, 0, 1)
    neck = neck * neck * (3 - 2 * neck)
    front = np.clip((0.010 - y) / 0.060, 0, 1)
    more = np.zeros_like(co)
    more[:, 0] = side * (0.0125 * jowl + 0.0060 * cheek) + co[:, 0] * 0.16 * neck
    more[:, 1] = -0.0040 * jowl - 0.0045 * cheek - 0.0170 * chin - 0.0100 * neck * front
    more[:, 2] = -0.0055 * jowl - 0.0150 * chin
    return more


def reshape(co, uv, old, face):
    """Moves the bones and flesh under the paint. Everything in metres, with the face towards -Y."""
    x, w = np.abs(uv[:, 0] - 0.5), 1 - uv[:, 1]
    side = np.sign(co[:, 0])

    def near(a, b, wide, high):
        return np.exp(-((x - a) / wide) ** 2 - ((w - b) / high) ** 2)
    if "fat" in face:
        # Straight down into the collar, instead of out into shoulders that would show through the shirt.
        co = co.copy()
        far = np.hypot(co[:, 0], co[:, 1] + 0.004)
        less = np.where(co[:, 2] < 1.49, np.minimum(1, 0.059 / np.maximum(far, 1e-4)), 1)
        co[:, 0] *= less
        co[:, 1] = (co[:, 1] + 0.004) * less - 0.004
    out = co.copy()
    # Out is towards the front or the side, whichever way that part of the face looks.
    out[:, 1] -= old * (0.0032 * near(0.10, 0.335, 0.08, 0.022) + 0.0024 * near(0.115, 0.432, 0.045, 0.012) - 0.0040 * near(0.118, 0.565, 0.018, 0.045))
    out[:, 0] -= side * old * max(0, 1 - face.get("fat", 0)) * 0.0062 * near(0.215, 0.565, 0.060, 0.050)  # Hollow cheeks.
    out[:, 0] += side * old * (0.0042 * near(0.205, 0.695, 0.060, 0.040) + 0.0030 * near(0.235, 0.455, 0.05, 0.03))
    out[:, 2] -= old * (0.0040 * near(0.17, 0.70, 0.07, 0.05) + 0.0022 * near(0.09, 0.61, 0.02, 0.02) + 0.0016 * near(0.15, 0.36, 0.03, 0.02))
    nose = near(0, 0.485, 0.055, 0.045)
    out[:, 0] *= 1 + face["nose"] * 0.20 * nose
    out[:, 1] -= (0.0045 * face["nose"]) * near(0, 0.43, 0.030, 0.050) + 0.0022 * face["nose"] * nose
    out[:, 2] -= 0.0035 * face["nose"] * near(0, 0.500, 0.045, 0.030)
    ear = np.exp(-((x - 0.36) / 0.055) ** 2 - ((w - 0.46) / 0.12) ** 2)
    out[:, 0] += side * 0.004 * old * ear
    out += face.get("fat", 0) * fat_on(co)
    centre = 1.560
    jaw = near(0.10, 0.70, 0.20, 0.09)
    out[:, 0] *= 1 + face["jaw"] * jaw
    out[:, 0] *= face["wide"]
    out[:, 2] = centre + (out[:, 2] - centre) * face["long"]
    return out


def eye_picture(rng, iris_at, iris_radius, tint):
    """The white of the eye with an iris set into it, where this mesh wants it."""
    n = 1024
    white, iris = load("T_EyeSclera_D"), load("T_Iris001_01_D")
    w, u = np.mgrid[0:n, 0:n].astype(np.float32) / n
    k = white.shape[0]
    out = white[(w * k).astype(int), (u * k).astype(int)] ** 2.2 * np.array((0.60, 0.55, 0.50))
    r = np.hypot(u - iris_at[0], w - iris_at[1]) / iris_radius
    k = iris.shape[0]
    iu, iw = np.clip(0.5 + (u - iris_at[0]) / iris_radius * 0.46, 0, 0.999), np.clip(0.5 + (w - iris_at[1]) / iris_radius * 0.46, 0, 0.999)
    inner = iris[(iw * k).astype(int), (iu * k).astype(int)] ** 2.2 * np.array(tint) * 2.2
    inner = inner * (1 - 0.75 * np.clip((r - 0.80) / 0.2, 0, 1))[..., None]
    mix = np.clip((1.03 - r) / 0.08, 0, 1)[..., None]
    return picture("EyeColour", out * (1 - mix) + inner * mix, True, n)


FACES_OF = {
    "Tom": dict(age=1.0, skin=(0.40, 0.235, 0.165), lips=(0.26, 0.115, 0.10), hair=(0.125, 0.115, 0.105), brows=(0.085, 0.072, 0.060), beard=(0.20, 0.19, 0.18), stubble=0.95, moustache=False,
                nose=1.0, jaw=0.02, wide=1.0, long=1.045, eyes=(0.75, 0.95, 1.15)),
    "Ruiz": dict(age=0.55, skin=(0.245, 0.122, 0.069), lips=(0.20, 0.085, 0.07), hair=(0.012, 0.010, 0.009), brows=(0.014, 0.011, 0.009), beard=(0.05, 0.045, 0.045), stubble=0.35, moustache=True,
                 nose=0.6, jaw=0.05, fat=1.7, wide=1.045, long=1.0, eyes=(0.8, 0.6, 0.45)),
    "Deputy": dict(age=0.12, skin=(0.42, 0.25, 0.175), lips=(0.30, 0.13, 0.11), hair=(0.055, 0.032, 0.016), brows=(0.050, 0.030, 0.016), beard=(0.12, 0.085, 0.06), stubble=0.25, moustache=False,
                   nose=0.1, jaw=0.035, fat=0.9, wide=1.0, long=1.02, eyes=(0.8, 0.95, 0.9)),
}


def make(name, face):
    rng = np.random.default_rng(sum(map(ord, name)))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(FACES, "head.fbx"))
    obj = next(o for o in bpy.data.objects if o.type == "MESH")
    world = obj.matrix_world.copy()
    obj.parent = None
    obj.modifiers.clear()
    obj.vertex_groups.clear()
    obj.data.transform(world)
    obj.matrix_world.identity()
    for o in [o for o in bpy.data.objects if o is not obj]:
        bpy.data.objects.remove(o)
    names = [m.name for m in obj.data.materials]
    keep = {next(i for i, n in enumerate(names) if n.startswith(part)): new for new, part in enumerate(("head_shader", "eyeLeft", "eyeRight") + (("teeth_shader",) if INSIDE else ()))}
    import bmesh
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    # The collar hides everything below the neck.
    # An open shirt collar hides less than a coat, so a deputy keeps more of his neck.
    lowest = 1.405 if "fat" in face else 1.452
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index not in keep or max(v.co.z for v in f.verts) < lowest], context="FACES")
    for f in bm.faces:
        f.material_index = keep[f.material_index]
        f.smooth = True
    # Most of it is far too fine for a face that is never closer than an arm's length, but it is what a face looks like.
    bm.to_mesh(obj.data)
    bm.free()
    mesh = obj.data
    count = len(mesh.vertices)
    co = np.empty(count * 3)
    mesh.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    uv, part = np.zeros((count, 2)), np.zeros(count, int)
    layer = mesh.uv_layers.active.data
    sides = np.array([p.material_index for p in mesh.polygons])
    for p in mesh.polygons:
        for i in p.loop_indices:
            v = mesh.loops[i].vertex_index
            uv[v] = layer[i].uv
            part[v] = p.material_index
    global BEFORE, LAST_SCALE
    BEFORE, LAST_SCALE = co.copy(), (1.045 * face["wide"], 1.045, 1.045 * face["long"])
    # Where the iris sits: the frontmost point of the eyeball.
    eye = np.flatnonzero(part == 1)
    front = eye[np.argmin(co[eye][:, 1])]
    reach = np.linalg.norm(co[eye] - co[front], axis=1)
    ring = eye[np.abs(reach - 0.0060) < 0.0006]
    radius = float(np.median(np.hypot(*(uv[ring] - uv[front]).T)))
    colour, normal, _ = paint(face, rng)
    skin = part == 0
    co[skin] = reshape(co[skin], uv[skin], face["age"], face)
    for side in (1, 2, 3):
        which = part == side
        co[which, 0] *= face["wide"]
        co[which, 2] = 1.560 + (co[which, 2] - 1.560) * face["long"]
    mesh.vertices.foreach_set("co", co.ravel())
    mesh.materials.clear()
    mesh.materials.append(surface("Skin", picture("SkinColour", colour, True), picture("SkinNormal", normal, False), 0.52))
    eyes = surface("Eyes", eye_picture(rng, (uv[front][0], 1 - uv[front][1]), radius, face["eyes"]), rough=0.06)
    mesh.materials.append(eyes)
    # Swapping materials forgets which face had which.
    mesh.polygons.foreach_set("material_index", np.where(sides == 3, 2, sides > 0).astype(np.int32))
    if INSIDE:
        mesh.materials.append(surface("Teeth", picture("TeethColour", load("T_Teeth_BaseColor") ** 2.2 * np.array((0.62, 0.52, 0.40)), True, load("T_Teeth_BaseColor").shape[0]), rough=0.35))
    # Around the head bone of Unreal's mannequin, which is where the game hangs it.
    from mathutils import Matrix
    mesh.transform(Matrix.Scale(1.045, 4) @ Matrix.Translation((0, 0.0092, -1.5449)))
    mesh.update()
    obj.name = mesh.name = "Head_" + name
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, f"Head_{name}.glb"), export_format="GLB", use_selection=True, export_image_format="AUTO", export_yup=True, export_tangents=False)
    corners = [v.co for v in mesh.vertices]
    size = [round(max(c[i] for c in corners) - min(c[i] for c in corners), 3) for i in range(3)]
    print(f"HEAD {name} faces={len(mesh.polygons)} size={size} iris={radius:.3f} at {uv[front].round(3)}")
    return size


if __name__ == "__main__":
    only = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(FACES_OF)
    sizes = {f"Head_{name}": {"size": make(name, FACES_OF[name]), "top": [0, 0, 0]} for name in only}
    path = os.path.join(HERE, "models.json")
    with open(path, encoding="utf-8") as f:
        everything = json.load(f)
    everything.update(sizes)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(everything, f, indent="\t", sort_keys=True)
        f.write("\n")
    print("HEADS_OK")
