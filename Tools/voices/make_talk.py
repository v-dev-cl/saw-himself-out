"""Gives a head the movements of its lines. Run with Blender, after hear_faces.py and the test SawHimselfOut.Tools.BakeFaces:

  blender --background --factory-startup --python-exit-code 1 --python Tools/voices/make_talk.py -- Ruiz <folder with .pose files> <where to>
All the frames of all the lines are a few dozen shapes mixed together. This finds those shapes, puts them on the head as morph
targets, and writes how much of each to use in every frame, 30 times a second, to <name>.talk.json.
"""
import glob
import json
import os
import sys
from concurrent.futures import ThreadPoolExecutor

import bpy
import numpy as np
from mathutils import Matrix, kdtree

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
import make_heads as heads

NAME, POSES, OUT = sys.argv[sys.argv.index("--") + 1:][:3]
SHAPES = 32


def read(name):
    raw = np.fromfile(os.path.join(POSES, name + ".pose"), np.uint8)
    points, frames = np.frombuffer(raw[:8].tobytes(), np.int32)
    return np.frombuffer(raw[8:].tobytes(), np.float32).reshape(frames, points, 3)


rest = read("_rest")[0]
# Only what this one says, and how his face is when he says nothing.
with open(os.path.join(HERE, "lines.json"), encoding="utf-8") as f:
    mine = {line["name"].replace(".", "_") for line in json.load(f)["lines"] if line["who"] == {"Ruiz": "ruiz", "Deputy": "partner"}[NAME]} | {"idle"}
lines = {name: None for name in sorted(os.path.basename(p)[:-5] for p in glob.glob(os.path.join(POSES, "*.pose"))) if name in mine}

# The head with its teeth and tongue, aged and painted as before, and where each of its points was before that.
heads.OUT = OUT
heads.INSIDE = True
heads.make(NAME, heads.FACES_OF[NAME])
obj = bpy.context.view_layer.objects.active
mesh = obj.data
before = heads.BEFORE  # As in Epic's file, in metres, the face towards -Y.

# Unreal's centimetres, the face towards +Y, become Blender's metres, the face towards -Y.
turned = np.stack([rest[:, 0], -rest[:, 1], rest[:, 2]], 1) / 100
tree = kdtree.KDTree(len(turned))
for i, p in enumerate(turned):
    tree.insert(p, i)
tree.balance()
near = [tree.find(p) for p in before]
match, gap = np.array([n[1] for n in near]), np.array([n[2] for n in near])
print(f"MATCH {len(before)} points, furthest {gap.max() * 1000:.3f} mm")
if np.percentile(gap, 99) > 0.0005:
    raise RuntimeError("The poses are not of this head")

all_moves = []
for name in lines:
    moves = (read(name)[:, match] - rest[match]) / 100
    moves[..., 1] *= -1
    lines[name] = len(moves)
    all_moves.append(moves.reshape(len(moves), -1).astype(np.float32))
moves = np.concatenate(all_moves)
# The shapes: the directions in which the face moves most. Found from the frames, which are far fewer than the points.
# Blender's numpy multiplies on one core only, so every core gets some of the rows.
exact = moves.astype(np.float64)
with ThreadPoolExecutor() as pool:
    alike = np.concatenate(list(pool.map(lambda at: exact[at:at + 64] @ exact.T, range(0, len(exact), 64))))
del exact
values, vectors = np.linalg.eigh(alike)
order = np.argsort(values)[::-1][:SHAPES]
order = order[values[order] > values.max() * 1e-7]
shapes = (vectors[:, order].T @ moves) / np.sqrt(values[order])[:, None]
weights = moves @ shapes.T
# So that every weight lies between -1 and 1.
most = np.abs(weights).max(0)
shapes, weights = shapes * most[:, None], weights / most
left = np.linalg.norm((moves - weights @ shapes).reshape(len(moves), -1, 3), axis=2)
print(f"SHAPES {len(order)} for {len(moves)} frames, furthest point off by {left.max() * 1000:.2f} mm, largest movement {np.linalg.norm(moves.reshape(len(moves), -1, 3), axis=2).max() * 1000:.1f} mm")

# The same stretching that the aged head went through.
scale = np.array(heads.LAST_SCALE)
obj.shape_key_add(name="Basis")
basis = np.empty(len(mesh.vertices) * 3, np.float32)
mesh.vertices.foreach_get("co", basis)
for i, shape in enumerate(shapes):
    key = obj.shape_key_add(name=f"Talk_{i:02d}")
    key.slider_min, key.slider_max = -1, 1
    key.data.foreach_set("co", (basis + (shape.reshape(-1, 3) * scale).ravel()).astype(np.float32))

# One bone, because Unreal keeps moving shapes on models with bones.
rig = bpy.data.objects.new("Rig", bpy.data.armatures.new("Rig"))
bpy.context.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode="EDIT")
bone = rig.data.edit_bones.new("root")
bone.head, bone.tail = (0, 0, 0), (0, 0, 0.1)
bpy.ops.object.mode_set(mode="OBJECT")
obj.parent = rig
obj.vertex_groups.new(name="root").add(list(range(len(mesh.vertices))), 1.0, "REPLACE")
obj.modifiers.new("Rig", "ARMATURE").object = rig
bpy.ops.object.select_all(action="SELECT")
bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, f"Talk_{NAME}.glb"), export_format="GLB", use_selection=True, export_yup=True, export_morph=True,
                          export_morph_normal=True, export_animations=False)

at, talk = 0, {}
for name, count in lines.items():
    talk[name] = np.round(weights[at:at + count], 4).tolist()
    at += count
with open(os.path.join(OUT, f"{NAME}.talk.json"), "w", encoding="utf-8", newline="\n") as f:
    json.dump({"rate": 30, "shapes": len(order), "lines": talk}, f, separators=(",", ":"))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, f"Talk_{NAME}.blend"))
print("TALK_OK")
