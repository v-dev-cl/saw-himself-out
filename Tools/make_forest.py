"""Makes the trees, plants and ground outside. Run with Blender, with the same arguments as make_models.py:

    blender --background --factory-startup --python Tools/make_forest.py -- <models> <previews> <textures>

The downloaded firs have every needle modelled, which is far too much for a whole forest. These keep the real trunk
and branches, and put a picture of a twig wherever the original had a tuft of needles.
"""
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import house_layout as house  # noqa: E402
import make_models as models  # noqa: E402

rng = np.random.default_rng(1014)

# Twigs in the needle picture: left, top, right, bottom, and where the stem ends at the bottom, in pixels out of 1024.
TWIGS = ((195, 45, 440, 320, 313), (668, 40, 960, 378, 827), (315, 410, 655, 795, 494), (650, 465, 980, 850, 808), (510, 265, 648, 410, 553))


def load(name):
    models.clear()
    bpy.ops.import_scene.gltf(filepath=os.path.join(models.DOWNLOADS, name, name + ".gltf"))
    for o in [o for o in bpy.context.scene.objects if o.type == "MESH"]:
        world = o.matrix_world.copy()
        o.parent = None
        o.matrix_world = Matrix()
        o.data.transform(world)
    return {o.name: o for o in bpy.context.scene.objects if o.type == "MESH"}


def leaf_material(name, folder, picture, alpha):
    """The leaf picture with its cut-out shape, which comes as a separate file."""
    path = os.path.join(models.DOWNLOADS, folder, "textures")

    def pixels(file):
        image = bpy.data.images.load(os.path.join(path, file), check_existing=False)
        image.colorspace_settings.name = "Non-Color"
        data = np.empty(image.size[0] * image.size[1] * 4, np.float32)
        image.pixels.foreach_get(data)
        shape = (image.size[1], image.size[0], 4)
        bpy.data.images.remove(image)
        return data.reshape(shape)
    colour, cut = pixels(picture), pixels(alpha)
    colour[..., 3] = cut[..., 0]
    image = bpy.data.images.new(name + "_leaf", colour.shape[1], colour.shape[0], alpha=True)
    image.pixels.foreach_set(colour.ravel())
    image.pack()
    m = models.material(name, (0.1, 0.15, 0.05), 0.75)
    node = m.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    shader = m.node_tree.nodes.get("Principled BSDF")
    m.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])
    m.node_tree.links.new(node.outputs["Alpha"], shader.inputs["Alpha"])
    return m


