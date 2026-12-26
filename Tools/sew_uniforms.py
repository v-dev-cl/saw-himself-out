"""Sews the uniform of a deputy: shirt and trousers cut wider than he is and left to hang by the cloth simulation, and everything that is sewn, pinned
or strapped on them. Run with Blender, once for each deputy:

  blender --background --factory-startup --python-exit-code 1 --python Tools/sew_uniforms.py -- Deputy <folder with the dress forms> [quick]
The forms come from Tools/dress_tom.py with DRESS=forms. It writes Art/Characters/Uniform_<name>.glb, which dress_tom.py puts on the mannequin's bones.
Metres, the face towards -Y, his left is +X. "quick" makes it coarser, to try things out.
"""
import math
import os
import sys
import time

import bpy
import bmesh
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Art", "Characters")
NAME, FORMS = sys.argv[sys.argv.index("--") + 1:][:2]
QUICK = "quick" in sys.argv
GRID, FRAMES = (0.013, 30) if QUICK else (0.0090, 48)
# How far his neck reaches to the sides, to the front and to the back, where the collar goes round it.
NECK = {"Deputy": (0.086, 0.088, 0.075), "Partner": (0.076, 0.080, 0.070)}[NAME]
FAT = {"Deputy": 1.0, "Partner": 0.55}[NAME]
rng = np.random.default_rng(7)

LOOKS = {"Shirt": (0.10, 0.06, 0.035), "Trousers": (0.33, 0.25, 0.14), "Leather": (0.01, 0.01, 0.01), "Badge": (0.8, 0.6, 0.2), "Boots": (0.015, 0.012, 0.01),
         "Button": (0.03, 0.02, 0.012), "Tie": (0.012, 0.012, 0.014), "Patch": (0.45, 0.33, 0.12), "Gear": (0.012, 0.012, 0.012)}


def material(name):
    if name in bpy.data.materials:
        return bpy.data.materials[name]
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    shader = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    shader.inputs["Base Color"].default_value = (*LOOKS[name], 1)
    shader.inputs["Roughness"].default_value = 0.35 if name in ("Leather", "Badge", "Boots") else 0.9
    return m


def add(name, points, faces, look, smooth=True):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([tuple(p) for p in points], [], [tuple(f) for f in faces])
    mesh.materials.append(material(look))
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(mesh)
    bm.free()
    for p in mesh.polygons:
        p.use_smooth = smooth
    return obj


def points_of(obj):
    co = np.empty(len(obj.data.vertices) * 3)
    obj.data.vertices.foreach_get("co", co)
    return co.reshape(-1, 3)


def put(obj, co):
    obj.data.vertices.foreach_set("co", np.asarray(co, float).ravel())
    obj.data.update()


def normals_of(obj):
    n = np.empty(len(obj.data.vertices) * 3)
    obj.data.vertices.foreach_get("normal", n)
    return n.reshape(-1, 3)


def relax(obj, times, keep=None, much=0.5):
    """Evens the cloth out, except where keep is true."""
    edges = np.empty(len(obj.data.edges) * 2, int)
    obj.data.edges.foreach_get("vertices", edges)
    a, b = edges.reshape(-1, 2).T
    co = points_of(obj)
    count = np.bincount(np.concatenate([a, b]), minlength=len(co))[:, None]
    for _ in range(times):
        near = np.zeros_like(co)
        np.add.at(near, a, co[b])
        np.add.at(near, b, co[a])
        moved = co + much * (near / np.maximum(count, 1) - co)
        co = moved if keep is None else np.where(keep[:, None], co, moved)
    put(obj, co)


def tree_of(*objects):
    points, faces = [], []
    for obj in objects:
        first = len(points)
        points += [v.co.copy() for v in obj.data.vertices]
        faces += [[first + i for i in p.vertices] for p in obj.data.polygons]
    return BVHTree.FromPolygons(points, faces)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


# ---------------------------------------------------------------- the body

def load_form():
    points, faces = [], []
    with open(os.path.join(FORMS, NAME + "Outfit.obj"), encoding="utf-8") as f:
        for line in f:
            kind, *rest = line.split()
            if kind == "v":
                points.append(tuple(map(float, rest)))
            elif kind == "f":
                faces.append(tuple(int(i) - 1 for i in rest))
    form = add("Form", points, faces, "Shirt")
    # The neck of the mannequin is an athlete's. The shirt has to close around the neck of the head that goes on it.
    co = points_of(form)
    high = co[:, 2] - 1.5265 - co[:, 1] * 0.42 / 0.91
    side, front, back = NECK
    x, y = co[:, 0], co[:, 1] - 0.004
    far, a = np.hypot(x, y), np.arctan2(x, -y)
    neck = 1 / np.hypot(np.sin(a) / side, np.cos(a) / np.where(np.cos(a) > 0, front, back))
    most = neck - 0.010 + np.maximum(0, -high) * (0.8 + 1.5 * np.abs(np.sin(a)))
    less = np.where((high > -0.075) & (np.abs(x) < 0.24), np.minimum(1, most / np.maximum(far, 1e-4)), 1)
    co[:, 0], co[:, 1] = x * less, y * less + 0.004
    put(form, co)
    relax(form, 2, keep=high < -0.09)
    return form


SHOULDER, ALONG = np.array((0.19, 0.026, 1.436)), np.array((0.62, -0.33, -0.70)) / np.linalg.norm((0.62, -0.33, -0.70))


def arm_place(co):
    """How far down the arm, in metres, with both arms folded to his left: the elbow is at 0.28 and the wrist at 0.56."""
    folded = co * np.stack([np.sign(co[:, 0]), np.ones(len(co)), np.ones(len(co))], 1) - SHOULDER
    return folded @ ALONG


def belt_height(y):
    """The belt goes under the belly in front and over the hips behind."""
    return 0.958 + (0.30 * FAT + 0.06) * np.asarray(y)


def middle_line(co, place, stops):
    """The middle of a limb at each stop, from what is left and right of it."""
    return np.array([co[np.abs(place - s) < 0.02].min(0) * 0.5 + co[np.abs(place - s) < 0.02].max(0) * 0.5 for s in stops])


def shell(form, away, name, look):
    """A closed skin around him, in even squares."""
    obj = form.copy()
    obj.data = form.data.copy()
    obj.name = obj.data.name = name
    bpy.context.collection.objects.link(obj)
    put(obj, points_of(form) + normals_of(form) * away)
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    obj.data.remesh_voxel_size = GRID
    obj.data.remesh_voxel_adaptivity = 0
    bpy.ops.object.voxel_remesh()
    obj.data.materials.clear()
    obj.data.materials.append(material(look))
    for p in obj.data.polygons:
        p.use_smooth = True
    relax(obj, 6)
    return obj


