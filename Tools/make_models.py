"""Prepares every model for the game. Run with Blender:

    blender --background --factory-startup --python Tools/make_models.py -- <models> <previews> <textures>

Reads the Poly Haven downloads, models the missing pieces, and writes one .glb per model to Art/Models
plus their sizes to Tools/models.json. Each model stands on the floor, centred, facing -Y in Blender.
To make only a few, name them in the SHO_ONLY environment variable: SHO_ONLY=Door,Mattress.
"""
import json
import math
import os
import sys
import time

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

DOWNLOADS, PREVIEWS, TEXTURES = (os.path.abspath(p) for p in sys.argv[sys.argv.index("--") + 1:][:3])
TOOLS = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(TOOLS, "..", "Art", "Models")

SKIP = {"standing_picture_frame_01", "modern_ceiling_lamp_01",  # Didn't suit the house.
        "painted_wooden_cabinet_02"}  # Taller than the ceiling.
KEEP_ORIGIN = {"BoxTape", "BoxTapeAgain", "GlassShards", "PoliceCar", "PoliceDoorLeft", "PoliceDoorRight", "PoliceWheel"}  # Placed exactly, so they stay where they were made.
KEEP_LEFT_HALF = {"rubber_boots"}  # Comes as two pairs side by side.
IN_FOREST = {"fir_sapling", "fir_sapling_medium", "fern_02", "grass_medium_02", "dead_tree_trunk_02", "tree_stump_01", "dry_branches_medium_01", "rock_moss_set_01"}  # See make_forest.py.
PARTS = {"pull_chain_light_socket", "lightbulb_01"}  # Go into BareBulb.


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def material(name, colour, roughness=0.6, metallic=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    shader = m.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*colour, 1)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Metallic"].default_value = metallic
    m.diffuse_color = (*colour, 1)
    return m


def picture(name, pixels, colour):
    image = bpy.data.images.new(name, pixels.shape[1], pixels.shape[0])
    image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    image.pixels.foreach_set(np.dstack([pixels, np.ones(pixels.shape[:2])]).astype(np.float32).ravel())
    image.pack()
    return image


def scanned(name, scan, colour, across, wear=0.6, roughness=(0.4, 0.8), bump=1.0, metallic=0.0):
    """A real surface, repainted. It keeps the scan's bumps and wear but takes our colour.

    Across is how many metres the scan covers. Colour is linear, or None to keep the scan's own.
    """
    m = bpy.data.materials.get(name)
    if m:
        return m

    def load(kind):
        image = bpy.data.images.load(os.path.join(TEXTURES, f"{scan}_{kind}.jpg"))
        image.colorspace_settings.name = "Non-Color"
        image.scale(1024, 1024)
        data = np.empty(1024 * 1024 * 4, np.float32)
        image.pixels.foreach_get(data)
        bpy.data.images.remove(image)
        return data.reshape(1024, 1024, 4)[..., :3]

    diffuse, normal, rough = load("diff"), load("nor_gl"), load("arm")[..., 1]
    if colour:
        light = diffuse.mean(axis=2, keepdims=True) ** 2.2
        shade = 1 + (light / light.mean() - 1) * wear
        diffuse = np.clip(np.array(colour) * np.clip(shade, 0.15, 1.8), 0, 1) ** (1 / 2.2)
    low, high = np.percentile(rough, (2, 98))
    rough = roughness[0] + np.clip((rough - low) / max(high - low, 1e-3), 0, 1) * (roughness[1] - roughness[0])
    normal = (normal - 0.5) * (bump, bump, 1) + 0.5

    m = material(name, colour or (0.5, 0.5, 0.5))
    m["across"] = across
    nodes, links = m.node_tree.nodes, m.node_tree.links
    shader = nodes.get("Principled BSDF")

    def show(image):
        node = nodes.new("ShaderNodeTexImage")
        node.image = image
        return node.outputs["Color"]
    links.new(show(picture(name + "_diff", diffuse, True)), shader.inputs["Base Color"])
    split = nodes.new("ShaderNodeSeparateColor")
    links.new(show(picture(name + "_rough", np.dstack([np.ones_like(rough), rough, np.full_like(rough, metallic)]), False)), split.inputs["Color"])
    links.new(split.outputs["Green"], shader.inputs["Roughness"])
    links.new(split.outputs["Blue"], shader.inputs["Metallic"])
    bumps = nodes.new("ShaderNodeNormalMap")
    links.new(show(picture(name + "_nor", normal, False)), bumps.inputs["Color"])
    links.new(bumps.outputs["Normal"], shader.inputs["Normal"])
    return m


def painted(name, colour, wear=0.28):
    return scanned(name, "wood_cabinet_worn_long", colour, 0.9, wear, (0.38, 0.72), 0.8)


def enamel(name, colour, roughness=(0.12, 0.34)):
    return scanned(name, "beige_wall_001", colour, 1.6, 1.6, roughness, 0.12)


def lay_flat(obj):
    """Lays each scan over the model at its real size, from whichever side a face looks towards."""
    mesh = obj.data
    if not mesh.uv_layers:
        mesh.uv_layers.new(name="UVMap")
    layer = mesh.uv_layers.active.data
    for face in mesh.polygons:
        m = mesh.materials[face.material_index]
        if "across" not in m or m.get("own_uv"):
            continue
        n = [abs(v) for v in face.normal]
        u, v = ((1, 2), (0, 2), (0, 1))[n.index(max(n))]
        for i in face.loop_indices:
            co = mesh.vertices[mesh.loops[i].vertex_index].co
            layer[i].uv = (co[u] / m["across"], co[v] / m["across"])


def check_for_flicker(name, obj):
    """Two faces in exactly the same place flicker as you move. Checks the flat panels, where it shows."""
    planes = {}
    for face in obj.data.polygons:
        n = face.normal
        axis = max(range(3), key=lambda i: abs(n[i]))
        # Letters are cut into slivers that share a plane without overlapping.
        if abs(n[axis]) < 0.999999 or face.area < 5e-4 or "letters" in obj.data.materials[face.material_index]:
            continue
        points = [obj.data.vertices[i].co for i in face.vertices]
        a, b = [i for i in range(3) if i != axis]
        planes.setdefault((axis, n[axis] > 0, round(points[0][axis], 4)), []).append(
            (min(p[a] for p in points), max(p[a] for p in points), min(p[b] for p in points), max(p[b] for p in points)))
    for key, faces in planes.items():
        for i, f in enumerate(faces):
            for g in faces[i + 1:]:
                if min(f[1], g[1]) - max(f[0], g[0]) > 0.002 and min(f[3], g[3]) - max(f[2], g[2]) > 0.002:
                    raise RuntimeError(f"{name} has two faces in the same place: {key} {f} {g}")


def finish(obj, mat, bevel=0.0, segments=3):
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    bpy.context.view_layer.objects.active = obj
    if bevel:
        mod = obj.modifiers.new("Bevel", "BEVEL")
        mod.width, mod.segments, mod.limit_method = bevel, segments, "ANGLE"
    for p in obj.data.polygons:
        p.use_smooth = True
    mod = obj.modifiers.new("Normals", "WEIGHTED_NORMAL")
    mod.keep_sharp = True
    return obj


def box(mat, x, y, z, bevel=0.006):
    """Ranges on each axis, in metres."""
    size = [b - a for a, b in (x, y, z)]
    centre = [(a + b) / 2 for a, b in (x, y, z)]
    bpy.ops.mesh.primitive_cube_add(size=1, location=centre)
    obj = bpy.context.object
    obj.data.transform(Matrix.Diagonal((*size, 1)))
    return finish(obj, mat, min(bevel, min(size) * 0.45))


def moved(obj, matrix):
    """Blender only works out where a new object is when asked."""
    bpy.context.view_layer.update()
    obj.matrix_world = matrix @ obj.matrix_world
    return obj


def tube(mat, centre, radius, length, axis="z", taper=1.0, bevel=0.004, squash=1.0):
    bpy.ops.mesh.primitive_cone_add(vertices=40, radius1=radius, radius2=radius * taper, depth=length, location=centre)
    obj = bpy.context.object
    obj.data.transform(Matrix.Diagonal((squash, 1, 1, 1)))
    if axis != "z":
        obj.rotation_euler = (0, math.pi / 2, 0) if axis == "x" else (math.pi / 2, 0, 0)
    return finish(obj, mat, bevel)


