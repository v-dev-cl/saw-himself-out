"""Makes the clothes of the man called Tom here, and the linen sack over his head, by growing them from the mannequin's body so they bend as it
moves. Only the clothes are drawn in the game, so they include hands and boots. The skirt of the coat is the Coat model, hung from his hips and
carried by his legs. The uniforms of the deputies come from Tools/sew_uniforms.py, and get the mannequin's bones here.

Run it after import_assets.py:
  UnrealEditor-Cmd.exe <project> -EnablePlugins=GeometryScripting -ExecutePythonScript="<path to this file>"
With DRESS=deputies it makes only the uniforms. With DRESS=forms it writes the bodies for the tailor to FORMS, which is only needed after changing how
fat they are.
"""
import math
import os

import unreal

BODY = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
OUTFIT, SACK = "/Game/Characters/Tom/SK_TomOutfit", "/Game/Characters/Tom/SK_TomSack"
UNIFORMS = {"/Game/Characters/Deputy/SK_DeputyOutfit": 1.6, "/Game/Characters/Deputy/SK_PartnerOutfit": 0.9}  # And how fat each of them is.

assets, bones = unreal.GeometryScript_AssetUtils, unreal.GeometryScript_BoneWeights
edits, shapes, selections = unreal.GeometryScript_MeshEdits, unreal.GeometryScript_MeshDeformers, unreal.GeometryScript_MeshSelection
queries, voxels, simple = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_MeshVoxelProcessing, unreal.GeometryScript_MeshSimplification
materials_, normals, uvs, cuts = unreal.GeometryScript_Materials, unreal.GeometryScript_Normals, unreal.GeometryScript_UVs, unreal.GeometryScript_MeshBooleans


def options(cls, **values):
    made = cls()
    for name, value in values.items():
        made.set_editor_property(name, value)
    return made


def body():
    mesh = unreal.DynamicMesh()
    assets.copy_mesh_from_skeletal_mesh(unreal.load_asset(BODY), mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    return mesh


def grown(distance, cell, smooth, mesh=None):
    """The body as one closed skin, a bit bigger all round."""
    mesh = mesh or body()
    grid = options(unreal.GeometryScript3DGridParameters, size_method=unreal.GeometryScriptGridSizingMethod.GRID_CELL_SIZE, grid_cell_size=cell)
    voxels.apply_mesh_morphology(mesh, options(unreal.GeometryScriptMorphologyOptions, sdf_grid_parameters=grid,
                                               operation=unreal.GeometryScriptMorphologicalOpType.DILATE, distance=distance))
    shapes.apply_iterative_smoothing_to_mesh(mesh, unreal.GeometryScriptMeshSelection(),
                                             options(unreal.GeometryScriptIterativeMeshSmoothingOptions, num_iterations=smooth, alpha=0.3))
    return mesh


def cut(mesh, point, away, close=False):
    """Removes everything beyond a flat plane."""
    turn = unreal.MathLibrary.make_rot_from_z(unreal.Vector(*away))
    cuts.apply_mesh_plane_cut(mesh, unreal.Transform(unreal.Vector(*point), turn, unreal.Vector(1, 1, 1)),
                              options(unreal.GeometryScriptMeshPlaneCutOptions, fill_holes=close, flip_cut_side=False))


def reshape(mesh, move):
    """Moves every point to move(x, y, z, outwards)."""
    lists = unreal.GeometryScript_List
    normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())
    points = lists.convert_vector_list_to_array(queries.get_all_vertex_positions(mesh, False)[1])
    around = lists.convert_vector_list_to_array(normals.get_mesh_per_vertex_normals(mesh)[1])
    moved = [unreal.Vector(*move(p.x, p.y, p.z, (n.x, n.y, n.z))) for p, n in zip(points, around)]
    edits.set_all_mesh_vertex_positions(mesh, lists.convert_array_to_vector_list(moved))
    normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())


def along_arm(x, y, z):
    """How far along the arm, from the shoulder (0) past the elbow (28) to the wrist (56)."""
    return (abs(x) - 19) * 0.62 + (y + 2.6) * 0.33 + (143.6 - z) * 0.70