def cut(obj, point, away):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=point, plane_no=away, clear_outer=True, dist=1e-5)
    bm.to_mesh(obj.data)
    bm.free()


def biggest_piece(obj):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    seen, pieces = set(), []
    for v in bm.verts:
        if v in seen:
            continue
        piece, stack = [], [v]
        seen.add(v)
        while stack:
            u = stack.pop()
            piece.append(u)
            for e in u.link_edges:
                w = e.other_vert(u)
                if w not in seen:
                    seen.add(w)
                    stack.append(w)
        pieces.append(piece)
    pieces.sort(key=len, reverse=True)
    bmesh.ops.delete(bm, geom=[v for piece in pieces[1:] for v in piece], context="VERTS")
    bm.to_mesh(obj.data)
    bm.free()


def widen(co, place, stops, middles, radius):
    """Pushes everything out to at least this far from the middle of the limb, so that cloth hangs off it instead of clinging."""
    middle = np.stack([np.interp(place, stops, middles[:, i]) for i in range(3)], 1)
    along = np.gradient(middles, stops, axis=0)
    along = np.stack([np.interp(place, stops, along[:, i]) for i in range(3)], 1)
    along /= np.linalg.norm(along, axis=1)[:, None]
    out = co - middle
    out -= along * (out * along).sum(1)[:, None]
    far = np.linalg.norm(out, axis=1)
    return co + out / np.maximum(far, 1e-4)[:, None] * np.maximum(0, radius - far)[:, None]


# ---------------------------------------------------------------- cloth

def hang(obj, form, pinned, extra, stiff, frames, mass=0.25):
    """Gives the cloth more size than it has room for, here and there, and lets it fall."""
    pin, more = obj.vertex_groups.new(name="Pin"), obj.vertex_groups.new(name="Extra")
    top = extra.max()
    for i in range(len(extra)):
        if pinned[i] > 0:
            pin.add([i], float(pinned[i]), "REPLACE")
        more.add([i], float(extra[i] / top), "REPLACE")
    cloth = obj.modifiers.new("Cloth", "CLOTH")
    c, hits = cloth.settings, cloth.collision_settings
    c.quality, c.mass, c.air_damping = 7, mass, 1.5
    c.tension_stiffness = c.compression_stiffness = 22
    c.shear_stiffness, c.bending_stiffness = 8, stiff
    c.tension_damping = c.compression_damping = c.shear_damping = 8
    c.bending_damping = 0.8
    c.vertex_group_mass, c.pin_stiffness = "Pin", 1.0
    c.vertex_group_shrink, c.shrink_min, c.shrink_max = "Extra", 0.0, -float(top)
    hits.collision_quality, hits.distance_min = 2, 0.003
    hits.use_self_collision, hits.self_distance_min = True, 0.003
    scene = bpy.context.scene
    scene.frame_start, scene.frame_end = 1, frames
    cloth.point_cache.frame_start, cloth.point_cache.frame_end = 1, frames
    start = time.time()
    for frame in range(1, frames + 1):
        scene.frame_set(frame)
        if frame % 8 == 0:
            print(f"HANGING {obj.name} {frame}/{frames}, {time.time() - start:.0f} s", flush=True)
    done = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    co = np.empty(len(obj.data.vertices) * 3)
    done.data.vertices.foreach_get("co", co)
    co = co.reshape(-1, 3)
    before = points_of(obj)
    moved = np.linalg.norm(co - before, axis=1)
    print(f"HUNG {obj.name} points={len(co)} moved {moved.mean() * 1000:.1f} mm, at most {moved.max() * 1000:.0f} mm")
    if not np.isfinite(co).all() or moved.max() > 0.25:
        raise RuntimeError(f"{obj.name} fell off")
    obj.modifiers.remove(cloth)
    obj.vertex_groups.clear()
    put(obj, co)


def make_shirt(form):
    shirt = shell(form, 0.009, "Shirt", "Shirt")
    body = points_of(form)
    arm = np.abs(body[:, 0]) > 0.215
    body = body[arm] * np.stack([np.sign(body[arm][:, 0]), np.ones(arm.sum()), np.ones(arm.sum())], 1)
    stops = np.linspace(0.08, 0.60, 14)
    middles = middle_line(body, arm_place(body), stops)
    co = points_of(shirt)
    side = np.sign(co[:, 0])
    folded = co * np.stack([side, np.ones(len(co)), np.ones(len(co))], 1)
    place = arm_place(folded)
    sleeve = (np.abs(co[:, 0]) > 0.20) & (place > 0.06)
    radius = np.interp(place, (0.06, 0.16, 0.30, 0.47, 0.515, 0.56), (0.0, 0.086, 0.077, 0.062, 0.040, 0.037))
    wide = widen(folded, place, stops, middles, radius)
    blend = smooth((np.abs(co[:, 0]) - 0.20) / 0.05)[:, None] * sleeve[:, None]
    folded += (wide - folded) * blend
    co = folded * np.stack([side, np.ones(len(co)), np.ones(len(co))], 1)
    # A bit of room above the belt.
    low = co[:, 2] - belt_height(co[:, 1])
    torso = np.abs(co[:, 0]) < 0.30
    room = np.where(torso, np.exp(-((low - 0.05) / 0.035) ** 2), 0) * 0.012
    flat = np.stack([co[:, 0], co[:, 1] + 0.03, np.zeros(len(co))], 1)
    co += flat / np.maximum(np.linalg.norm(flat, axis=1), 1e-4)[:, None] * room[:, None]
    put(shirt, co)
    relax(shirt, 3)
    cut(shirt, (0, 0, 1.528), (0, -0.42, 0.91))
    slope = 0.30 * FAT + 0.06
    cut(shirt, (0, 0, 0.958 - 0.035), (0, slope, -1))
    for s in (-1, 1):
        cut(shirt, (s * 0.462, -0.138, 1.063), (s * 0.75, -0.5, -0.43))
    biggest_piece(shirt)
    co = points_of(shirt)
    place = arm_place(co * np.stack([np.sign(co[:, 0]), np.ones(len(co)), np.ones(len(co))], 1))
    torso, low = np.abs(co[:, 0]) < 0.30, co[:, 2] - belt_height(co[:, 1])
    top = (co[:, 2] - 1.528) - (co[:, 1] * 0.42 / 0.91)
    pinned = np.zeros(len(co))
    pinned[(top > -0.022) & torso] = 1
    pinned[torso & (low < 0.012)] = 1
    pinned[(np.abs(co[:, 0]) > 0.3) & (place > 0.522)] = 1
    # A big belly fills the front of his shirt. There is more to spare in the sleeves, at the sides and in the small of the back.
    front = smooth((-co[:, 1] - 0.05) / 0.12) * torso
    extra = np.where(np.abs(co[:, 0]) > 0.25, 0.120, 0.115) * (1 - 0.50 * front)
    extra += 0.05 * np.where(torso, np.exp(-((low - 0.06) / 0.05) ** 2), 0)
    extra *= 0.85 + 0.3 * rng.random(len(co))
    hang(shirt, form, pinned, extra, 1.6, FRAMES)
    pull(shirt)
    relax(shirt, 1, much=0.35)
    return shirt