def basin(mat, x, y, z, wall, depth, bevel=0.03):
    """A block with a hollow in its top."""
    obj = box(mat, x, y, z, 0)
    obj.modifiers.clear()
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    top = max(bm.faces, key=lambda f: f.calc_center_median().z)
    bmesh.ops.inset_region(bm, faces=[top], thickness=wall)
    hollow = bmesh.ops.extrude_discrete_faces(bm, faces=[top])["faces"][0]
    for v in hollow.verts:
        v.co.z -= depth
        middle = hollow.calc_center_median()
        v.co.x += (middle.x - v.co.x) * 0.12
        v.co.y += (middle.y - v.co.y) * 0.12
    bm.to_mesh(obj.data)
    bm.free()
    return finish(obj, mat, bevel, 4)


def fridge():
    cream, seal, chrome = enamel("Enamel", (0.56, 0.51, 0.37)), material("Seal", (0.03, 0.03, 0.03), 0.8), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    paper, red = material("Paper", (0.8, 0.77, 0.66), 0.9), material("Magnet", (0.5, 0.05, 0.04), 0.4)
    box(cream, (-0.35, 0.35), (-0.27, 0.33), (0.06, 1.70), 0.025)
    box(seal, (-0.34, 0.34), (-0.285, -0.26), (0.08, 1.68))
    box(cream, (-0.35, 0.35), (-0.35, -0.285), (0.08, 1.16), 0.022)
    box(cream, (-0.35, 0.35), (-0.35, -0.285), (1.175, 1.69), 0.022)
    box(seal, (-0.33, 0.33), (-0.25, 0.3), (0, 0.06))
    for lo, hi in ((0.78, 1.10), (1.23, 1.45)):
        box(chrome, (-0.31, -0.285), (-0.40, -0.375), (lo, hi), 0.008)
        for z in (lo + 0.02, hi - 0.02):
            box(chrome, (-0.308, -0.287), (-0.38, -0.345), (z - 0.012, z + 0.012), 0.003)
    # Two notes.
    box(paper, (-0.02, 0.17), (-0.3525, -0.35), (1.32, 1.58), 0)
    box(paper, (0.10, 0.24), (-0.3545, -0.3525), (1.27, 1.42), 0)
    tube(red, (0.075, -0.357, 1.56), 0.013, 0.01, "y")
    tube(red, (0.17, -0.359, 1.405), 0.013, 0.01, "y")


def washer():
    white, dark, chrome = enamel("WhiteEnamel", (0.60, 0.60, 0.55), (0.2, 0.45)), material("Panel", (0.09, 0.09, 0.1), 0.5), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    box(white, (-0.31, 0.31), (-0.31, 0.31), (0.03, 0.90), 0.015)
    box(white, (-0.24, 0.24), (-0.27, 0.13), (0.90, 0.915), 0.006)
    box(white, (-0.31, 0.31), (0.19, 0.31), (0.90, 1.06), 0.02)
    box(dark, (-0.28, 0.28), (0.183, 0.195), (0.935, 1.035), 0.004)
    for x in (-0.19, -0.06, 0.18):
        tube(chrome, (x, 0.172, 0.985), 0.028, 0.03, "y")
    for x in (-0.26, 0.26):
        for y in (-0.26, 0.26):
            tube(dark, (x, y, 0.015), 0.025, 0.03)


def toilet():
    china, seat = enamel("China", (0.62, 0.60, 0.53)), enamel("Seat", (0.58, 0.55, 0.46), (0.25, 0.45))
    tube(china, (0, -0.02, 0.10), 0.13, 0.20, taper=0.8, squash=0.85, bevel=0.01)
    tube(china, (0, -0.09, 0.29), 0.13, 0.20, taper=1.62, squash=0.82, bevel=0.015)
    tube(seat, (0, -0.10, 0.405), 0.222, 0.03, squash=0.84, bevel=0.012)
    tube(seat, (0, -0.10, 0.432), 0.216, 0.02, squash=0.84, bevel=0.01)
    box(china, (-0.10, 0.10), (0.05, 0.22), (0.18, 0.40), 0.03)
    box(china, (-0.21, 0.21), (0.13, 0.32), (0.40, 0.76), 0.025)
    box(china, (-0.22, 0.22), (0.12, 0.33), (0.76, 0.79), 0.012)
    box(material("Chrome", (0.6, 0.6, 0.6), 0.25, 1), (-0.17, -0.10), (0.105, 0.13), (0.68, 0.70), 0.006)


def bath():
    china, chrome = enamel("China", (0.62, 0.60, 0.53)), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    basin(china, (-0.8, 0.8), (-0.37, 0.37), (0, 0.55), 0.07, 0.40, 0.035)
    tube(chrome, (0.77, 0, 0.62), 0.016, 0.14)
    tube(chrome, (0.71, 0, 0.685), 0.014, 0.14, "x")
    for y in (-0.09, 0.09):
        tube(chrome, (0.77, y, 0.585), 0.024, 0.07)


def sink():
    china, chrome = enamel("China", (0.62, 0.60, 0.53)), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    tube(china, (0, 0.05, 0.34), 0.11, 0.68, taper=0.75, bevel=0.01)
    basin(china, (-0.27, 0.27), (-0.22, 0.22), (0.68, 0.85), 0.045, 0.12, 0.03)
    tube(chrome, (0, 0.185, 0.89), 0.014, 0.10)
    tube(chrome, (0, 0.13, 0.935), 0.011, 0.12, "y")


def counter():
    wood, top, steel = painted("PaintedWood", (0.22, 0.26, 0.20), 0.55), enamel("Laminate", (0.33, 0.29, 0.22), (0.25, 0.5)), material("Steel", (0.45, 0.45, 0.45), 0.35, 1)
    brass = material("Brass", (0.55, 0.38, 0.14), 0.35, 1)
    box(wood, (-0.85, 0.85), (-0.24, 0.30), (0, 0.10))
    box(wood, (-0.85, 0.85), (-0.28, 0.30), (0.10, 0.86), 0.004)
    for i in range(4):
        x = -0.84 + i * 0.42
        box(wood, (x + 0.01, x + 0.41), (-0.298, -0.28), (0.13, 0.64), 0.006)
        box(wood, (x + 0.01, x + 0.41), (-0.298, -0.28), (0.66, 0.84), 0.006)
        tube(brass, (x + (0.36 if i % 2 == 0 else 0.06), -0.31, 0.56), 0.014, 0.025, "y")
        tube(brass, (x + 0.21, -0.31, 0.75), 0.014, 0.025, "y")
    box(top, (-0.86, 0.86), (-0.315, 0.30), (0.86, 0.90), 0.008)
    box(top, (-0.86, 0.86), (0.28, 0.30), (0.90, 1.0), 0.005)
    basin(steel, (-0.30, 0.30), (-0.22, 0.20), (0.76, 0.906), 0.02, 0.13, 0.012)
    tube(steel, (0, 0.24, 0.99), 0.013, 0.18)
    tube(steel, (0, 0.15, 1.08), 0.011, 0.20, "y")