def coat_folds(x, y, z, n):
    if abs(x) > 21:
        d = along_arm(x, y, z)
        # Creases gather inside the elbow and pile up at the cuff.
        depth = 0.25 + 0.75 * math.exp(-((d - 28) / 8) ** 2) + 0.7 * math.exp(-((d - 50) / 7) ** 2)
        push = depth * math.sin(d * 0.62 + 1.6 * math.sin(y * 0.22 + x * 0.1)) * 0.7
    else:
        # Heavy cloth hanging from the shoulders, pulled in at the belt, with one side lying over the other.
        hang = min(1, max(0, (150 - z) / 40))
        push = hang * (0.55 * math.sin(x * 0.26 + z * 0.11 + 1.4 * math.sin(z * 0.07) + (2 if y > 0 else 0)) + 0.35 * math.sin(z * 0.17 - abs(x) * 0.28))
        push -= 1.6 * math.exp(-((z - 104) / 3.2) ** 2)
        if y > 0 and -3 < x < 6 and z < 146:
            push += 0.9 if x > 0.6 else 0
    # A turned-up collar.
    if z > 147:
        push += (z - 147) * 0.42
    return x + n[0] * push, y + n[1] * push, z + n[2] * push * 0.6


def trouser_folds(x, y, z, n):
    # Too big for him, creased behind the knee, and bunched up over his boots.
    if z < BOOT:
        return x + n[0] * 0.5, y + n[1] * 0.9, z
    if z > 90:
        return x, y, z
    loose = 0.6 + 1.5 * math.exp(-((z - 24) / 9) ** 2)
    creases = 0.55 * math.exp(-((z - 50) / 9) ** 2) + 0.75 * math.exp(-((z - 21) / 7) ** 2) + 0.2
    push = loose + creases * math.sin(z * 0.85 + 1.5 * math.sin(y * 0.4 + x * 0.3))
    return x + n[0] * push, y + n[1] * push, z + n[2] * push * 0.4


def sack_folds(x, y, z, n):
    a = math.atan2(y - 1, x)
    # Tied at the neck, loose below, and hanging in soft pleats above.
    tie = math.exp(-((z - 157.5) / 2.2) ** 2)
    pleats = math.sin(a * 7 + 0.9 * math.sin(z * 0.3)) * min(1, max(0, (172 - z) / 12)) * 0.4
    slack = 0.8 * math.sin(z * 0.42 + a * 2) * min(1, max(0, (178 - z) / 10))
    push = pleats + slack * 0.6 - tie * 1.1 + max(0, 156.5 - z) * 0.2
    # No nose or chin showing through.
    if y > 4 and 160 < z < 178:
        push += 0.5
    return x + n[0] * push, y + n[1] * push, z + n[2] * push * 0.4