def pull(shirt):
    """The folds of a shirt that is tight: from button to button over the belly, and out of the armpits."""
    co, n = points_of(shirt), normals_of(shirt)
    x, z = np.abs(co[:, 0]), co[:, 2]
    front = smooth((-co[:, 1] - 0.06) / 0.06) * (x < 0.24)
    belly = smooth((1.24 - z) / 0.06) * smooth((z - 0.96) / 0.05)
    # Held at every button, gaping in between, and fanning out to the sides.
    fan = np.cos(2 * np.pi * (z - 1.40) / 0.088 / (1 + 1.6 * x)) * np.exp(-((x - 0.045) / 0.050) ** 2)
    push = -0.0058 * FAT * fan * belly * front
    for level, wide, deep in ((1.335, 9.0, 0.0078), (1.335, 15.0, 0.0032)):
        dx, dz = 0.215 - x, z - level
        far, a = np.hypot(dx, dz), np.arctan2(dz, dx)
        push += deep * np.sin(a * wide + 14 * far) * np.exp(-((far - 0.060) / 0.042) ** 2) * (x < 0.23) * smooth((np.abs(co[:, 1] + 0.01) - 0.03) / 0.05)
    put(shirt, co + n * push[:, None])


def make_trousers(form):
    # Cut on a form without feet, or they would fit like socks.
    stump = form.copy()
    stump.data = form.data.copy()
    stump.modifiers.clear()
    bpy.context.collection.objects.link(stump)
    co = points_of(stump)
    ankle = np.stack([np.sign(co[:, 0]) * 0.143, np.full(len(co), 0.012)], 1)
    out = co[:, :2] - ankle
    out *= np.minimum(1, 0.042 / np.maximum(np.linalg.norm(out, axis=1), 1e-4))[:, None]
    foot = smooth((0.20 - co[:, 2]) / 0.05)[:, None] * (np.abs(co[:, :1]) < 0.32)
    co[:, :2] += (ankle + out - co[:, :2]) * foot
    put(stump, co)
    trousers = shell(stump, 0.013, "Trousers", "Trousers")
    bpy.data.objects.remove(stump)
    slope = 0.30 * FAT + 0.06
    for s in (-1, 1):
        cut(trousers, (s * 0.30, 0, 0.9), (s, 0, 0))
    cut(trousers, (0, 0, 0.958 + 0.018), (0, -slope, 1))
    biggest_piece(trousers)
    body = points_of(form)
    leg = (body[:, 0] > 0.005) & (body[:, 0] < 0.30) & (body[:, 2] < 0.80)
    stops = np.linspace(0.04, 0.78, 16)
    legs = body[leg]
    middles = middle_line(legs, legs[:, 2], stops)
    middles[stops < 0.17] = (0.143, 0.012, 0)
    middles[:, 2] = stops
    co = points_of(trousers)
    side = np.where(co[:, 0] >= 0, 1.0, -1.0)
    folded = co * np.stack([side, np.ones(len(co)), np.ones(len(co))], 1)
    radius = np.interp(co[:, 2], (0.0, 0.10, 0.30, 0.50, 0.66, 0.77), (0.083, 0.083, 0.087, 0.095, 0.104, 0.0))
    wide = widen(folded, co[:, 2], stops, middles, radius)
    wide[:, 0] = np.maximum(wide[:, 0], np.minimum(folded[:, 0], 0.012))
    folded += (wide - folded) * smooth((0.77 - co[:, 2]) / 0.06)[:, None]
    put(trousers, folded * np.stack([side, np.ones(len(co)), np.ones(len(co))], 1))
    relax(trousers, 4)
    cut(trousers, (0, 0, 0.040), (0, -0.22, -1))
    biggest_piece(trousers)
    co = points_of(trousers)
    pinned = (co[:, 2] - belt_height(co[:, 1]) > -0.035).astype(float)
    # Long enough to break over the boots.
    extra = np.interp(co[:, 2], (0.04, 0.12, 0.30, 0.45, 0.55, 0.70, 0.85, 0.95), (0.012, 0.022, 0.012, 0.034, 0.030, 0.018, 0.034, 0.02))
    extra *= 0.85 + 0.3 * rng.random(len(co))
    hang(trousers, form, pinned, extra, 16.0, FRAMES, 0.5)
    relax(trousers, 1, much=0.35)
    return trousers


def make_boots(form):
    """Black leather, with a sole that sticks out."""
    boots = shell(form, 0.006, "Boots", "Boots")
    cut(boots, (0, 0, 0.23), (0, 0, 1))
    for s in (-1, 1):
        cut(boots, (s * 0.32, 0, 0.1), (s, 0, 0))
    relax(boots, 10)
    co = points_of(boots)
    # Flat underneath, a toe cap, and creases where the foot bends.
    co[:, 2] = np.maximum(co[:, 2], 0.012)
    bend = np.exp(-((co[:, 1] + 0.105) / 0.022) ** 2) * (co[:, 2] > 0.045)
    co[:, 2] -= bend * 0.0022 * (1 + np.sin(co[:, 1] * 900))
    put(boots, co)
    parts = [boots]
    for s in (-1, 1):
        foot = co[(co[:, 0] * s > 0) & (co[:, 2] < 0.05)]
        middle = foot.mean(0)
        angles = np.linspace(0, 2 * np.pi, 56, endpoint=False)
        reach = np.array([max((foot[:, :2] - middle[:2]) @ (math.cos(a), math.sin(a))) for a in angles])
        # From the reach in every direction back to the outline itself.
        outline = []
        for i, a in enumerate(angles):
            turn = (reach[(i + 1) % 56] - reach[i - 1]) / (2 * angles[1])
            outline.append((middle[0] + reach[i] * math.cos(a) - turn * math.sin(a), middle[1] + reach[i] * math.sin(a) + turn * math.cos(a)))
        outline = np.array(outline)
        out = outline - middle[:2]
        out /= np.linalg.norm(out, axis=1)[:, None]
        rings = [(0.0, -0.001), (0.004, 0.0), (0.0045, 0.004), (0.0045, 0.018), (0.0035, 0.021), (-0.004, 0.0215)]
        points = [(*(outline[i] + out[i] * grow), z) for grow, z in rings for i in range(56)]
        faces = [(r * 56 + i, r * 56 + (i + 1) % 56, (r + 1) * 56 + (i + 1) % 56, (r + 1) * 56 + i) for r in range(5) for i in range(56)]
        faces.append(tuple(range(56)))
        parts.append(add("Sole", points, faces, "Gear"))
    return parts