def cloth(name, width, depth, at, steps, material_, stiff=1.0, turn=0.0, pressure=0.0, thick=0.008, folds=None):
    """Drops a piece of cloth onto everything marked solid and keeps where it lands."""
    bpy.ops.mesh.primitive_grid_add(x_subdivisions=int(width / 0.018), y_subdivisions=int(depth / 0.018), size=1, location=(0, 0, 0))
    obj = bpy.context.object
    obj.name = name
    obj.data.transform(Matrix.Diagonal((width, depth, 1, 1)))
    if folds:
        for v in obj.data.vertices:
            v.co.z += folds(v.co.x, v.co.y)
    obj.data.transform(Matrix.Translation(at) @ Matrix.Rotation(turn, 4, "Z"))
    mod = obj.modifiers.new("Cloth", "CLOTH")
    s = mod.settings
    s.quality, s.mass, s.air_damping = 6, 0.35, 1.5
    s.tension_stiffness = s.compression_stiffness = 18
    s.shear_stiffness, s.bending_stiffness = 6, 0.6 * stiff
    mod.collision_settings.distance_min = 0.006
    mod.collision_settings.use_self_collision = True
    mod.collision_settings.self_distance_min = 0.005
    mod.point_cache.frame_end = steps
    for frame in range(1, steps + 1):
        bpy.context.scene.frame_set(frame)
    settled = bpy.data.meshes.new_from_object(obj.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    obj.modifiers.clear()
    obj.data = settled
    finish(obj, material_)
    solid = obj.modifiers.new("Thick", "SOLIDIFY")
    solid.thickness, solid.offset = thick, 1
    return obj


def make_solid(obj):
    obj.modifiers.new("Solid", "COLLISION")
    obj.collision.thickness_outer = 0.004
    obj.collision.cloth_friction = 12
    return obj


def soft_block(mat, x, y, z, bulge, seed):
    """A stuffed thing, such as a mattress or pillow: rounded, and never quite even."""
    from mathutils import noise
    bpy.ops.mesh.primitive_cube_add(size=1)
    obj = bpy.context.object
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=26, use_grid_fill=True)
    size, centre = [b - a for a, b in (x, y, z)], [(a + b) / 2 for a, b in (x, y, z)]
    for v in bm.verts:
        u = v.co * 2  # -1 to 1 on each axis.
        # Thinner towards the edges, with pinched corners.
        edge = (1 - abs(u.x) ** 4) * (1 - abs(u.y) ** 4)
        height = bulge + (1 - bulge) * edge ** 0.45
        corner = 1 - 0.045 * (abs(u.x) * abs(u.y)) ** 3
        p = Vector((u.x * corner * size[0] / 2, u.y * corner * size[1] / 2, u.z * height * size[2] / 2))
        wobble = noise.noise(Vector((p.x * 5 + seed, p.y * 5, p.z * 5))) * 0.010 + noise.noise(Vector((p.x * 17, p.y * 17 + seed, p.z * 17))) * 0.004
        v.co = p + Vector((0, 0, wobble * (1 if u.z > 0 else 0))) + Vector(centre)
    bm.to_mesh(obj.data)
    bm.free()
    return finish(obj, mat)


def mattress():
    """Ellen's bed for one night. The blanket and sheet really were dropped onto it."""
    ticking = scanned("Ticking", "rough_linen", (0.40, 0.37, 0.30), 0.27, 0.9, (0.8, 0.95))
    linen = scanned("Linen", "rough_linen", (0.50, 0.48, 0.42), 0.27, 0.6, (0.8, 0.95))
    wool = scanned("Wool", "wool_boucle", None, 0.62, 0, (0.85, 1.0))
    bed = make_solid(soft_block(ticking, (-0.47, 0.47), (-0.96, 0.96), (0, 0.19), 0.88, 3))
    make_solid(soft_block(linen, (-0.34, 0.30), (0.50, 0.92), (0.165, 0.30), 0.30, 11))
    floor = make_solid(box(ticking, (-2, 2), (-2, 2), (-0.1, 0), 0))
    wall = make_solid(box(ticking, (-0.60, -0.49), (-2, 2), (-0.1, 1), 0))
    cloth("Blanket", 1.35, 1.62, (0.20, -0.30, 0.33), 70, wool, 1.6, 0.05, thick=0.007,
          folds=lambda x, y: 0.05 * math.sin(x * 9 + y * 4) * max(0, y + 0.35))
    for helper in (floor, wall):
        bpy.data.objects.remove(helper)
    bed.name = "Mattress"


def curtains(width):
    """A pair on a rod, half drawn."""
    def make():
        linen, brass = scanned("CurtainLinen", "rough_linen", (0.30, 0.25, 0.17), 0.27, 0.8, (0.8, 0.95)), material("OldBrass", (0.25, 0.17, 0.07), 0.45, 1)
        half, height = width / 2 + 0.12, 1.30
        tube(brass, (0, 0, height + 0.012), 0.009, half * 2 + 0.10, "x")
        for side in (-1, 1):
            bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, radius=0.02, location=(side * (half + 0.055), 0, height + 0.012))
            finish(bpy.context.object, brass)
            covers, across, down = 0.36 + (0.06 if side > 0 else 0), 120, 34
            mesh, bm = bpy.data.meshes.new("Curtain"), bmesh.new()
            uv = bm.loops.layers.uv.new("UVMap")
            grid = []
            for j in range(down + 1):
                t = j / down
                row = []
                for i in range(across + 1):
                    s = i / across
                    # Tight pleats at the top that loosen and wander on the way down.
                    wave = math.sin(s * 2 * math.pi * 8 + 0.7 * math.sin(t * 2 + s * 5) * t + side)
                    deep = 0.016 + 0.020 * t + 0.010 * math.sin(s * 11 + side * 2) * t
                    x = half - s * covers * (1 + 0.07 * t) - 0.012 * t * math.sin(s * 9)
                    row.append(bm.verts.new((side * x, wave * deep, height * (1 - t) + 0.004 * math.sin(s * 30) * (t == 1))))
                grid.append(row)
            for j in range(down):
                for i in range(across):
                    face = bm.faces.new((grid[j][i], grid[j + 1][i], grid[j + 1][i + 1], grid[j][i + 1]))
                    for loop, (a, b) in zip(face.loops, ((i, j), (i, j + 1), (i + 1, j + 1), (i + 1, j))):
                        # The cloth is twice as wide as the space it hangs in.
                        loop[uv].uv = (a / across * covers * 2 / 0.27, -b / down * height / 0.27)
            bm.to_mesh(mesh)
            bm.free()
            obj = bpy.data.objects.new("Curtain", mesh)
            bpy.context.scene.collection.objects.link(obj)
            finish(obj, linen)
            obj.modifiers.new("Thick", "SOLIDIFY").thickness = 0.003
        linen["own_uv"] = True
    return make


def rug():
    """A folded-over rag rug. It covers the hatch."""
    weave = scanned("RugWeave", "wool_boucle", (0.13, 0.05, 0.04), 0.5, 1.0, (0.9, 1.0))
    border = scanned("RugBorder", "wool_boucle", (0.20, 0.16, 0.10), 0.5, 1.0, (0.9, 1.0))
    box(border, (-0.35, 0.35), (-0.32, 0.32), (0, 0.010), 0.003)
    box(weave, (-0.30, 0.30), (-0.27, 0.27), (0.004, 0.013), 0.003)
    # Two stripes at one end only, so you can tell when somebody has turned it round.
    for y in (-0.215, -0.155):
        box(border, (-0.302, 0.302), (y - 0.018, y + 0.018), (0.006, 0.0145), 0.002)


def bare_bulb():
    """A bulb in a pull-chain socket. The flat top goes against the ceiling."""
    for name, turn, lift in (("pull_chain_light_socket", 0, 0), ("lightbulb_01", math.pi, -0.062)):
        before = set(bpy.data.objects)
        bpy.ops.import_scene.gltf(filepath=os.path.join(DOWNLOADS, name, name + ".gltf"))
        for o in set(bpy.data.objects) - before:
            if o.type == "MESH":
                o.matrix_world = Matrix.Translation((0, 0, lift)) @ Matrix.Rotation(turn, 4, "X") @ o.matrix_world


def batteries():
    """Two fat D cells."""
    wrap, cap, tip = material("BatteryWrap", (0.02, 0.02, 0.022), 0.35), material("BatteryCopper", (0.45, 0.20, 0.06), 0.32, 0.6), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    for x, y, angle in ((-0.021, 0, 0.0), (0.021, 0.006, 0.12)):
        parts = [tube(wrap, (0, -0.010, 0.017), 0.0168, 0.040, "y", bevel=0.001), tube(cap, (0, 0.020, 0.017), 0.0169, 0.020, "y", bevel=0.001),
                 tube(tip, (0, 0.0318, 0.017), 0.0052, 0.004, "y", bevel=0.001), tube(tip, (0, -0.0305, 0.017), 0.0150, 0.002, "y", bevel=0.0005)]
        for part in parts:
            part.matrix_world = Matrix.Translation((x, y, 0)) @ Matrix.Rotation(angle, 4, "Z") @ part.matrix_world


def light_switch():
    ivory = enamel("Ivory", (0.50, 0.44, 0.30), (0.3, 0.55))
    box(ivory, (-0.037, 0.037), (-0.008, 0), (0, 0.12), 0.003)
    box(ivory, (-0.006, 0.006), (-0.020, -0.006), (0.052, 0.075), 0.002)