def hang_skirt(outfit):
    """Adds the skirt of the coat. Each side swings with its own leg, more so towards the hem."""
    skirt = unreal.DynamicMesh()
    found = next(a for a in (unreal.load_asset(p) for p in unreal.EditorAssetLibrary.list_assets("/Game/Models/Coat")) if isinstance(a, unreal.StaticMesh))
    assets.copy_mesh_from_static_mesh(found, skirt, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    paint(skirt, 0)
    before = queries.get_num_vertex_i_ds(outfit)
    # Ends at the knee, so his steps show.
    edits.append_mesh(outfit, skirt, unreal.Transform(unreal.Vector(0, 2, HEM), unreal.Rotator(), unreal.Vector(1.18, 1.2, (WAIST - HEM) / 78)))
    return before


def carry_skirt(outfit, first):
    pelvis, left, right = (bones.get_bone_index(outfit, name)[-1] for name in ("pelvis", "thigh_l", "thigh_r"))
    points = unreal.GeometryScript_List.convert_vector_list_to_array(queries.get_all_vertex_positions(outfit, False)[1])
    for i in range(first, len(points)):
        p = points[i]
        swing = 0.92 * min(1, max(0, (WAIST - 6 - p.z) / 30))
        side = min(1, max(0, 0.5 + p.x / 14))
        side = side * side * (3 - 2 * side)
        share = [(pelvis, 1 - swing), (left, swing * side), (right, swing * (1 - side))]
        bones.set_vertex_bone_weights(outfit, i, [options(unreal.GeometryScriptBoneWeight, bone_index=b, weight=w) for b, w in share if w > 0.001])


def hold_waist(uniform, count, fat):
    """Around the belt the shirt and the trousers go with his hips, like the belt itself, or they would come out over it when he moves a leg."""
    pelvis, *spine = (bones.get_bone_index(uniform, name)[-1] for name in ("pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05"))
    points = unreal.GeometryScript_List.convert_vector_list_to_array(queries.get_all_vertex_positions(uniform, False)[1])

    def soft(t):
        t = min(1, max(0, t))
        return t * t * (3 - 2 * t)
    held, legs_found = 0, {}
    for i in range(count):
        p = points[i]
        # The same slope as belt_height in sew_uniforms.py.
        high = p.z - (95.8 - (0.30 * fat + 0.06) * p.y)
        if abs(p.x) > 30 or not -18 < high < 9:
            continue
        legs, back = soft((-high - 3) / 15), soft((high - 2) / 7)
        found = next(part for part in bones.get_vertex_bone_weights(uniform, i) if isinstance(part, unreal.Array))
        share = {}
        for part in found:
            # What is neither hips nor back is a leg, with all the small bones that help it bend.
            keep = 1 if part.bone_index == pelvis else back if part.bone_index in spine else legs
            if part.bone_index != pelvis and part.bone_index not in spine:
                legs_found[part.bone_index] = legs_found.get(part.bone_index, 0) + part.weight
            share[part.bone_index] = share.get(part.bone_index, 0) + part.weight * keep
            share[pelvis] = share.get(pelvis, 0) + part.weight * (1 - keep)
        bones.set_vertex_bone_weights(uniform, i, [options(unreal.GeometryScriptBoneWeight, bone_index=b, weight=w) for b, w in share.items() if w > 0.001])
        held += 1
    unreal.log(f"HELD {held} points at the waist, which had {len(legs_found)} bones of the legs")


def paint(mesh, number):
    materials_.enable_material_i_ds(mesh)
    materials_.clear_material_i_ds(mesh, number)


def paint_where(mesh, number, test):
    """Gives a number to every triangle whose middle passes the test."""
    count = 0
    for t in unreal.GeometryScript_List.convert_index_list_to_array(queries.get_all_triangle_i_ds(mesh)[1]):
        corners = [v for v in queries.get_triangle_positions(mesh, t) if isinstance(v, unreal.Vector)]
        if test(*(sum(getattr(v, axis) for v in corners) / 3 for axis in "xyz")):
            materials_.set_triangle_material_id(mesh, t, number, True)
            count += 1
    return count


def lay_cloth(mesh, size):
    uvs.set_num_uv_sets(mesh, 1)
    uvs.set_mesh_u_vs_from_box_projection(mesh, 0, unreal.Transform(unreal.Vector(), unreal.Rotator(), unreal.Vector(size, size, size)), unreal.GeometryScriptMeshSelection())


def hands(number, distance):
    """Both hands, with the joints of the mannequin smoothed away."""
    both = unreal.DynamicMesh()
    for side in (-1, 1):
        hand = body()
        cut(hand, (0, 0, 60), (0, 0, -1), True)
        cut(hand, (side * 44.0, 12, 109), (side * -0.75, -0.5, 0.43), True)
        hand = grown(distance, 0.30, 5, hand)
        simple.apply_simplify_to_triangle_count(hand, 5000, unreal.GeometryScriptSimplifyMeshOptions())
        edits.append_mesh(both, hand, unreal.Transform())
    paint(both, number)
    lay_cloth(both, 12)
    return both


def trousers(loose, number):
    legs = grown(loose, 0.74, 8)
    cut(legs, (0, 0, 98), (0, 0, 1))
    for side in (-1, 1):
        cut(legs, (side * 32, 0, 90), (side, 0, 0))
    reshape(legs, trouser_folds)
    simple.apply_simplify_to_triangle_count(legs, 16000, unreal.GeometryScriptSimplifyMeshOptions())
    paint(legs, number)
    lay_cloth(legs, SACK_CM)
    paint_where(legs, 1, lambda x, y, z: z < BOOT)
    return legs


def shirt(number):
    """Fills the collar, where the neck of the head model ends."""
    mesh = grown(0.75, 0.6, 9)
    cut(mesh, (0, 0, 128), (0, 0, -1))
    cut(mesh, (0, 0, 154.5), (0, 0.42, 0.91))
    for side in (-1, 1):
        cut(mesh, (side * 15, 0, 140), (side, 0, 0))
    simple.apply_simplify_to_triangle_count(mesh, 6000, unreal.GeometryScriptSimplifyMeshOptions())
    paint(mesh, number)
    lay_cloth(mesh, SACK_CM)
    return mesh


def fat_body(fat):
    """The body under a uniform, with its bones. Under a big belly the slim one is so far away that neighbours in the cloth would follow different
    bones, which tears a step into it."""
    mesh = grown(0.3, 0.7, min(50, 10 + int(36 * fat)))
    bones.copy_bones_from_mesh(body(), mesh)
    bones.transfer_bone_weights_from_mesh(body(), mesh)
    return fatten(mesh, fat)


def wear(mesh, path, looks, first_of_skirt=None, on_hips=None, fat=0):
    """Makes it an asset that moves with the body."""
    if on_hips is None:
        normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())
    normals.compute_tangents(mesh, options(unreal.GeometryScriptTangentsOptions, type=unreal.GeometryScriptTangentTypes.STANDARD_MIKK_T))
    bones.copy_bones_from_mesh(body(), mesh)
    bones.transfer_bone_weights_from_mesh(body() if on_hips is None else fat_body(UNIFORMS[path]), mesh)
    if first_of_skirt is not None:
        carry_skirt(mesh, first_of_skirt)
    if on_hips is not None:
        hold_waist(mesh, on_hips, fat)
        hips = [options(unreal.GeometryScriptBoneWeight, bone_index=bones.get_bone_index(mesh, "pelvis")[-1], weight=1.0)]
        for i in range(on_hips, queries.get_num_vertex_i_ds(mesh)):
            bones.set_vertex_bone_weights(mesh, i, hips)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    found = {name: unreal.load_asset(f"/Game/Materials/MI_{look}") for name, look in looks.items()}
    if None in found.values():
        raise RuntimeError(f"There is a material missing for {path}: {found}")
    unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(
        mesh, unreal.load_asset(BODY).get_editor_property("skeleton"), path, options(unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions, materials=found))
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    unreal.log(f"DRESS_OK {path.rsplit('/', 1)[1]} triangles={queries.get_num_triangle_i_ds(mesh)}")