# ---------------------------------------------------------------- things sewn on

class Side:
    """A direction to sew from: the chest from the front, a sleeve from outside. x and z lie on the cloth."""
    def __init__(self, origin, right, up):
        self.origin, self.right = Vector(origin), Vector(right).normalized()
        self.out = self.right.cross(Vector(up)).normalized()
        self.up = self.out.cross(self.right).normalized()

    def at(self, x, z, away=0.0):
        return self.origin + self.right * x + self.up * z + self.out * away


CHEST = Side((0, 0, 0), (1, 0, 0), (0, 0, 1))


def depth(tree, side, xs, zs, soft=2):
    """How far out the cloth is behind each point of a grid. Never less than the folds there."""
    found = np.full(xs.shape, np.nan)
    for i in np.ndindex(xs.shape):
        hit = tree.ray_cast(side.at(xs[i], zs[i], 0.7), -side.out, 1.4)
        if hit[0] is not None:
            found[i] = 0.7 - hit[3]
    if np.isnan(found).any():
        found = np.where(np.isnan(found), np.nanmin(found), found)
    even = np.pad(found, soft, mode="edge")
    even = np.max([np.roll(even, (a, b), (0, 1)) for a in range(-soft, soft + 1) for b in range(-soft, soft + 1)], 0)
    for _ in range(3):
        even = (even + np.roll(even, 1, 0) + np.roll(even, -1, 0) + np.roll(even, 1, 1) + np.roll(even, -1, 1)) / 5
    return np.maximum(even[soft:-soft, soft:-soft], found) if soft else found


def patch(name, tree, side, xs, zs, thick, look, lift=0.0, soft=2, swell=None, far=None):
    """A piece of cloth on the cloth: a grid of places, with a rounded edge."""
    far = (depth(tree, side, xs, zs, soft) if far is None else far) + lift
    n, m = xs.shape
    u, v = np.meshgrid(np.arange(n), np.arange(m), indexing="ij")
    rim = np.minimum(np.minimum(u, n - 1 - u), np.minimum(v, m - 1 - v))
    height = thick * np.where(rim == 0, 0.70, 1.0) + (0 if swell is None else swell)
    points = [side.at(xs[i], zs[i], far[i] + height[i]) for i in np.ndindex(xs.shape)]
    faces = [(i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1) for i in range(n - 1) for j in range(m - 1)]
    loop = [(i, 0) for i in range(n)] + [(n - 1, j) for j in range(1, m)] + [(i, m - 1) for i in range(n - 2, -1, -1)] + [(0, j) for j in range(m - 2, 0, -1)]
    first = len(points)
    points += [side.at(xs[i], zs[i], far[i] - 0.004) for i in loop]
    count = len(loop)
    faces += [(loop[k][0] * m + loop[k][1], loop[(k + 1) % count][0] * m + loop[(k + 1) % count][1], first + (k + 1) % count, first + k) for k in range(count)]
    return add(name, points, faces, look)


def sheet(left, right, top, bottom, nx, nz):
    """A grid between two sides, with a top and a bottom that may run to a point. An extra row close to every edge keeps the edge crisp."""
    def steps(n, size):
        t = np.linspace(0, 1, n)
        close = min(0.25 / n, 0.0022 / max(size, 0.01))
        return np.sort(np.concatenate([t, [close, 1 - close]]))
    u = steps(nx, abs(right - left))
    high = np.array([top(a) for a in u])
    low = np.array([bottom(a) for a in u])
    v = steps(nz, float((high - low).mean()))
    xs = np.repeat((left + (right - left) * u)[:, None], len(v), 1)
    zs = high[:, None] + (low - high)[:, None] * v[None, :]
    return xs, zs


def disc(name, tree, side, x, z, radius, thick, look, lift):
    """A button, with a rim."""
    far = max(depth(tree, side, np.array([[x, x + radius * 0.6]]), np.array([[z, z]]), 0).max(), 0) + lift
    n, points, faces = 18, [], []
    for r, h in ((0.99, -0.002), (1.0, 0.6), (0.92, 1.0), (0.74, 0.96), (0.66, 0.62), (0.0, 0.58)):
        points += [side.at(x + radius * r * math.cos(2 * math.pi * i / n), z + radius * r * math.sin(2 * math.pi * i / n), far + thick * h) for i in range(n)]
    for k in range(5):
        faces += [(k * n + i, k * n + (i + 1) % n, (k + 1) * n + (i + 1) % n, (k + 1) * n + i) for i in range(n)]
    return add(name, points, faces, look)