def door():
    paint, brass = painted("DoorPaint", (0.40, 0.36, 0.27), 0.80), material("OldBrass", (0.25, 0.17, 0.07), 0.45, 1)
    # Each piece stops inside its neighbour. Where two ended on the same line, the edge flickered.
    box(paint, (-0.40, 0.40), (-0.012, 0.012), (0.05, 1.98), 0)
    for x in ((-0.45, -0.33), (0.33, 0.45)):
        box(paint, x, (-0.022, 0.022), (0, 2.04), 0.003)
    for z in ((0.004, 0.22), (0.86, 1.02), (1.90, 2.036)):
        box(paint, (-0.34, 0.34), (-0.0215, 0.0215), z, 0.003)
    box(paint, (-0.055, 0.055), (-0.0205, 0.0205), (0.21, 1.91), 0.003)
    for x in ((-0.29, -0.095), (0.095, 0.29)):
        for z in ((0.26, 0.82), (1.06, 1.86)):
            box(paint, x, (-0.018, 0.018), z, 0.006)
    for side in (-1, 1):
        tube(brass, (0.385, side * 0.024, 0.96), 0.028, 0.008, "y")
        tube(brass, (0.385, side * 0.042, 0.96), 0.010, 0.03, "y")
        tube(brass, (0.385, side * 0.066, 0.96), 0.027, 0.03, "y", bevel=0.011)


def hat():
    felt, band = material("Felt", (0.012, 0.011, 0.010), 1.0), material("Band", (0.03, 0.02, 0.015), 0.8)
    tube(felt, (0, 0, 0.012), 0.175, 0.018, squash=0.88, bevel=0.007)
    tube(felt, (0, 0, 0.075), 0.108, 0.125, taper=0.86, squash=0.84, bevel=0.022)
    tube(band, (0, 0, 0.034), 0.1115, 0.028, taper=0.985, squash=0.84, bevel=0.002)


def coat():
    """The skirt of a long coat, from the waist to below the knee, with folds and an open front."""
    cloth = material("Felt", (0.012, 0.011, 0.010), 1.0)
    cloth["across"] = 0.6
    mesh = bpy.data.meshes.new("Coat")
    bm = bmesh.new()
    around, up, rows = 48, 10, []
    for j in range(up + 1):
        t = j / up
        row = []
        for i in range(around):
            a = 2 * math.pi * (i + 0.5) / around
            fold = 1 + 0.022 * t * math.sin(a * 5 + 0.6) + 0.018 * t * math.sin(a * 3 + 1)
            row.append(bm.verts.new((math.sin(a) * (0.172 + 0.062 * t) * fold, math.cos(a) * -(0.130 + 0.085 * t) * fold, 0.78 * (1 - t))))
        rows.append(row)
    for j in range(up):
        for i in range(around):
            # The front edges part towards the hem.
            if i == around - 1 and j > 2:
                continue
            k = (i + 1) % around
            bm.faces.new((rows[j][i], rows[j + 1][i], rows[j + 1][k], rows[j][k]))
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("Coat", mesh)
    bpy.context.scene.collection.objects.link(obj)
    thick = obj.modifiers.new("Thick", "SOLIDIFY")
    thick.thickness = 0.012
    finish(obj, cloth)


def raindrop():
    box(material("Water", (0.6, 0.7, 0.8), 0.2), (-0.0013, 0.0013), (-0.0013, 0.0013), (0, 0.46), 0)


def snowflake():
    # Thousands of these fall at once, so it is as simple as a round thing can be.
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1, radius=0.008, location=(0, 0, 0.008))
    finish(bpy.context.object, material("Snow", (0.9, 0.9, 0.9), 1.0))


def mesh_of(mat, corners, faces, solid=0.0, smooth=0, bevel=0.0):
    """A shape from its corners. Solid gives it thickness, inwards."""
    mesh = bpy.data.meshes.new("Shape")
    mesh.from_pydata(corners, [], faces)
    obj = bpy.data.objects.new("Shape", mesh)
    bpy.context.scene.collection.objects.link(obj)
    if smooth:
        mod = obj.modifiers.new("Round", "SUBSURF")
        mod.levels = mod.render_levels = smooth
    if solid:
        mod = obj.modifiers.new("Thick", "SOLIDIFY")
        mod.thickness, mod.offset = solid, -1
    return finish(obj, mat, bevel)


def writing(mat, text, size, place, turn, thick=0.0008):
    mat["letters"] = True
    bpy.ops.object.text_add(location=place, rotation=turn)
    obj = bpy.context.object
    obj.data.body, obj.data.size, obj.data.extrude = text, size, thick
    obj.data.align_x, obj.data.align_y = "CENTER", "CENTER"
    obj.data.resolution_u = 3
    bpy.ops.object.convert(target="MESH")
    return finish(bpy.context.object, mat)


FRONT_WHEELS, REAR_WHEELS, TRACK = -1.52, 1.42, 0.80