def dress_tom():
    coat = grown(2.4, 0.9, 12)
    cut(coat, (0, 0, 86), (0, 0, -1))
    cut(coat, (0, 0, 158), (0, 0.35, 0.94))
    for side in (-1, 1):
        cut(coat, (side * 46.5, 14, 106), (side * 0.75, 0.5, -0.43))
    reshape(coat, coat_folds)
    simple.apply_simplify_to_triangle_count(coat, 16000, unreal.GeometryScriptSimplifyMeshOptions())
    paint(coat, 0)
    lay_cloth(coat, COAT_CM)
    for part in (trousers(1.3, 2), hands(3, 0.22), shirt(4)):
        edits.append_mesh(coat, part, unreal.Transform())
    wear(coat, OUTFIT, {"Coat": "CoatCloth", "Boots": "Boots", "Trousers": "Trousers", "Hands": "Hands", "Shirt": "Socks"}, hang_skirt(coat))


def hood_tom():
    sack = grown(1.8, 0.74, 14)
    cut(sack, (0, 0, 155.5), (0, 0, -1))
    reshape(sack, sack_folds)
    simple.apply_simplify_to_triangle_count(sack, 14000, unreal.GeometryScriptSimplifyMeshOptions())
    paint(sack, 0)
    lay_cloth(sack, SACK_CM)
    # Two holes, cut by someone in a hurry.
    count = paint_where(sack, 1, lambda x, y, z: y > 3 and any(
        ((x - at) / wide) ** 2 + ((z - up) / high) ** 2 < 1 for at, up, wide, high in ((-3.3, 170.6, 1.55, 1.05), (3.5, 170.2, 1.35, 1.2))))
    if count < 4:
        raise RuntimeError("The sack has no holes to look through")
    wear(sack, SACK, {"Sack": "Sack", "Holes": "Coat"})


def smooth(t):
    t = min(1, max(0, t))
    return t * t * (3 - 2 * t)


def fatten(mesh, fat):
    """Years of night shifts and gas station dinners. The mannequin is an athlete: this gives him a belly that hangs over the belt, a waist as
    wide as his chest, thick arms and thighs, and a neck that fills the collar."""
    def move(x, y, z, n):
        wide = abs(x)
        torso = 1 - smooth((wide - (21 if z < 126 else 21 - (z - 126) * 0.25)) / 5)
        belly = math.exp(-((z - 107) / (16 if z > 107 else 11)) ** 2)
        front = smooth((y + 7) / 15)
        dome = math.sqrt(max(0, 1 - (wide / 25) ** 2))
        to_front = 12.5 * belly * front * dome + 2.6 * front * math.exp(-((z - 129) / 8) ** 2 - ((wide - 8) / 7) ** 2) - 2.2 * belly * (1 - front)
        # Out along the skin, where there is no belly: arms and thighs.
        arm = 0 if wide < 19 or z < 96 else math.exp(-((along_arm(x, y, z) - 14) / 17) ** 2) * smooth((wide - 19) / 5)
        thigh = math.exp(-((z - 76) / 17) ** 2) if wide < 32 else 0
        push = fat * (1.5 * arm + 1.7 * thigh)
        collar = smooth((z - 146) / 5) * (1 - smooth((wide - 8) / 7))
        x *= 1 + fat * (0.30 * torso * math.exp(-((z - 107) / 19) ** 2) + 0.17 * collar)
        return x + n[0] * push, y + fat * (torso * to_front + collar * (1.2 if y > 2 else 0)) + n[1] * push, z - fat * torso * 2.6 * belly * front * dome
    reshape(mesh, move)
    return mesh