def sew_front(shirt, tree):
    parts = []
    # The button line, from the collar down to the belt.
    low = float(belt_height(-0.17)) + 0.032
    xs, zs = sheet(-0.017, 0.017, lambda a: 1.487, lambda a: low, 5, 70)
    parts.append(patch("Placket", tree, CHEST, xs, zs, 0.0022, "Shirt"))
    for z in np.arange(1.40, low + 0.03, -0.088):
        parts.append(disc("Button", tree, CHEST, 0, z, 0.0056, 0.0026, "Button", 0.0026))
    for s in (-1, 1):
        middle, half, top = s * 0.092, 0.0600, 1.352
        # A pleated pocket, and a flap that runs to a point over its button.
        xs, zs = sheet(middle - half, middle + half, lambda a: top - 0.006, lambda a: top - 0.138 + 0.010 * smooth((abs(2 * a - 1) - 0.72) / 0.28), 15, 17)
        pleat = 0.0016 * (smooth((0.016 - np.abs(xs - middle)) / 0.003))
        parts.append(patch("Pocket", tree, CHEST, xs, zs, 0.0026, "Shirt", swell=pleat))
        xs, zs = sheet(middle - half - 0.002, middle + half + 0.002, lambda a: top + 0.006, lambda a: top - 0.036 - 0.018 * (1 - abs(2 * a - 1)), 15, 9)
        parts.append(patch("Flap", tree_of(shirt, parts[-1]), CHEST, xs, zs, 0.0026, "Shirt", lift=0.0008, soft=1))
        parts.append(disc("Button", tree_of(parts[-1]), CHEST, middle, top - 0.041, 0.0060, 0.0026, "Button", 0.0002))
    # His name over the right pocket, and a pen in the left one.
    xs, zs = sheet(-0.092 - 0.030, -0.092 + 0.030, lambda a: 1.378, lambda a: 1.365, 9, 4)
    parts.append(patch("NamePlate", tree, CHEST, xs, zs, 0.0022, "Badge", lift=0.0015, soft=3))
    parts += letters("RUIZ" if NAME == "Deputy" else "HALE", tree_of(parts[-1]), CHEST, -0.092, 1.3685, 0.0095, "Button", 0.0005)
    return parts


def letters(text, tree, side, x, z, size, look, lift):
    curve = bpy.data.curves.new("Text", "FONT")
    curve.body, curve.size, curve.align_x, curve.extrude, curve.resolution_u = text, size * 1.38, "CENTER", 0.0, 2
    obj = bpy.data.objects.new("Text", curve)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.update()
    mesh = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(obj)
    flat = [v.co.copy() for v in mesh.vertices]
    faces = [tuple(p.vertices) for p in mesh.polygons]
    xs, zs = np.array([[x + p.x for p in flat]]), np.array([[z + p.y for p in flat]])
    far = depth(tree, side, xs, zs, 0)
    return [add("Letters", [side.at(xs[0, i], zs[0, i], far[0, i] + lift) for i in range(len(flat))], faces, look, False)]


def star(tree, side, x, z, size, look, lift, points_=5):
    """A badge with a raised middle and a ball on every point."""
    far = depth(tree, side, np.array([[x - size * 0.6, x, x + size * 0.6]]), np.array([[z, z, z]]), 0).max() + lift
    n = points_ * 2
    ring = [(size * (1 if i % 2 == 0 else 0.46), math.pi / 2 + i * math.pi / points_) for i in range(n)]
    points = [side.at(x + r * math.cos(a), z + r * math.sin(a), far - 0.004) for r, a in ring] + [side.at(x + r * math.cos(a), z + r * math.sin(a), far) for r, a in ring]
    points.append(side.at(x, z, far + size * 0.16))
    faces = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)] + [(n + i, n + (i + 1) % n, 2 * n) for i in range(n)]
    made = [add("Star", points, faces, look, False)]
    for r, a in ring[::2]:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=size * 0.085, location=side.at(x + r * math.cos(a), z + r * math.sin(a), far + size * 0.02))
        ball = bpy.context.active_object
        ball.data.transform(ball.matrix_world)
        ball.matrix_world = Matrix.Identity(4)
        ball.data.materials.append(material(look))
        for p in ball.data.polygons:
            p.use_smooth = True
        made.append(ball)
    made.append(disc("StarMiddle", tree, side, x, z, size * 0.36, 0.002, look, far - depth(tree, side, np.array([[x, x]]), np.array([[z, z]]), 0).max() + size * 0.09))
    return made


def sew_sleeves(tree):
    parts = []
    for s in (-1, 1):
        # The patch of the department, on the outside of the arm.
        down = Vector((s * ALONG[0], ALONG[1], ALONG[2]))
        out = Vector((s, 0, 0)) - down * down.dot(Vector((s, 0, 0)))
        right = (-down).cross(out)
        on = Side(Vector((s * SHOULDER[0], SHOULDER[1], SHOULDER[2])) + down * 0.115, right, -down)
        if on.out.dot(Vector((s, 0, 0))) < 0:
            on = Side(on.origin, -right, -down)
        shape = lambda grow: sheet(-0.041 - grow, 0.041 + grow, lambda a: 0.050 + grow - 0.006 * abs(2 * a - 1), lambda a: -0.012 - (0.042 + grow) * math.sqrt(max(0, 1 - (abs(2 * a - 1)) ** 2.2)), 15, 15)
        parts.append(patch("PatchEdge", tree, on, *shape(0.0028), 0.0018, "Patch", soft=3))
        parts.append(patch("PatchMiddle", tree_of(parts[-1]), on, *shape(-0.0012), 0.0012, "Tie", soft=0))
        cloth = tree_of(parts[-1])
        parts += letters("SHERIFF", cloth, on, 0, 0.0315, 0.0120, "Patch", 0.0006)
        parts += letters("LARCH COUNTY", cloth, on, 0, 0.0205, 0.0064, "Patch", 0.0006)
        parts += star(cloth, on, 0, -0.016, 0.0215, "Patch", 0.0004)
        # The strap on the shoulder, with its button.
        on = Side((0, 0.022, 1.2), (s * 0.94, 0.0, -0.30), (0, s, 0))
        if on.out.z < 0:
            on = Side((0, 0.022, 1.2), (s * 0.94, 0.0, -0.30), (0, -s, 0))
        reach = lambda x: x / 0.94
        inner, outer = reach(0.098), reach(0.196)
        t = np.sort(np.concatenate([np.linspace(0, 1, 16), [0.02, 0.98]]))
        w = np.sort(np.concatenate([np.linspace(-1, 1, 7), [-0.92, 0.92]]))
        wide = 0.0185 + 0.006 * t
        xs = np.repeat((inner + (outer - inner) * t)[:, None], len(w), 1) - 0.012 * np.abs(w)[None, :] * 0 + 0.010 * (np.abs(w)[None, :]) * (1 - smooth(t / 0.2))[:, None]
        zs = wide[:, None] * w[None, :]
        parts.append(patch("Strap", tree, on, xs, zs, 0.0028, "Shirt", soft=2))
        parts.append(disc("Button", tree, on, inner + 0.016, 0, 0.0058, 0.0026, "Button", 0.0036))
    return parts