def police_car():
    """A big old American saloon, front towards -Y. The game adds the lamps that glow, and the wheels."""
    paint = material("CarPaint", (0.62, 0.62, 0.60), 0.16)
    dark, black = material("CarTrim", (0.02, 0.02, 0.022), 0.5), material("CarBlack", (0.004, 0.004, 0.005), 0.85)
    glass, chrome = material("CarGlass", (0.008, 0.010, 0.012), 0.05), material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    gold, red, clear = material("CarGold", (0.42, 0.24, 0.05), 0.3), material("TailLight", (0.22, 0.006, 0.006), 0.15), material("HeadLight", (0.55, 0.55, 0.52), 0.08)
    # Cross-sections from the front bumper to the back: position, half width, and the height of the bonnet or boot.
    stations = ((-2.62, 0.74, 0.66), (-2.56, 0.86, 0.72), (-2.30, 0.94, 0.78), (-1.52, 0.975, 0.84), (-0.90, 0.985, 0.90), (0.0, 0.99, 0.93),
                (1.00, 0.99, 0.95), (1.70, 0.975, 0.96), (2.40, 0.95, 0.95), (2.68, 0.90, 0.90), (2.74, 0.80, 0.80))
    corners, faces = [], []
    for y, w, top in stations:
        low = 0.30 if abs(y) > 2.5 else 0.22
        for side in (-1, 1):
            profile = ((0.80, low), (0.985, low + 0.10), (1.0, 0.52), (0.985, top - 0.16), (0.955, top - 0.03), (0.82, top), (0.0, top + 0.035))
            corners += [(side * w * x, y, z) for x, z in profile]
    n = 7
    for s in range(len(stations) - 1):
        for side in (0, 1):
            a, b = s * 2 * n + side * n, (s + 1) * 2 * n + side * n
            for i in range(n - 1):
                quad = (a + i, a + i + 1, b + i + 1, b + i)
                faces.append(quad if side else quad[::-1])
    for s, flip in ((0, True), (len(stations) - 1, False)):
        left, right = s * 2 * n, s * 2 * n + n
        for i in range(n - 1):
            quad = (left + i, left + i + 1, right + i + 1, right + i)
            faces.append(quad if flip else quad[::-1])
    body = mesh_of(paint, corners, faces, smooth=2)
    body.modifiers.remove(body.modifiers["Normals"])
    for y in (FRONT_WHEELS, REAR_WHEELS):
        bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.385, depth=2.4, location=(0, y, 0.33), rotation=(0, math.pi / 2, 0))
        hole = bpy.context.object
        hole.hide_render = True
        cut = body.modifiers.new("Arch", "BOOLEAN")
        cut.object, cut.operation, cut.solver = hole, "DIFFERENCE", "EXACT"
    bpy.context.view_layer.objects.active = body
    bpy.ops.object.select_all(action="DESELECT")
    body.select_set(True)
    bpy.ops.object.convert(target="MESH")
    for o in [o for o in bpy.context.scene.objects if o.type == "MESH" and o.hide_render]:
        bpy.data.objects.remove(o)
    for p in body.data.polygons:
        p.use_smooth = True
    edges = body.modifiers.new("Normals", "WEIGHTED_NORMAL")
    edges.keep_sharp = True
    # What shows inside the wheel arches and underneath.
    box(black, (-0.80, 0.80), (-2.45, 2.55), (0.26, 0.62), 0)

    # The cabin: windows between painted pillars, and a roof.
    base, roof = ((0.80, -0.92, 0.90), (0.79, 1.78, 0.945)), ((0.585, -0.16, 1.425), (0.575, 1.02, 1.43))

    def along(line, t, side):
        (x0, y0, z0), (x1, y1, z1) = line
        bow = 0.035 * math.sin(math.pi * t)
        return side * (x0 + (x1 - x0) * t + bow), y0 + (y1 - y0) * t, z0 + (z1 - z0) * t + bow * 0.4
    parts = ((0, 0.055, paint), (0.055, 0.45, glass), (0.45, 0.50, paint), (0.50, 0.80, glass), (0.80, 1.0, paint))
    for side in (-1, 1):
        for a, b, mat in parts:
            steps, c, f = 5, [], []
            for i in range(steps + 1):
                t = a + (b - a) * i / steps
                lift = 0.0 if mat is paint else -0.006
                for h in (0, 0.33, 0.67, 1.0):
                    p, q = along(base, t, side), along(roof, t, side)
                    out = 0.030 * math.sin(math.pi * h) + lift
                    c.append((p[0] + (q[0] - p[0]) * h + side * out, p[1] + (q[1] - p[1]) * h, p[2] + (q[2] - p[2]) * h))
            for i in range(steps):
                for k in range(3):
                    quad = (i * 4 + k, (i + 1) * 4 + k, (i + 1) * 4 + k + 1, i * 4 + k + 1)
                    f.append(quad if side > 0 else quad[::-1])
            mesh_of(mat, c, f)
    for t, bulge, flip in ((0.0, -0.13, False), (1.0, 0.10, True)):
        c, f, across, up = [], [], 12, 5
        for j in range(up + 1):
            h = j / up
            for i in range(across + 1):
                u = i / across * 2 - 1
                p, q = along(base, t, 1), along(roof, t, 1)
                x = (p[0] + (q[0] - p[0]) * h) * u
                c.append((x, p[1] + (q[1] - p[1]) * h + bulge * (1 - u * u) * (1 - 0.5 * h), p[2] + (q[2] - p[2]) * h + 0.02 * math.sin(math.pi * h)))
        for j in range(up):
            for i in range(across):
                quad = (j * (across + 1) + i, j * (across + 1) + i + 1, (j + 1) * (across + 1) + i + 1, (j + 1) * (across + 1) + i)
                f.append(quad[::-1] if flip else quad)
        mesh_of(glass, c, f)
    c, f, across, up = [], [], 12, 10
    for j in range(up + 1):
        for i in range(across + 1):
            u, t = i / across * 2 - 1, j / up
            p = along(roof, t, 1)
            bulge = (-0.065 if t < 0.5 else 0.05) * (1 - u * u) * abs(1 - 2 * t) ** 3
            c.append((p[0] * u, p[1] + bulge, p[2] + 0.045 * (1 - u * u) * math.sin(math.pi * (0.15 + 0.7 * t))))
    for j in range(up):
        for i in range(across):
            f.append((j * (across + 1) + i, j * (across + 1) + i + 1, (j + 1) * (across + 1) + i + 1, (j + 1) * (across + 1) + i))
    mesh_of(paint, c, f)
    box(black, (-0.62, 0.62), (-0.70, 1.55), (0.90, 1.02), 0)

    # Bumpers, a push bar, grille, lamps and plates.
    box(dark, (-0.88, 0.88), (-2.72, -2.50), (0.33, 0.50), 0.05)
    box(dark, (-0.88, 0.88), (2.60, 2.82), (0.38, 0.55), 0.05)
    box(black, (-0.36, 0.36), (-2.655, -2.55), (0.54, 0.69), 0.01)
    for z in (0.565, 0.60, 0.635, 0.67):
        box(chrome, (-0.35, 0.35), (-2.668, -2.65), (z - 0.004, z + 0.004), 0)
    for side in (-1, 1):
        xs = sorted((side * 0.42, side * 0.80))
        box(chrome, (xs[0] - 0.01, xs[1] + 0.01), (-2.63, -2.40), (0.535, 0.705), 0.02)
        box(clear, xs, (-2.65, -2.45), (0.55, 0.69), 0.03)
        ys = sorted((side * 0.52, side * 0.86))
        box(red, ys, (2.60, 2.755), (0.62, 0.80), 0.03)
        tube(black, (side * 0.30, -2.79, 0.52), 0.026, 0.52, bevel=0)
        box(black, sorted((side * 0.27, side * 0.33)), (-2.80, -2.60), (0.36, 0.42), 0.005)
        # Mirrors, and the spotlight by the windscreen.
        box(paint, sorted((side * 0.92, side * 1.09)), (-0.70, -0.60), (0.94, 1.06), 0.03)
        box(dark, sorted((side * 0.985, side * 1.003)), (-1.09, 1.00), (0.50, 0.545), 0.004)
        # Two doors on each side: the gaps round them, and their handles.
        for y in (-0.86, 0.30, 0.98):
            box(black, sorted((side * 0.97, side * (0.996 if y > -0.5 else 0.990))), (y - 0.005, y + 0.005), (0.36, 0.84), 0)
        for y in (0.14, 0.86):
            box(dark, sorted((side * 0.962, side * 1.005)), (y - 0.09, y + 0.05), (0.755, 0.785), 0.006)
        turn = (math.pi / 2, 0, side * math.pi / 2)
        writing(material("CarLetters", (0.012, 0.011, 0.010), 0.4), "SHERIFF", 0.225, (side * 0.9935, -0.28, 0.655), turn, 0.004)
        box(gold, sorted((side * 0.966, side * 0.9945)), (-1.09, 1.00), (0.575, 0.590), 0)
    tube(chrome, (-0.93, -0.80, 1.06), 0.065, 0.10, "y")
    tube(black, (0, -2.80, 0.66), 0.024, 0.62, "x", bevel=0)
    tube(black, (0, -2.80, 0.46), 0.024, 0.62, "x", bevel=0)
    box(material("Plate", (0.5, 0.5, 0.46), 0.4), (-0.15, 0.15), (2.745, 2.765), (0.66, 0.80), 0.004)
    # The light bar. Its lamps start dark. LIGHTBAR in the game's code uses the same places.
    box(black, (-0.60, 0.60), (0.22, 0.50), (1.475, 1.505), 0.008)
    for x0, x1, colour in ((-0.60, -0.16, (0.20, 0.004, 0.004)), (0.16, 0.60, (0.004, 0.012, 0.22))):
        box(material("Lens" + ("Red" if x0 < 0 else "Blue"), colour, 0.12), (x0, x1), (0.225, 0.495), (1.50, 1.595), 0.025)
    box(clear, (-0.15, 0.15), (0.23, 0.49), (1.50, 1.58), 0.02)
    tube(black, (0.35, 1.45, 1.35), 0.004, 0.9, bevel=0)


def police_door(side):
    """A front door of the car, hung on its front edge, for when the deputies get out."""
    paint, black, glass = material("CarPaint", (0.62, 0.62, 0.60), 0.16), material("CarBlack", (0.004, 0.004, 0.005), 0.85), material("CarGlass", (0.008, 0.010, 0.012), 0.05)
    hinge_x, hinge_y, length = side * 0.985, -0.855, 1.15
    rows = ((0.955, 0.34), (0.985, 0.42), (0.990, 0.52), (0.985, 0.72), (0.965, 0.84), (0.93, 0.91))
    corners, faces = [], []
    for y in (0.0, length / 2, length):
        # Leaning a hair, so the slivers along its edge don't share a plane.
        corners += [(side * x - hinge_x, y + 0.0006 * i * i, z) for i, (x, z) in enumerate(rows)]
    for a in (0, 6):
        for i in range(5):
            quad = (a + i, a + 6 + i, a + 7 + i, a + 1 + i)
            faces.append(quad if side > 0 else quad[::-1])
    mesh_of(paint, corners, faces, solid=0.05, smooth=1)
    # The window leans in towards the roof.
    pane = [(side * x - hinge_x, y - hinge_y, z) for x, y, z in ((0.80, -0.66, 0.92), (0.82, 0.24, 0.93), (0.625, 0.24, 1.40), (0.60, -0.13, 1.40))]
    mesh_of(glass, pane, [(0, 1, 2, 3) if side > 0 else (3, 2, 1, 0)], solid=0.012)
    box(black, sorted((side * 0.80 - hinge_x, side * 0.95 - hinge_x)), (0.03, length - 0.03), (0.86, 0.92), 0.01)
    box(black, sorted((side * 0.90 - hinge_x, side * 0.925 - hinge_x)), (0.05, length - 0.05), (0.40, 0.86), 0.01)
    writing(material("CarLetters", (0.012, 0.011, 0.010), 0.4), "SHERIFF", 0.225, (side * 0.9945 - hinge_x, -0.28 - hinge_y, 0.655), (math.pi / 2, 0, side * math.pi / 2), 0.004)