def tufts(obj, cell=0.21):
    """Where the needles are: one point per small cube of space, with the direction they grow in and lie across."""
    mesh = obj.data
    twig = next(i for i, m in enumerate(mesh.materials) if m.name.endswith("_twigs"))
    index, centres = np.empty(len(mesh.polygons), int), np.empty(len(mesh.polygons) * 3)
    mesh.polygons.foreach_get("material_index", index)
    mesh.polygons.foreach_get("center", centres)
    points = centres.reshape(-1, 3)[index == twig]
    keys = np.floor(points / cell).astype(int)
    _, group = np.unique(keys, axis=0, return_inverse=True)
    group = group.ravel()
    order = np.argsort(group)
    points, group = points[order], group[order]
    for part in np.split(points, np.flatnonzero(np.diff(group)) + 1):
        if len(part) < 40:
            continue
        middle = part.mean(axis=0)
        _, _, axes = np.linalg.svd(part[:: max(1, len(part) // 200)] - middle, full_matrices=False)
        yield middle, axes[0], axes[1], len(part)


def fir(source, name, leaves):
    mesh = source.data
    base = np.array([v.co[:] for v in mesh.vertices if v.co.z < 0.15])[:, :2].mean(axis=0)
    # The real trunk and branches.
    bm = bmesh.new()
    bm.from_mesh(mesh)
    twig = next(i for i, m in enumerate(mesh.materials) if m.name.endswith("_twigs"))
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index == twig], context="FACES")
    wood = bpy.data.meshes.new(name)
    bm.to_mesh(wood)
    bm.free()
    bark = next(m for m in mesh.materials if m.name.endswith("_branches"))
    wood.materials.clear()
    wood.materials.append(bark)
    wood.materials.append(leaves)
    for p in wood.polygons:
        p.material_index = 0

    corners, uvs, normals = [], [], []
    for middle, along, across, _ in tufts(source):
        out = np.array([*(middle[:2] - base), 0.0])
        out /= np.linalg.norm(out) + 1e-6
        if along @ (out + (0, 0, 0.25)) < 0:
            along = -along
        along = along + out * 0.5 + rng.normal(0, 0.12, 3)
        along /= np.linalg.norm(along)
        # Fir twigs lie flat, more or less level.
        side = np.cross((0, 0, 1), along) + rng.normal(0, 0.28, 3)
        side -= along * (side @ along)
        side /= np.linalg.norm(side)
        up = np.cross(along, side)
        left, top, right, bottom, stem = TWIGS[rng.integers(len(TWIGS))]
        length = rng.uniform(0.42, 0.60)
        size = length / (bottom - top)
        foot = middle - along * length * 0.45
        ridge = up * length * 0.10
        glow = out * 0.6 + up * np.sign(up[2] + 1e-6) * 0.7 + (0, 0, 0.35)
        glow /= np.linalg.norm(glow)
        for edge in (left, right):
            # Two halves folded along the stem, so it never looks like a flat card.
            reach = side * (edge - stem) * size
            quad = [foot, foot + reach - ridge, foot + reach - ridge + along * length, foot + along * length]
            at = [(stem, bottom), (edge, bottom), (edge, top), (stem, top)]
            if edge == left:
                quad, at = quad[::-1], at[::-1]
            corners += quad
            uvs += [(x / 1024, 1 - y / 1024) for x, y in at]
            normals += [glow] * 4
    cards = bpy.data.meshes.new(name + "Leaves")
    cards.from_pydata(corners, [], [tuple(range(i, i + 4)) for i in range(0, len(corners), 4)])
    layer = cards.uv_layers.new(name=wood.uv_layers.active.name)
    layer.data.foreach_set("uv", np.array(uvs, np.float32).ravel())
    cards.materials.append(bark)
    cards.materials.append(leaves)
    for p in cards.polygons:
        p.material_index, p.use_smooth = 1, True
    # Lit as if they were one soft mass, not thousands of flat pieces.
    cards.normals_split_custom_set(normals)
    for o in list(bpy.context.scene.objects):
        bpy.data.objects.remove(o)
    for data in (wood, cards):
        bpy.context.scene.collection.objects.link(bpy.data.objects.new(name, data))
    obj = join(name)
    obj.data.transform(Matrix.Translation((-base[0], -base[1], 0)))
    return obj


def join(name):
    meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    bpy.ops.object.select_all(action="DESELECT")
    for o in meshes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj = bpy.context.view_layer.objects.active
    obj.name = obj.data.name = name
    return obj


def far_version(tree, name):
    """Takes a picture of a tree and puts it on two crossed cards."""
    corners = [v.co for v in tree.data.vertices]
    half, height = max(abs(c.x) for c in corners), max(c.z for c in corners)
    scene = bpy.context.scene
    camera = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
    scene.collection.objects.link(camera)
    scene.camera = camera
    camera.data.type, camera.data.ortho_scale = "ORTHO", max(half * 2, height)
    camera.location, camera.rotation_euler = (0, -30, height / 2), (math.pi / 2, 0, 0)
    scene.render.resolution_y, scene.render.resolution_x = 1024, max(8, round(1024 * half * 2 / height))
    scene.render.film_transparent = True
    scene.render.engine, scene.cycles.samples, scene.cycles.use_denoising = "CYCLES", 24, False
    scene.cycles.transparent_max_bounces = 64
    scene.view_settings.view_transform = "Standard"
    for m in tree.data.materials:
        # Colour only, no light. The game lights it.
        nodes, links = m.node_tree.nodes, m.node_tree.links
        shader = nodes.get("Principled BSDF") or next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
        source = shader.inputs["Base Color"].links[0].from_socket
        links.new(source, shader.inputs["Emission Color"])
        shader.inputs["Emission Strength"].default_value = 1
        links.remove(shader.inputs["Base Color"].links[0])
        shader.inputs["Base Color"].default_value = (0, 0, 0, 1)
        shader.inputs["Specular IOR Level"].default_value = 0
    path = os.path.join(models.PREVIEWS, name + ".png")
    scene.render.filepath = path
    scene.render.image_settings.file_format, scene.render.image_settings.color_mode = "PNG", "RGBA"
    bpy.ops.render.render(write_still=True)

    models.clear()
    image = bpy.data.images.load(path)
    m = models.material(name, (0.1, 0.15, 0.05), 0.9)
    node = m.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    shader = m.node_tree.nodes.get("Principled BSDF")
    m.node_tree.links.new(node.outputs["Color"], shader.inputs["Base Color"])
    m.node_tree.links.new(node.outputs["Alpha"], shader.inputs["Alpha"])
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-half, 0, 0), (half, 0, 0), (half, 0, height), (-half, 0, height), (0, -half, 0), (0, half, 0), (0, half, height), (0, -half, height)], [], [(0, 1, 2, 3), (4, 5, 6, 7)])
    layer = mesh.uv_layers.new(name="UVMap")
    layer.data.foreach_set("uv", np.array([(0, 0), (1, 0), (1, 1), (0, 1)] * 2, np.float32).ravel())
    mesh.materials.append(m)
    mesh.normals_split_custom_set([(-0.5, -0.4, 0.75), (0.5, -0.4, 0.75), (0.5, -0.4, 0.75), (-0.5, -0.4, 0.75)] * 2)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def firs(sizes):
    for letter in "abc":
        found = load("fir_sapling_medium")
        source = next(o for n, o in found.items() if n.startswith(f"fir_sapling_medium_{letter}"))
        name = "Fir" + letter.upper()
        leaves = leaf_material(name + "Needles", "fir_sapling_medium", "fir_sapling_medium_twigs_diff_1k.jpg", "fir_sapling_medium_alpha.png")
        save(fir(source, name, leaves), name, sizes)
        if letter != "c":
            far = name.replace("Fir", "FirFar")
            save(far_version(bpy.data.objects[name], far), far, sizes)


