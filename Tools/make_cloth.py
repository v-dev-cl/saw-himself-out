"""Weaves the twill of the uniforms: Art/Textures/twill_diff.jpg and twill_nor.jpg, 10 cm of cloth that repeats. Run with Blender:

  blender --background --factory-startup --python-exit-code 1 --python Tools/make_cloth.py
"""
import os

import bpy
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Textures")
os.makedirs(OUT, exist_ok=True)
N, RIBS = 2048, 92
rng = np.random.default_rng(4)
v, u = np.mgrid[0:N, 0:N] / N


def cloud(rough):
    """Smooth random unevenness that repeats, about this many bumps across."""
    fx, fy = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N)
    wide = np.exp(-(fx ** 2 + fy ** 2) / (2 * rough ** 2))
    noise = np.fft.ifft2(np.fft.fft2(rng.standard_normal((N, N))) * wide).real
    return noise / noise.std()


# Diagonal ribs, crossed by the single threads, none of them quite the same.
bend = 0.05 * cloud(9)
rib = 0.5 + 0.5 * np.cos(2 * np.pi * (RIBS * (u + v) + bend))
thread = 0.5 + 0.5 * np.cos(2 * np.pi * (RIBS * 2 * u + bend))
height = rib ** 0.7 * (0.72 + 0.28 * thread) + 0.10 * cloud(260) + 0.05 * cloud(40)
light = 0.40 * (0.70 + 0.42 * (height - height.min()) / np.ptp(height)) * (1 + 0.05 * cloud(30) + 0.035 * cloud(500))
steep = 2.6
dx, dy = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * steep / 2, (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * steep / 2
long = np.sqrt(dx ** 2 + dy ** 2 + 1)
normal = np.stack([-dx / long, dy / long, 1 / long], 2) * 0.5 + 0.5
for name, picture in (("diff", np.repeat(np.clip(light, 0, 1)[..., None] ** (1 / 2.2), 3, 2)), ("nor", normal)):
    if name == "diff":  # The colour is even enough for half the size.
        picture = picture.reshape(N // 2, 2, N // 2, 2, 3).mean((1, 3))
    size = len(picture)
    image = bpy.data.images.new(name, size, size)
    image.colorspace_settings.name = "Non-Color"  # The numbers as they are.
    image.pixels.foreach_set(np.concatenate([picture[::-1], np.ones((size, size, 1))], 2).astype(np.float32).ravel())
    image.file_format = "JPEG"
    image.save(filepath=os.path.abspath(os.path.join(OUT, f"twill_{name}.jpg")), quality=95)
print("CLOTH_OK", round(float(light.mean()), 3))