def police_wheel():
    """Centred on its axle, because that is what it turns around."""
    rubber, steel = material("Tyre", (0.012, 0.012, 0.012), 0.85), material("Steel", (0.28, 0.28, 0.29), 0.35, 1)
    bpy.ops.mesh.primitive_torus_add(major_radius=0.262, minor_radius=0.078, major_segments=48, minor_segments=16, location=(0, 0, 0), rotation=(0, math.pi / 2, 0))
    tyre = bpy.context.object
    tyre.data.transform(Matrix.Diagonal((1, 1, 1.45, 1)))
    finish(tyre, rubber)
    tube(steel, (0, 0, 0), 0.205, 0.15, "x", bevel=0.02)
    for side in (-1, 1):
        tube(material("Chrome", (0.6, 0.6, 0.6), 0.25, 1), (side * 0.08, 0, 0), 0.085, 0.03, "x", bevel=0.012)
    for i in range(8):
        a = math.pi / 4 * i
        tube(material("CarBlack", (0.004, 0.004, 0.005), 0.85), (0.0, math.cos(a) * 0.15, math.sin(a) * 0.15), 0.022, 0.156, "x", bevel=0)


def deputy_hat():
    felt, cord = material("HatFelt", (0.085, 0.052, 0.026), 0.95), material("HatCord", (0.45, 0.28, 0.06), 0.5)
    tube(felt, (0, 0, 0.008), 0.195, 0.008, squash=0.90, bevel=0.003)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=24, radius=1, location=(0, 0, 0))
    crown = bpy.context.object
    for v in crown.data.vertices:
        x, y, z = v.co
        z = max(z, 0)
        # Four dents, meeting in a point.
        a = math.atan2(y, x)
        dent = 0.55 * max(0, z - 0.30) * (0.5 - 0.5 * math.cos(4 * a)) ** 1.5
        r = 1 - dent - 0.16 * z ** 3
        v.co = (x * r * 0.088, y * r * 0.105, 0.010 + 0.118 * z ** 0.75)
    finish(crown, felt)
    tube(cord, (0, 0, 0.022), 0.1075, 0.010, squash=0.84, bevel=0.004)


def key():
    brass, card = material("KeyBrass", (0.42, 0.27, 0.08), 0.3, 1), material("Card", (0.45, 0.34, 0.20), 0.9)
    bpy.ops.mesh.primitive_torus_add(major_radius=0.013, minor_radius=0.0035, location=(0, 0.034, 0.004))
    finish(bpy.context.object, brass)
    box(brass, (-0.003, 0.003), (-0.036, 0.022), (0.001, 0.007), 0.001)
    for y in (-0.034, -0.024):
        box(brass, (0.002, 0.014), (y, y + 0.006), (0.0015, 0.0065), 0.001)
    box(card, (-0.018, 0.018), (0.050, 0.105), (0.002, 0.004), 0.0005)


def key_hook():
    wood, brass = painted("HookWood", (0.10, 0.055, 0.028)), material("OldBrass", (0.25, 0.17, 0.07), 0.45, 1)
    box(wood, (-0.12, 0.12), (-0.012, 0.0), (0, 0.075), 0.004)
    for x in (-0.07, 0.0, 0.07):
        tube(brass, (x, -0.024, 0.034), 0.0035, 0.03, "y", bevel=0)
        tube(brass, (x, -0.038, 0.042), 0.0035, 0.02, bevel=0)


def thermostat():
    plate, brass, face = enamel("Ivory", (0.50, 0.44, 0.30), (0.3, 0.55)), material("OldBrass", (0.25, 0.17, 0.07), 0.45, 1), material("Dial", (0.06, 0.055, 0.05), 0.3)
    tube(plate, (0, -0.004, 0.06), 0.060, 0.008, "y")
    tube(brass, (0, -0.018, 0.06), 0.047, 0.024, "y", bevel=0.006)
    tube(face, (0, -0.031, 0.06), 0.033, 0.004, "y", bevel=0.001)
    # Turned up, and the little lamp says the heating is on.
    needle = box(material("Needle", (0.6, 0.12, 0.02), 0.5), (-0.001, 0.001), (-0.0345, -0.0325), (0.002, 0.028), 0)
    moved(needle, Matrix.Translation((0, 0, 0.06)) @ Matrix.Rotation(-2.0, 4, "Y"))
    lamp = material("HeatLamp", (1.0, 0.16, 0.02), 0.4)
    lamp.node_tree.nodes["Principled BSDF"].inputs["Emission Color"].default_value = (1.0, 0.10, 0.01, 1)
    lamp.node_tree.nodes["Principled BSDF"].inputs["Emission Strength"].default_value = 3.0
    tube(lamp, (0, -0.0345, 0.040), 0.0042, 0.004, "y", bevel=0.001)


def open_hatch():
    """The way under the house, with its lid thrown back."""
    boards, black = painted("HatchBoards", (0.16, 0.10, 0.06), 0.4), material("Nothing", (0.0, 0.0, 0.0), 1.0)
    box(black, (-0.33, 0.33), (-0.33, 0.33), (0.001, 0.007), 0)
    for a, b in (((-0.36, -0.33), (-0.36, 0.36)), ((0.33, 0.36), (-0.36, 0.36)), ((-0.33, 0.33), (-0.36, -0.33)), ((-0.33, 0.33), (0.33, 0.36))):
        box(boards, a, b, (0, 0.022), 0.003)
    for i in range(5):
        box(boards, (-0.325 + i * 0.131, -0.199 + i * 0.131), (0.375, 0.397), (0.01, 0.67), 0.003)
    for z in (0.14, 0.52):
        box(boards, (-0.29, 0.29), (0.397, 0.42), (z, z + 0.07), 0.003)


def strip_of_tape(turn, across, seed):
    """Packing tape pressed onto the scanned box: a copy of the faces under it, just above them."""
    def make():
        bpy.ops.import_scene.gltf(filepath=os.path.join(DOWNLOADS, "cardboard_box_01", "cardboard_box_01.gltf"))
        obj, size, _ = join_and_place("cardboard_box_01")
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        side = Matrix.Rotation(turn, 3, "Z") @ Vector((1, 0, 0))
        for sign in (-1, 1):
            place = side * sign * 0.026
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=place, plane_no=side * sign, clear_outer=True)
        # Over the top and a hand's width down both ends.
        bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], plane_co=(0, 0, size[2] - 0.115), plane_no=(0, 0, -1), clear_outer=True)
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=0.0004)
        bm.normal_update()
        for v in bm.verts:
            v.co += v.normal * (0.0022 + across)
        bm.to_mesh(obj.data)
        bm.free()
        # The corners that tell join_and_place where the box stands.
        finish(obj, material("PackTape", (0.30, 0.155, 0.055), 0.17))
    return make


def bowl():
    """The one she eats from, and one like it."""
    china, soup = enamel("Bowl", (0.50, 0.47, 0.40)), material("SoupRing", (0.30, 0.055, 0.012), 0.25)
    around, corners, faces = 40, [], []
    for r, z in ((0.034, 0), (0.037, 0.006), (0.060, 0.026), (0.075, 0.058), (0.0755, 0.0605), (0.072, 0.059), (0.057, 0.029), (0.030, 0.011), (0.001, 0.010)):
        corners += [(math.cos(2 * math.pi * i / around) * r, math.sin(2 * math.pi * i / around) * r, z) for i in range(around)]
    for j in range(8):
        faces += [(j * around + i, j * around + (i + 1) % around, (j + 1) * around + (i + 1) % around, (j + 1) * around + i) for i in range(around)]
    mesh_of(china, corners, faces)
    tube(soup, (0.004, 0.002, 0.0135), 0.034, 0.003, bevel=0.001)
    spoon = material("Chrome", (0.6, 0.6, 0.6), 0.25, 1)
    handle = tube(spoon, (0, 0, 0), 0.0032, 0.15, "x", bevel=0.001)
    moved(handle, Matrix.Translation((0.045, 0.012, 0.050)) @ Matrix.Rotation(-0.42, 4, "Y"))