def dress_form(path, fat):
    """The body of a deputy for the tailor, Tools/sew_uniforms.py, in metres with the face towards -Y, as Blender likes it."""
    lists, form = unreal.GeometryScript_List, fatten(grown(0.3, 0.7, min(50, 10 + int(36 * fat))), fat)
    simple.apply_simplify_to_triangle_count(form, 40000, unreal.GeometryScriptSimplifyMeshOptions())
    points = lists.convert_vector_list_to_array(queries.get_all_vertex_positions(form, False)[1])
    corners = lists.convert_triangle_list_to_array(queries.get_all_triangle_indices(form, True)[1])
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.writelines(f"v {p.x / 100:.5f} {-p.y / 100:.5f} {p.z / 100:.5f}\n" for p in points)
        f.writelines(f"f {t.x + 1} {t.z + 1} {t.y + 1}\n" for t in corners)
    unreal.log(f"FORM_OK {path} points={len(points)} triangles={len(corners)}")


def sewn(name):
    """What the tailor made, with a number for every look."""
    folder = f"/Game/Temp/{name}"
    if unreal.EditorAssetLibrary.does_directory_exist(folder):
        unreal.EditorAssetLibrary.delete_directory(folder)
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = os.path.join(SEWN, name + ".glb"), folder, name
    task.automated, task.replace_existing, task.save = True, True, False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    model = next(a for a in (unreal.load_asset(p) for p in unreal.EditorAssetLibrary.list_assets(folder)) if isinstance(a, unreal.StaticMesh))
    mesh = unreal.DynamicMesh()
    assets.copy_mesh_from_static_mesh(model, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    names = [str(m.material_slot_name) for m in model.static_materials]
    for number, look in enumerate(names):
        materials_.remap_material_i_ds(mesh, number, 100 + number)
    for number, look in enumerate(names):
        materials_.remap_material_i_ds(mesh, 100 + number, list(LOOKS).index(look))
    return mesh


def dress_deputy(path, name):
    """The sewn uniform, with black gloves. What hangs from the belt goes with his hips."""
    uniform, gear, gloves = sewn("Uniform_" + name), sewn("Gear_" + name), hands(list(LOOKS).index("Leather"), 0.35)
    normals.recompute_normals(gloves, unreal.GeometryScriptCalculateNormalsOptions())
    uvs.set_num_uv_sets(gloves, 2)
    edits.append_mesh(uniform, gloves, unreal.Transform())
    first = queries.get_num_vertex_i_ds(uniform)
    edits.append_mesh(uniform, gear, unreal.Transform())
    wear(uniform, path, LOOKS, on_hips=first, fat={"Deputy": 1.0, "Partner": 0.55}[name])
    for part in ("Uniform_", "Gear_"):
        unreal.EditorAssetLibrary.delete_directory(f"/Game/Temp/{part}{name}")


COAT_CM, SACK_CM = 60, 45
HEM, WAIST = 40, 113
BOOT = 13
SEWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Characters")
# The looks of the tailor, and the materials for them.
LOOKS = {"Shirt": "Uniform", "Trousers": "UniformTrousers", "Boots": "Boots", "Leather": "Leather", "Badge": "Badge", "Button": "Button", "Tie": "Tie", "Patch": "Patch", "Gear": "Gear"}
if os.environ.get("DRESS") == "forms":
    for uniform, much in UNIFORMS.items():
        dress_form(os.path.join(os.environ["FORMS"], uniform.rsplit("_", 1)[1] + ".obj"), much)
else:
    if os.environ.get("DRESS") != "deputies":
        dress_tom()
        hood_tom()
    for uniform in UNIFORMS:
        dress_deputy(uniform, uniform.rsplit("_", 1)[1].replace("Outfit", ""))