def undergrowth(sizes):
    found = load("fern_02")
    leaves = leaf_material("FernLeaves", "fern_02", "fern_02_diff_1k.jpg", "fern_02_alpha.png")
    for o in found.values():
        o.data.materials.clear()
        o.data.materials.append(leaves)
    save(join("Fern"), "Fern", sizes)

    found = load("grass_medium_02")
    blades = leaf_material("GrassBlades", "grass_medium_02", "grass_medium_02_diff_1k.jpg", "grass_medium_02_alpha.png")
    clumps = [o for n, o in sorted(found.items()) if n[-1] in "abc"]
    for o in clumps:
        middle = sum((v.co for v in o.data.vertices), Vector()) / len(o.data.vertices)
        o.data.transform(Matrix.Translation((-middle.x, -middle.y, 0)))
        o.data.materials.clear()
        o.data.materials.append(blades)
    for i in range(11):
        copy = bpy.data.objects.new("Clump", clumps[i % 3].data.copy())
        spread, turn = 0.62 * math.sqrt(rng.uniform()), rng.uniform(0, 2 * math.pi)
        copy.data.transform(Matrix.Translation((spread * math.cos(turn), spread * math.sin(turn), 0)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Scale(rng.uniform(0.8, 1.5), 4))
        bpy.context.scene.collection.objects.link(copy)
    for o in found.values():
        bpy.data.objects.remove(o)
    save(join("GrassPatch"), "GrassPatch", sizes)


def fallen_wood(sizes):
    for source, name, keep in (("dead_tree_trunk_02", "DeadTrunk", 0.16), ("tree_stump_01", "Stump", 0.22), ("dry_branches_medium_01", "Branches", 0.5)):
        load(source)
        obj = join(name)
        obj.modifiers.new("Fewer", "DECIMATE").ratio = keep
        bpy.ops.object.modifier_apply(modifier="Fewer")
        save(obj, name, sizes)


def terrain(sizes):
    """The ground, in the plan's own coordinates, turned to match Unreal's axes."""
    models.clear()

    def line(lo, hi, near_lo, near_hi):
        """Closer together near the house."""
        points = [lo]
        while points[-1] < hi:
            points.append(points[-1] + (0.55 if near_lo - 2 < points[-1] < near_hi + 2 else 1.6))
        return points
    xs, ys = line(-54, 66, *house.YARD[0]), line(-64, 62, *house.YARD[1])
    verts = [(y, -x, house.ground_height(x, y)) for y in ys for x in xs]
    w = len(xs)
    faces = [(j * w + i, j * w + i + 1, (j + 1) * w + i + 1, (j + 1) * w + i) for j in range(len(ys) - 1) for i in range(w - 1)]
    mesh = bpy.data.meshes.new("Terrain")
    mesh.from_pydata(verts, [], faces)
    if mesh.polygons[0].normal.z < 0:
        mesh.flip_normals()
    layer = mesh.uv_layers.new(name="UVMap")
    layer.data.foreach_set("uv", np.array([(mesh.vertices[l.vertex_index].co.x / 3, mesh.vertices[l.vertex_index].co.y / 3) for l in mesh.loops], np.float32).ravel())
    for p in mesh.polygons:
        p.use_smooth = True
    mesh.materials.append(models.material("Ground", (0.05, 0.05, 0.03), 0.9))
    obj = bpy.data.objects.new("Terrain", mesh)
    bpy.context.scene.collection.objects.link(obj)
    save(obj, "Terrain", sizes)


def save(obj, name, sizes):
    corners = np.array([v.co[:] for v in obj.data.vertices])
    size = corners.max(axis=0) - corners.min(axis=0)
    sizes[name] = {"size": [round(float(s), 3) for s in size], "top": [0, 0, 0]}
    models.export(obj, name)
    print(f"FOREST {name} triangles={sum(len(p.vertices) - 2 for p in obj.data.polygons)} size={sizes[name]['size']}")


def main():
    only = set(filter(None, os.environ.get("SHO_ONLY", "").split(",")))
    sizes = {}
    for part in (firs, undergrowth, fallen_wood, terrain):
        if not only or part.__name__ in only:
            part(sizes)
    models.save_sizes(sizes)
    print("FOREST_OK", len(sizes))


if __name__ == "__main__":
    main()