def pot():
    steel, black, soup = material("Steel", (0.45, 0.45, 0.45), 0.3, 1), material("Handle", (0.01, 0.01, 0.01), 0.5), material("TomatoSoup", (0.42, 0.065, 0.012), 0.12)
    around, corners, faces = 48, [], []
    for r, z in ((0.090, 0), (0.095, 0.006), (0.096, 0.105), (0.099, 0.108), (0.094, 0.107), (0.092, 0.010), (0.001, 0.008)):
        corners += [(math.cos(2 * math.pi * i / around) * r, math.sin(2 * math.pi * i / around) * r, z) for i in range(around)]
    for j in range(6):
        faces += [(j * around + i, j * around + (i + 1) % around, (j + 1) * around + (i + 1) % around, (j + 1) * around + i) for i in range(around)]
    mesh_of(steel, corners, faces)
    tube(soup, (0, 0, 0.058), 0.0928, 0.004, bevel=0)
    tube(black, (0.175, 0, 0.088), 0.010, 0.165, "x", bevel=0.004)
    ladle = tube(steel, (0, 0, 0), 0.004, 0.23, "x", bevel=0.001)
    moved(ladle, Matrix.Translation((-0.045, 0.02, 0.118)) @ Matrix.Rotation(0.72, 4, "Y"))


GLASS_WIDE, GLASS_HIGH = 1.30, 1.10  # The kitchen window in house_layout.py.


def shard(corners, thick, lift=None, back=0.0):
    """A flat piece of glass from its outline, in the plane of X and Z, or lying down if it gets a place."""
    n = len(corners)
    if lift is None:
        points = [(x, back + side * thick / 2, z) for side in (-1, 1) for x, z in corners]
    else:
        points = [tuple(lift @ Vector((x, y, side * thick / 2))) for side in (-1, 1) for x, y in corners]
    faces = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(i, i + n, (i + 1) % n + n, (i + 1) % n) for i in range(n)]
    return points, faces


def many(mat, shapes):
    corners, faces = [], []
    for points, sides in shapes:
        faces += [tuple(i + len(corners) for i in side) for side in sides]
        corners += points
    mesh = bpy.data.meshes.new("Shards")
    mesh.from_pydata(corners, [], faces)
    obj = bpy.data.objects.new("Shards", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def broken_pane():
    """What is left in the frame: teeth of glass all round, and the ends of the bars."""
    import random
    rng = random.Random(247)
    glass, wood = material("ShardGlass", (0.42, 0.50, 0.50), 0.06), painted("SashPaint", (0.30, 0.27, 0.21), 0.5)
    w, h, shapes = GLASS_WIDE / 2, GLASS_HIGH, []

    def teeth(length, back, place):
        at = 0.0
        while at < length - 0.01:
            wide = min(rng.uniform(0.05, 0.19), length - at)
            deep = rng.uniform(0.02, 0.10) + (rng.random() < 0.22) * rng.uniform(0.05, 0.16)
            tip = at + wide * rng.uniform(0.15, 0.85)
            middle = at + wide * rng.uniform(0.35, 0.65)
            shapes.append(shard([place(at, 0), place(at + wide, 0), place(max(tip, middle), deep * 0.55), place(tip, deep)], 0.003, back=back))
            at += wide
    # Each side a little behind the last, or the corners would flicker.
    teeth(2 * w, 0.0, lambda a, d: (-w + a, d))
    teeth(2 * w, 0.0007, lambda a, d: (w - a, h - d))
    teeth(h, 0.0014, lambda a, d: (-w + d, h - a))
    teeth(h, 0.0021, lambda a, d: (w - d, a))
    many(glass, shapes)
    # Snapped sticks where the bars were.
    for x, z, dx, dz in ((0, 0.002, 0, 0.13), (0, h - 0.002, 0, -0.21), (0.002 - w, h / 2, 0.17, 0), (w - 0.002, h / 2, -0.10, 0)):
        a, b = 0.018, 0.020
        if dz:
            tip = [(x - 0.006, -0.004, z + dz * 1.28), (x + 0.010, 0.006, z + dz * 1.05)]
            points = [(x - a, -b, z), (x + a, -b, z), (x + a, b, z), (x - a, b, z), (x - a, -b, z + dz * 0.9), (x + a, -b, z + dz), (x + a, b, z + dz * 0.84), (x - a, b, z + dz)] + tip
        else:
            tip = [(x + dx * 1.28, -0.004, z - 0.006), (x + dx * 1.05, 0.006, z + 0.010)]
            points = [(x, -b, z - a), (x, -b, z + a), (x, b, z + a), (x, b, z - a), (x + dx * 0.9, -b, z - a), (x + dx, -b, z + a), (x + dx * 0.84, b, z + a), (x + dx, b, z - a)] + tip
        bm = bmesh.new()
        for p in points:
            bm.verts.new(p)
        inside = bmesh.ops.convex_hull(bm, input=bm.verts[:])["geom_interior"]
        bmesh.ops.delete(bm, geom=[v for v in inside if isinstance(v, bmesh.types.BMVert)], context="VERTS")
        bmesh.ops.dissolve_limit(bm, angle_limit=0.01, verts=bm.verts[:], edges=bm.edges[:])
        mesh = bpy.data.meshes.new("Stick")
        bm.to_mesh(mesh)
        bm.free()
        stick = bpy.data.objects.new("Stick", mesh)
        bpy.context.scene.collection.objects.link(stick)
        stick.data.materials.append(wood)


def glass_shards():
    """All of the window, lying on the back porch. It faces away from the house."""
    import random
    rng = random.Random(911)
    glass, wood = material("ShardGlass", (0.42, 0.50, 0.50), 0.06), painted("SashPaint", (0.30, 0.27, 0.21), 0.5)
    shapes = []
    for i in range(330):
        far = rng.betavariate(1.7, 2.6) * 1.75
        x, y = rng.gauss(0, 0.30 + 0.24 * far), far
        if abs(x) > 1.15:
            continue
        size = rng.uniform(0.006, 0.022) if i % 3 else rng.uniform(0.03, 0.115)
        sides = rng.choice((3, 3, 4, 5))
        turns = sorted(rng.uniform(0, 2 * math.pi) for _ in range(sides))
        if max(b - a for a, b in zip(turns, turns[1:] + [turns[0] + 2 * math.pi])) > 3.0:
            turns = [2 * math.pi * k / sides + rng.uniform(-0.3, 0.3) for k in range(sides)]
        outline = [(math.cos(t) * size * rng.uniform(0.6, 1.25), math.sin(t) * size * rng.uniform(0.6, 1.25)) for t in turns]
        tilt = rng.gauss(0, 0.05) if size > 0.03 else rng.gauss(0, 0.16)
        lift = Matrix.Translation((x, -y, 0.004 + abs(math.sin(tilt)) * size + rng.uniform(0, 0.004))) @ Matrix.Rotation(tilt, 4, rng.choice("XY"))
        shapes.append(shard(outline, 0.003, lift))
    many(glass, shapes)
    for x, y, turn, long in ((-0.32, -0.62, 0.5, 0.52), (0.30, -0.95, -1.0, 0.44), (0.05, -1.30, 1.9, 0.36), (-0.62, -1.02, 2.7, 0.30)):
        stick = box(wood, (-long / 2, long / 2), (-0.018, 0.018), (0, 0.034), 0.003)
        moved(stick, Matrix.Translation((x, y, 0.004)) @ Matrix.Rotation(turn, 4, "Z"))


MADE = {"BoxTape": strip_of_tape(0, 0, 1), "BoxTapeAgain": strip_of_tape(math.pi / 2 - 0.09, 0.0008, 2), "Bowl": bowl, "Pot": pot, "BrokenPane": broken_pane, "GlassShards": glass_shards,
        "PoliceCar": police_car, "PoliceDoorLeft": lambda: police_door(1), "PoliceDoorRight": lambda: police_door(-1), "PoliceWheel": police_wheel, "DeputyHat": deputy_hat, "Key": key, "KeyHook": key_hook, "Thermostat": thermostat,
        "HatchOpen": open_hatch,
        "BareBulb": bare_bulb, "Batteries": batteries, "CurtainsWide": curtains(1.8), "Curtains": curtains(1.3), "RainDrop": raindrop, "SnowFlake": snowflake, "Hat": hat, "Coat": coat, "Door": door, "Fridge": fridge, "Washer": washer, "Toilet": toilet, "Bath": bath, "Sink": sink, "Counter": counter,
        "Mattress": mattress, "HatchRug": rug, "LightSwitch": light_switch}


# A frame that came empty, and what Dad kept in it. The photo is of our own house, taken in Unreal by day.
PHOTOS = {"hanging_picture_frame_02": "house_in_summer.jpg"}


def put_photo_in(obj, file):
    """Lays a photo on the backing of a picture frame."""
    corners = [v.co for v in obj.data.vertices]
    cx, cz = ((min(c[i] for c in corners) + max(c[i] for c in corners)) / 2 for i in (0, 2))
    front = min(c.y for c in corners) - 0.1

    def depth(x, z):
        hit, where, _, _ = obj.ray_cast(Vector((x, front, z)), Vector((0, 1, 0)))
        return where.y if hit else 1e9

    back, edges = depth(cx, cz), []
    for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        step = 0.0
        while abs(depth(cx + dx * step, cz + dz * step) - back) < 0.0015 and step < 1:
            step += 0.001
        edges.append(step)
    west, east, down, up = edges
    m = bpy.data.materials.new("OldPhoto")
    m.use_nodes = True
    shader = m.node_tree.nodes["Principled BSDF"]
    image = m.node_tree.nodes.new("ShaderNodeTexImage")
    image.image = bpy.data.images.load(os.path.join(os.path.dirname(OUT), "Pictures", file))
    m.node_tree.links.new(image.outputs["Color"], shader.inputs["Base Color"])
    shader.inputs["Roughness"].default_value = 0.22
    mesh = obj.data
    mesh.materials.append(m)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    uv, y = bm.loops.layers.uv.active, back - 0.0015
    face = bm.faces.new([bm.verts.new(v) for v in ((cx - west, y, cz - down), (cx + east, y, cz - down), (cx + east, y, cz + up), (cx - west, y, cz + up))])
    face.material_index = len(mesh.materials) - 1
    for loop, place in zip(face.loops, ((0, 0), (1, 0), (1, 1), (0, 1))):
        loop[uv].uv = place
    bm.to_mesh(mesh)
    bm.free()
    print(f"PHOTO in {obj.name}: {west + east:.3f} x {down + up:.3f} m")


def join_and_place(name):
    """One mesh, standing on the floor, centred, with everything applied."""
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
        bpy.context.view_layer.objects.active = o
    bpy.ops.object.convert(target="MESH")
    for o in meshes:
        world = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = Matrix()
        o.data.transform(world)
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    for o in [o for o in bpy.context.scene.objects if o is not obj]:
        bpy.data.objects.remove(o)
    if name in KEEP_LEFT_HALF:
        bm = bmesh.new()
        bm.from_mesh(obj.data)
        middle = (min(v.co.x for v in bm.verts) + max(v.co.x for v in bm.verts)) / 2
        bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.x > middle], context="VERTS")
        bm.to_mesh(obj.data)
        bm.free()
    if name in PHOTOS:
        put_photo_in(obj, PHOTOS[name])
    corners = [v.co for v in obj.data.vertices]
    lo = Vector(min(c[i] for c in corners) for i in range(3))
    hi = Vector(max(c[i] for c in corners) for i in range(3))
    if name not in KEEP_ORIGIN:
        obj.data.transform(Matrix.Translation((-(lo.x + hi.x) / 2, -(lo.y + hi.y) / 2, -lo.z)))
    obj.name = obj.data.name = name
    size = [round(hi[i] - lo[i], 3) for i in range(3)]
    # Where the top of the model is, which for a desk lamp is its shade.
    bottom = lo.z if name in KEEP_ORIGIN else 0
    top = [v.co for v in obj.data.vertices if v.co.z - bottom > (hi.z - lo.z) * 0.85]
    return obj, size, [round(sum(c[i] for c in top) / len(top), 3) for i in range(3)]