def cuffs(shirt):
    """A stiff cuff, where the sleeve ends over the glove."""
    parts = []
    co = points_of(shirt)
    for s in (-1, 1):
        axis = np.array((s * 0.75, -0.5, -0.43))
        axis /= np.linalg.norm(axis)
        end = np.array((s * 0.462, -0.138, 1.063))
        near = co[np.abs((co - end) @ axis) < 0.012]
        near = near[np.abs(near[:, 0]) > 0.38]
        middle = near.mean(0)
        a = np.cross(axis, (0, 0, 1))
        a /= np.linalg.norm(a)
        b = np.cross(axis, a)
        flat = near - middle
        half = np.minimum(np.array((np.percentile(np.abs(flat @ a), 92), np.percentile(np.abs(flat @ b), 92))) + 0.003, 0.046)
        rings = [(-0.062, -0.002), (-0.060, 0.0024), (-0.030, 0.0030), (0.004, 0.0030), (0.0065, 0.0018), (0.006, -0.002), (-0.012, -0.004)]
        n = 40
        points = [middle + axis * along + a * (half[0] + grow) * math.cos(2 * math.pi * i / n) + b * (half[1] + grow) * math.sin(2 * math.pi * i / n) for along, grow in rings for i in range(n)]
        faces = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(len(rings) - 1) for i in range(n)]
        parts.append(add("Cuff", points, faces, "Shirt"))
    return parts