def preview(name, size):
    """A picture from the front, slightly right and above, to check which way it faces."""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light, scene.display.shading.color_type = "STUDIO", "TEXTURE"
    scene.render.resolution_x = scene.render.resolution_y = 256
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(camera)
    scene.camera = camera
    middle, reach = Vector((0, 0, size[2] / 2)), max(size) * 2.3
    camera.location = middle + Vector((0.45, -1, 0.5)).normalized() * reach
    camera.rotation_euler = (middle - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.clip_start = 0.01
    scene.render.filepath = os.path.join(PREVIEWS, name + ".png")
    bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(camera)


def screen_of(television):
    """The glass of the television as its own piece, so it can glow. Found by feeling along the front of the model."""
    x_range, z_range, n = (-0.250, 0.119), (0.121, 0.398), 24
    mesh, bm = bpy.data.meshes.new("Screen"), bmesh.new()
    uv, rows = bm.loops.layers.uv.new("UVMap"), []
    for j in range(n + 1):
        rows.append([])
        for i in range(n + 1):
            x, z = x_range[0] + (x_range[1] - x_range[0]) * i / n, z_range[0] + (z_range[1] - z_range[0]) * j / n
            hit, where, _, _ = television.ray_cast(Vector((x, -1, z)), Vector((0, 1, 0)))
            rows[-1].append(bm.verts.new((x, where.y - 0.0025, z)))
    for j in range(n):
        for i in range(n):
            face = bm.faces.new((rows[j][i], rows[j][i + 1], rows[j + 1][i + 1], rows[j + 1][i]))
            for loop, (a, b) in zip(face.loops, ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))):
                loop[uv].uv = (a / n, b / n)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("TelevisionScreen", mesh)
    bpy.context.scene.collection.objects.link(obj)
    return finish(obj, material("Screen", (0.02, 0.02, 0.02), 0.2))


def export(obj, name):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, name + ".glb"), export_format="GLB", use_selection=True, export_image_format="AUTO", export_yup=True, export_apply=True)
    print(f"MODEL {name} faces={len(obj.data.polygons)} materials={len(obj.data.materials)}")


def save_sizes(sizes):
    """Several copies of this script may run side by side, so each takes its turn."""
    path = os.path.join(TOOLS, "models.json")
    while True:
        try:
            os.close(os.open(path + ".lock", os.O_CREAT | os.O_EXCL))
            break
        except FileExistsError:
            time.sleep(0.1)
    try:
        with open(path, encoding="utf-8") as f:
            everything = json.load(f)
        everything.update(sizes)
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(everything, f, indent="\t", sort_keys=True)
            f.write("\n")
    finally:
        os.remove(path + ".lock")


def main():
    only = set(filter(None, os.environ.get("SHO_ONLY", "").split(",")))
    sizes = {}
    os.makedirs(OUT, exist_ok=True)
    for name in [n for n in sorted(os.listdir(DOWNLOADS)) if n not in SKIP | IN_FOREST | PARTS] + list(MADE):
        if only and name not in only:
            continue
        clear()
        if name in MADE:
            MADE[name]()
        else:
            bpy.ops.import_scene.gltf(filepath=os.path.join(DOWNLOADS, name, name + ".gltf"))
        obj, size, top = join_and_place(name)
        if name in MADE and name != "BareBulb":
            lay_flat(obj)
            check_for_flicker(name, obj)
        sizes[name] = {"size": size, "top": top}
        preview(name, size)
        export(obj, name)
        if name == "Television_01":
            # Same origin as the television, so the two line up when placed together.
            screen = screen_of(obj)
            corners = [v.co for v in screen.data.vertices]
            sizes["TelevisionScreen"] = {"size": [round(max(c[i] for c in corners) - min(c[i] for c in corners), 3) for i in range(3)], "top": [0, 0, 0]}
            export(screen, "TelevisionScreen")
    save_sizes(sizes)
    print("MODELS_OK", len(sizes))


if __name__ == "__main__":
    main()