def collar_and_tie(tree, front_tree):
    """A stand around the neck, the fold over it, and a tie with a knot."""
    parts = []
    side, front, back = NECK
    turns = 72
    def ring(a, grow):
        """a is 0 in front and goes to his left. The stand is lower in front."""
        deep = front if math.cos(a) > 0 else back
        y = 0.004 - math.cos(a) * (deep + grow)
        return Vector((math.sin(a) * (side + grow), y, 1.5265 + 0.42 / 0.91 * y))
    span = np.linspace(0.05, 2 * math.pi - 0.05, turns)
    rings = [(0.004, -0.030), (0.0035, 0.018), (0.0060, 0.0225), (0.0085, 0.018), (0.0100, -0.030)]
    points = [ring(a, grow) + Vector((0, 0, up)) for grow, up in rings for a in span]
    faces = [(r * turns + i, r * turns + i + 1, (r + 1) * turns + i + 1, (r + 1) * turns + i) for r in range(len(rings) - 1) for i in range(turns - 1)]
    parts.append(add("Stand", points, faces, "Shirt"))
    # The fold: up from the stand, over, and down onto the shirt. Long points in front.
    rows, cols = 12, 97
    top, under = [], []
    for i in range(cols):
        a = 0.075 + (2 * math.pi - 0.15) * i / (cols - 1)
        near_front = min(a, 2 * math.pi - a)
        point = math.exp(-((near_front - 0.075) / 0.30) ** 2)
        long = 0.040 + 0.036 * point
        left = 1 if a < math.pi else -1
        start = ring(a, 0.0085) + Vector((0, 0, 0.0205))
        out = Vector((math.sin(a), -math.cos(a), 0)).normalized()
        # The points spread away from the middle.
        lean = (out * (0.62 - 0.25 * point) + Vector((left * 0.55 * point, 0, 0)) + Vector((0, 0, -0.85))).normalized()
        for j in range(rows):
            t = j / (rows - 1)
            p = start + out * 0.0065 * math.sin(min(1, t * 5) * math.pi / 2) + lean * long * t + Vector((0, 0, 0.0035 * math.sin(min(1, t * 6) * math.pi)))
            hit, normal, _, far = tree.find_nearest(p)
            clear = 0.0065
            if hit is not None and (p - hit).dot(normal) < clear:
                p = hit + normal * clear
            top.append(p)
    grid = np.array(top).reshape(cols, rows, 3)
    for _ in range(2):
        grid[1:-1, 2:-1] = (grid[1:-1, 2:-1] * 2 + grid[:-2, 2:-1] + grid[2:, 2:-1]) / 4
    du, dv = np.gradient(grid, axis=0), np.gradient(grid, axis=1)
    n = np.cross(du, dv)
    n /= np.maximum(np.linalg.norm(n, axis=2), 1e-9)[..., None]
    if (n[cols // 2, rows // 2] @ np.array((0, 1, 0.3))) < 0:
        n = -n
    points = np.concatenate([(grid + n * 0.0012).reshape(-1, 3), (grid - n * 0.0012).reshape(-1, 3)])
    size = cols * rows
    faces = [(i * rows + j, (i + 1) * rows + j, (i + 1) * rows + j + 1, i * rows + j + 1) for i in range(cols - 1) for j in range(rows - 1)]
    faces += [tuple(size + k for k in reversed(f)) for f in faces]
    edge = [(i, 0) for i in range(cols)] + [(cols - 1, j) for j in range(1, rows)] + [(i, rows - 1) for i in range(cols - 2, -1, -1)] + [(0, j) for j in range(rows - 2, 0, -1)]
    edge = [i * rows + j for i, j in edge]
    faces += [(edge[k], edge[(k + 1) % len(edge)], size + edge[(k + 1) % len(edge)], size + edge[k]) for k in range(len(edge))]
    parts.append(add("Collar", points, faces, "Shirt"))
    # The tie, lying on the button line.
    z = np.concatenate([[1.474, 1.4735], np.linspace(1.468, 1.165, 60), [1.150, 1.136, 1.128]])
    half = np.concatenate([[0.0125, 0.0128], np.interp(np.linspace(1.468, 1.165, 60), (1.165, 1.47), (0.0365, 0.0135)), [0.022, 0.009, 0.001]])
    w = np.array((-1, -0.94, -0.55, 0, 0.55, 0.94, 1))
    xs, zs = half[:, None] * w[None, :], np.repeat(z[:, None], len(w), 1)
    round_ = 0.0022 * (1 - np.abs(w) ** 3)[None, :] * np.ones_like(xs)
    parts.append(patch("Tie", front_tree, CHEST, xs, zs, 0.0024, "Tie", lift=0.0018, swell=round_))
    tie = tree_of(parts[-1])
    t = np.linspace(0, 1, 11)
    w = np.linspace(-1, 1, 11)
    half = 0.0205 - 0.0085 * t
    xs, zs = half[:, None] * w[None, :], np.repeat((1.5000 - 0.038 * t)[:, None], 11, 1)
    # It leans back with his neck, where there is no shirt left to lie on.
    chest = depth(tie, CHEST, np.zeros((1, 2)), np.full((1, 2), 1.462), 0).max()
    parts.append(patch("Knot", tie, CHEST, xs, zs, 0.0015, "Tie", far=chest + 0.0080 - 0.40 * np.maximum(0, zs - 1.462), swell=0.0075 * np.sqrt(np.clip(1 - w[None, :] ** 2, 0, 1)) * (0.75 + 0.25 * np.sin(np.pi * t))[:, None]))
    xs, zs = sheet(-0.024, 0.024, lambda a: 1.302, lambda a: 1.2965, 9, 3)
    parts.append(patch("TieClip", tie, CHEST, xs, zs, 0.0022, "Badge", lift=0.0006, soft=2))
    return parts


# ---------------------------------------------------------------- the belt

def block(size, where, look, bevel=0.004, taper=None, segments=3):
    """A box with soft edges. where turns and places it."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
        if taper and v.co.z < 0:
            v.co.x *= taper
            v.co.y *= taper
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=segments, affect="EDGES", profile=0.5)
    bm.transform(where)
    mesh = bpy.data.meshes.new("Block")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material(look))
    for p in mesh.polygons:
        p.use_smooth = True
    obj = bpy.data.objects.new("Gear", mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def make_belt(trousers):
    parts, tree = [], tree_of(trousers)
    slope = 0.30 * FAT + 0.06
    up = Vector((0, -slope, 1)).normalized()
    middle, n = Vector((0, -0.02, 0.958 - 0.02 * slope)), 120
    ahead = up.cross(Vector((1, 0, 0))).normalized()  # Towards his back.
    around = []
    for i in range(n):
        a = 2 * math.pi * i / n
        way = Vector((math.sin(a), 0, 0)) - ahead * math.cos(a)
        best = 0
        for h in (-0.022, 0, 0.022):
            hit = tree.ray_cast(middle + up * h + way * 0.6, -way, 0.6)
            best = max(best, 0.6 - hit[3]) if hit[0] is not None else best
        around.append(best)
    around = np.array(around)
    if around.min() < 0.05:
        raise RuntimeError("The belt has nothing to hold on to")
    around = np.max([np.roll(around, k) for k in range(-2, 3)], 0)
    for _ in range(6):
        around = (around + np.roll(around, 1) + np.roll(around, -1)) / 3
    around = around + 0.003

    def on(a, out=0.0, high=0.0):
        r = np.interp(a % (2 * math.pi), np.linspace(0, 2 * math.pi, n + 1), np.append(around, around[0])) + out
        return middle + (Vector((math.sin(a), 0, 0)) - ahead * math.cos(a)) * r + up * high

    def frame(a, out, high=0.0):
        right = (on(a + 0.05) - on(a - 0.05)).normalized()
        outwards = right.cross(up).normalized()
        if outwards.dot(on(a) - middle) < 0:
            outwards = -outwards
        turn = Matrix((right, outwards, up)).transposed().to_4x4()
        return Matrix.Translation(on(a, out, high)) @ turn

    def strap(low, high, thick, look, name, inside=0.0):
        profile = [(inside, low), (inside + thick * 0.7, low), (inside + thick, low + thick * 0.5), (inside + thick, high - thick * 0.5), (inside + thick * 0.7, high), (inside, high)]
        points = [on(2 * math.pi * i / n, out, h) for out, h in profile for i in range(n)]
        faces = [(r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i) for r in range(len(profile) - 1) for i in range(n)]
        parts.append(add(name, points, faces, look))
    # The waistband with its loops, and the duty belt over it.
    strap(-0.026, 0.024, 0.0025, "Trousers", "Waistband", -0.002)
    strap(-0.028, 0.028, 0.0055, "Leather", "DutyBelt", 0.001)
    strap(0.0225, 0.0245, 0.0062, "Gear", "Seam", 0.001)
    strap(-0.0245, -0.0225, 0.0062, "Gear", "Seam", 0.001)
    parts.append(block((0.062, 0.006, 0.064), frame(0, 0.010), "Badge", 0.0025))
    parts.append(block((0.044, 0.004, 0.044), frame(0, 0.0125), "Leather", 0.0015))
    parts.append(block((0.006, 0.004, 0.050), frame(0.0, 0.0140), "Badge", 0.0015))
    for a in (0.42, 0.95, -0.42, -0.80, 2.55, -2.55):
        parts.append(block((0.017, 0.006, 0.057), frame(a, 0.0085, -0.002), "Leather", 0.002))
        parts.append(block((0.007, 0.003, 0.007), frame(a, 0.0125, 0.017), "Badge", 0.0014))
    # His right hip: the holster. It hangs from the belt, with the grip sticking out behind.
    hip = frame(-1.72, 0.030)
    parts.append(block((0.062, 0.040, 0.165), hip @ Matrix.Translation((0, 0.0, -0.062)) @ Matrix.Rotation(0.06, 4, "Y"), "Leather", 0.011, 0.72, 4))
    parts.append(block((0.070, 0.044, 0.020), hip @ Matrix.Translation((0, 0.0, 0.010)), "Leather", 0.006))
    parts.append(block((0.034, 0.027, 0.092), hip @ Matrix.Translation((0.024, 0.0, 0.052)) @ Matrix.Rotation(0.32, 4, "Y"), "Gear", 0.007))
    parts.append(block((0.075, 0.021, 0.026), hip @ Matrix.Translation((-0.002, 0.0, 0.030)), "Gear", 0.004))
    parts.append(block((0.018, 0.050, 0.030), hip @ Matrix.Translation((-0.016, 0.0, 0.032)), "Leather", 0.004))
    # Two magazines in front of it, the handcuffs behind, and on the left the radio and a flashlight ring with keys.
    for a in (-0.98, -1.11):
        parts.append(block((0.034, 0.024, 0.088), frame(a, 0.018, -0.016), "Leather", 0.006))
        parts.append(block((0.036, 0.027, 0.034), frame(a, 0.0185, 0.012), "Leather", 0.006))
        parts.append(block((0.008, 0.004, 0.008), frame(a, 0.0335, 0.004), "Badge", 0.0018))
    parts.append(block((0.082, 0.026, 0.080), frame(-2.75, 0.018, -0.004), "Leather", 0.016, None, 4))
    parts.append(block((0.010, 0.004, 0.010), frame(-2.75, 0.0325, -0.022), "Badge", 0.002))
    left = frame(1.80, 0.026)
    parts.append(block((0.058, 0.034, 0.128), left @ Matrix.Translation((0, 0, 0.010)), "Gear", 0.006))
    parts.append(block((0.062, 0.038, 0.060), left @ Matrix.Translation((0, 0, -0.032)), "Leather", 0.006))
    parts.append(block((0.040, 0.004, 0.030), left @ Matrix.Translation((0, 0.0175, 0.040)), "Button", 0.0015))
    parts.append(block((0.011, 0.011, 0.105), left @ Matrix.Translation((0.017, 0, 0.125)), "Gear", 0.005))
    parts.append(block((0.015, 0.015, 0.014), left @ Matrix.Translation((-0.012, 0, 0.080)), "Gear", 0.004))
    keys = frame(1.22, 0.012, -0.006)
    parts.append(block((0.020, 0.008, 0.066), keys, "Leather", 0.003))
    bpy.ops.mesh.primitive_torus_add(major_radius=0.014, minor_radius=0.0013, major_segments=24, minor_segments=6)
    ring = bpy.context.active_object
    ring.data.transform(keys @ Matrix.Translation((0, 0.006, -0.044)) @ Matrix.Rotation(math.pi / 2, 4, "X"))
    ring.data.materials.append(material("Badge"))
    parts.append(ring)
    for k, turn in enumerate((-0.25, 0.05, 0.3)):
        parts.append(block((0.0085, 0.0018, 0.042), keys @ Matrix.Translation((0, 0.004 + 0.0025 * k, -0.056)) @ Matrix.Rotation(turn, 4, "Y") @ Matrix.Translation((0, 0, -0.021)), "Badge", 0.0007, None, 1))
    return parts


# ---------------------------------------------------------------- finishing

def lay(obj):
    """The threads of the cloth: one unit of the picture is 10 cm. Every face is laid out the way its surroundings face, so nothing is
    stretched, and always with the threads going around him to the right and up, because light would fall wrongly on a face that is mirrored."""
    mesh = obj.data
    while mesh.uv_layers:
        mesh.uv_layers.remove(mesh.uv_layers[0])
    weave = mesh.uv_layers.new(name="Weave")
    folds = mesh.uv_layers.new(name="Folds")
    co = points_of(obj)
    count = len(mesh.loops)
    corner = np.empty(count, int)
    mesh.loops.foreach_get("vertex_index", corner)
    out = np.empty((count, 2))
    # Which way the cloth faces here on the whole, without the small folds.
    n = normals_of(obj)
    edges = np.empty(len(mesh.edges) * 2, int)
    mesh.edges.foreach_get("vertices", edges)
    a, b = edges.reshape(-1, 2).T
    for _ in range(12 if len(co) > 5000 else 0):
        total = n.copy()
        np.add.at(total, a, n[b])
        np.add.at(total, b, n[a])
        n = total / np.maximum(np.linalg.norm(total, axis=1), 1e-9)[:, None]
    for p in mesh.polygons:
        here, way = co[list(p.vertices)], n[list(p.vertices)].mean(0)
        x, y, z = here.T
        side, front, top = np.abs(way) * (1, 1, 0.8)
        if side > max(front, top):
            flat = (y, z) if way[0] > 0 else (-y, z)
        elif front > top:
            flat = (x, z) if way[1] < 0 else (-x, z)
        else:
            flat = (x, y) if way[2] > 0 else (x, -y)
        out[p.loop_start:p.loop_start + p.loop_total] = np.stack(flat, 1) * 10
    weave.data.foreach_set("uv", out.ravel())
    return folds, corner


def shade(objects, form):
    """How deep in a fold every point is. Goes with the model as a second set of UVs, and darkens the cloth there."""
    everything = tree_of(*objects)
    ways = []
    for i in range(20):
        h, a = (i + 0.5) / 20, i * 2.39996
        ways.append(Vector((math.sqrt(1 - h * h) * math.cos(a), math.sqrt(1 - h * h) * math.sin(a), h)))
    for obj in objects:
        folds, corner = lay(obj)
        open_ = np.ones(len(obj.data.vertices))
        if obj.data.materials[0].name in ("Shirt", "Trousers", "Tie"):
            for k, v in enumerate(obj.data.vertices):
                turn = v.normal.to_track_quat("Z", "Y").to_matrix()
                seen = 0.0
                for w in ways:
                    hit = everything.ray_cast(v.co + v.normal * 0.0012, turn @ w, 0.045)
                    seen += 1.0 if hit[0] is None else min(1.0, hit[3] / 0.045) ** 0.7
                open_[k] = seen / len(ways)
        # Even in the deepest fold it is never pitch black.
        edges = np.empty(len(obj.data.edges) * 2, int)
        obj.data.edges.foreach_get("vertices", edges)
        a, b = edges.reshape(-1, 2).T
        for _ in range(2):
            total, count = open_.copy(), np.ones(len(open_))
            np.add.at(total, a, open_[b])
            np.add.at(total, b, open_[a])
            np.add.at(count, a, 1)
            np.add.at(count, b, 1)
            open_ = total / count
        open_ = 0.45 + 0.55 * open_
        out = np.stack([open_[corner], np.zeros(len(corner))], 1)
        folds.data.foreach_set("uv", out.ravel())


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    form = load_form()
    form.modifiers.new("Hits", "COLLISION")
    form.collision.thickness_outer, form.collision.cloth_friction = 0.003, 4
    shirt = make_shirt(form)
    trousers = make_trousers(form)
    tree = tree_of(shirt)
    front = sew_front(shirt, tree)
    pieces = [shirt, trousers] + make_boots(form) + front + star(tree, CHEST, 0.094, 1.395, 0.031, "Badge", 0.0025) + sew_sleeves(tree) + cuffs(shirt) + collar_and_tie(tree, tree_of(shirt, *front))
    gear = make_belt(trousers)
    form.hide_set(True)
    shade(pieces + gear, form)
    for name, objects in (("Uniform", pieces), ("Gear", gear)):
        bpy.ops.object.select_all(action="DESELECT")
        for obj in objects:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = objects[0]
        bpy.ops.object.join()
        joined = bpy.context.view_layer.objects.active
        joined.name = joined.data.name = f"{name}_{NAME}"
        bpy.ops.object.select_all(action="DESELECT")
        joined.select_set(True)
        os.makedirs(OUT, exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, f"{name}_{NAME}.glb"), export_format="GLB", use_selection=True, export_yup=True, export_tangents=False)
        print(f"SEWN {name}_{NAME} points={len(joined.data.vertices)} faces={len(joined.data.polygons)} looks={[m.name for m in joined.data.materials]}")
    bpy.data.objects.remove(form)
    if "--" in sys.argv and os.environ.get("KEEP"):
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.environ["KEEP"], f"Uniform_{NAME}.blend"))
    print("SEW_OK")


main()
