"""Imports everything in Art and makes the materials. Run it before build_house.py, in its own editor session,
because the game's classes look for these assets as the editor starts.

To bring in only a few changed models, name them in the SHO_ONLY environment variable: SHO_ONLY=Hat,Coat.

Existing materials are kept, because the editor crashes if they are rewritten while the game's classes use them.
To make them again, close the editor and delete Content/Materials first.
"""
import json
import os

import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
ART = os.path.join(HERE, "..", "Art")
ONLY = set(filter(None, os.environ.get("SHO_ONLY", "").split(",")))
# The forest gets its solid trunks from build_house.py.
NO_COLLISION = {"FirA", "FirB", "FirC", "FirFarA", "FirFarB", "Fern", "GrassPatch", "Branches", "Curtains", "CurtainsWide", "TelevisionScreen", "Batteries", "RainDrop", "SnowFlake", "Hat", "Coat",
                "Head_Tom", "Head_Ruiz", "Head_Deputy", "DeputyHat", "PoliceCar", "PoliceDoorLeft", "PoliceDoorRight", "PoliceWheel",
                "HatchOpen", "Key", "KeyHook", "Thermostat", "BoxTape", "BoxTapeAgain", "Bowl", "Pot", "BrokenPane", "GlassShards"}
LOOPS = {"Rain_Outside", "Rain_Roof", "Wind", "TV_Static", "Radio_Static", "Tom_Breath", "Car_Engine", "Car_Gravel", "Siren_Near", "Soup", "Washer",
         "Music_Title", "Music_Rescue", "Music_Hunt_1", "Music_Hunt_2", "Music_Hunt_3", "Music_Hunt_4"}

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def task(path, folder, name):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = path, folder, name
    t.automated, t.replace_existing, t.save = True, True, False
    return t


def import_folder(kind, folder_for):
    files = {os.path.splitext(f)[0]: os.path.join(ART, kind, f) for f in os.listdir(os.path.join(ART, kind))}
    names = sorted(n for n in files if not ONLY or n in ONLY)
    tools.import_asset_tasks([task(files[n], folder_for(n), n) for n in names])
    return names


def finish_models(names):
    with open(os.path.join(HERE, "models.json"), encoding="utf-8") as f:
        sizes = json.load(f)
    editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    for name in names:
        meshes = [a for a in (unreal.load_asset(p) for p in assets.list_assets(f"/Game/Models/{name}")) if isinstance(a, unreal.StaticMesh)]
        if len(meshes) != 1:
            raise RuntimeError(f"{name} imported as {len(meshes)} meshes")
        mesh = meshes[0]
        # Nanite is for very detailed models. With it on, these would lose their materials in an exported game.
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.enabled = False
        mesh.set_editor_property("nanite_settings", nanite)
        editor.remove_collisions(mesh)
        if name == "Terrain":
            mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            mesh.set_material(0, unreal.load_asset("/Game/Materials/M_Ground"))
        elif name not in NO_COLLISION:
            editor.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.BOX)
        box = mesh.get_bounding_box()
        found = [(box.max.x - box.min.x) / 100, (box.max.y - box.min.y) / 100, (box.max.z - box.min.z) / 100]
        if max(abs(a - b) for a, b in zip(found, sizes[name]["size"])) > 0.02:
            raise RuntimeError(f"{name} should be {sizes[name]['size']} but is {found}")


def new_material(name, **properties):
    m = tools.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    for key, value in properties.items():
        m.set_editor_property(key, value)
    return m


def node(m, cls, **properties):
    e = materials.create_material_expression(m, cls)
    for key, value in properties.items():
        e.set_editor_property(key, value)
    return e


def link(a, b, pin="", out=""):
    if not materials.connect_material_expressions(a, out, b, pin):
        raise RuntimeError(f"can't connect {a.get_name()} to {b.get_name()}.{pin}")


def out(e, prop, pin=""):
    if not materials.connect_material_property(e, pin, getattr(unreal.MaterialProperty, prop)):
        raise RuntimeError(f"can't connect {e.get_name()} to {prop}")


def scalar(m, name, value):
    return node(m, unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)


def vector(m, name, rgb):
    return node(m, unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*rgb))


def instance(name, parent, scalars=None, vectors=None, textures=None):
    path = f"/Game/Materials/{name}"
    i = unreal.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, "/Game/Materials", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    materials.set_material_instance_parent(i, parent)
    for key, value in (scalars or {}).items():
        materials.set_material_instance_scalar_parameter_value(i, key, value)
    for key, value in (vectors or {}).items():
        materials.set_material_instance_vector_parameter_value(i, key, unreal.LinearColor(*value))
    for key, value in (textures or {}).items():
        materials.set_material_instance_texture_parameter_value(i, key, unreal.load_asset(value))
    materials.update_material_instance(i)
    return i


def custom(m, code, output, **inputs):
    """A few lines of shader code as one node."""
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    e = node(m, unreal.MaterialExpressionCustom, code=code, output_type=getattr(unreal.CustomMaterialOutputType, "CMOT_" + output), inputs=pins)
    for name, source in inputs.items():
        source, pin = source if isinstance(source, tuple) else (source, "")
        link(source, e, name, pin)
    return e


def picture(m, name, uv, kind="Color", default="painted_plaster_wall_diff"):
    e = node(m, unreal.MaterialExpressionTextureSampleParameter2D, parameter_name=name, texture=unreal.load_asset(f"/Game/Textures/{default}"),
             sampler_type=getattr(unreal.MaterialSamplerType, {"Color": "SAMPLERTYPE_COLOR", "Normal": "SAMPLERTYPE_NORMAL", "Masks": "SAMPLERTYPE_MASKS"}[kind]))
    link(uv, e, "UVs")
    return e


# Which way a flat wall, floor or ceiling faces, and how a scan lies on it. Planks run along the first axis.
_FACE = """
float3 A = abs(N);
float3 T = A.x > A.y && A.x > A.z ? float3(0, 1, 0) : float3(1, 0, 0);
float3 B = A.z > A.x && A.z > A.y ? float3(0, 1, 0) : float3(0, 0, -1);
if (Turn > 0.5) { float3 S = T; T = B; B = -S; }
"""
# Smooth random blotches, from 0 to 1.
_BLOTCHES = """
struct Blotches {
    float Corner(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    float At(float2 p) {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3 - 2 * f);
        return lerp(lerp(Corner(i), Corner(i + float2(1, 0)), f.x), lerp(Corner(i + float2(0, 1)), Corner(i + float2(1, 1)), f.x), f.y);
    }
    float Rough(float2 p) { return At(p) * 0.55 + At(p * 2.3 + 7) * 0.3 + At(p * 5.1 + 3) * 0.15; }
} Noise;
"""


def make_surfaces():
    # Plain colour, for the things that should have no detail at all.
    plain = new_material("M_Plain", used_with_skeletal_mesh=True)
    out(vector(plain, "Colour", (0.5, 0.5, 0.5)), "MP_BASE_COLOR")
    out(scalar(plain, "Roughness", 0.7), "MP_ROUGHNESS")
    out(scalar(plain, "Specular", 0.5), "MP_SPECULAR")
    materials.recompile_material(plain)

    # A scanned surface laid over the house at its real size, so any box can use it without stretching.
    m = new_material("M_Scanned", tangent_space_normal=False)
    where, facing_, turn = node(m, unreal.MaterialExpressionWorldPosition), node(m, unreal.MaterialExpressionVertexNormalWS), scalar(m, "Turn", 0)
    uv = custom(m, _FACE + "float3 P = LWCToFloat(Where); return float2(dot(P, T) + dot(P, A) * 1.7, dot(P, B)) / Size;", "FLOAT2", Where=where, N=facing_, Turn=turn, Size=scalar(m, "SizeCm", 200))
    colour, bumps, masks = picture(m, "Colour", uv), picture(m, "Normal", uv, "Normal", "painted_plaster_wall_nor"), picture(m, "Masks", uv, "Masks", "painted_plaster_wall_arm")
    grime = custom(m, _BLOTCHES + """
float3 P = LWCToFloat(Where);
float2 Across = abs(N.z) > 0.7 ? P.xy : float2(P.x + P.y, P.z);
// Uneven age all over, and dirt that gathers near the floor and the ceiling.
float Age = lerp(1, 0.55 + 0.75 * Noise.Rough(Across / 95), Wear);
float Edge = abs(N.z) > 0.7 ? 0 : saturate(1 - P.z / 45) * 0.55 + saturate((P.z - 205) / 40) * 0.35;
return Age * (1 - Edge * Wear * (0.4 + 0.9 * Noise.Rough(Across / 23)));
""", "FLOAT1", Where=where, N=facing_, Wear=scalar(m, "Wear", 0.5))
    base = custom(m, """
float3 C = lerp(dot(Colour, float3(0.3, 0.6, 0.1)).xxx, Colour, Saturation) * Tint * Grime;
return C * lerp(1, 0.45, Wet);
""", "FLOAT3", Colour=(colour, "RGB"), Tint=vector(m, "Tint", (1, 1, 1)), Saturation=scalar(m, "Saturation", 1), Grime=grime, Wet=scalar(m, "Wet", 0))
    out(base, "MP_BASE_COLOR")
    out(custom(m, "return saturate(lerp(Low, High, Masks.g) + (1 - Grime) * 0.25) * lerp(1, 0.5, Wet);", "FLOAT1",
               Masks=(masks, "RGB"), Low=scalar(m, "RoughLow", 0.2), High=scalar(m, "RoughHigh", 1), Grime=grime, Wet=scalar(m, "Wet", 0)), "MP_ROUGHNESS")
    out(custom(m, _FACE + "float3 b = Bumps * float3(Depth, Depth, 1); return normalize(T * b.x + B * b.y + N * b.z);", "FLOAT3",
               Bumps=(bumps, "RGB"), N=facing_, Turn=turn, Depth=scalar(m, "Depth", 1)), "MP_NORMAL")
    out(masks, "MP_AMBIENT_OCCLUSION", "R")
    materials.recompile_material(m)

    # Cloth that is worn, so it takes its place from the model instead of from the world.
    cloth = new_material("M_Fabric", used_with_skeletal_mesh=True, two_sided=True)
    uv = node(cloth, unreal.MaterialExpressionTextureCoordinate)
    weave = picture(cloth, "Colour", uv)
    # The uniforms come with a second set of UVs, which says how deep in a fold a point is.
    out(custom(cloth, _BLOTCHES + "return lerp(0.4, dot(Colour, float3(0.3, 0.6, 0.1)), Pattern) * Tint * lerp(1, 0.25 + 1.1 * Noise.Rough(UV * Blotch), Dirt) * lerp(1, saturate(Fold.x * Fold.x * 1.15), Folds);", "FLOAT3", Colour=(weave, "RGB"), UV=uv,
               Fold=node(cloth, unreal.MaterialExpressionTextureCoordinate, coordinate_index=1), Folds=scalar(cloth, "Folds", 0), Blotch=scalar(cloth, "Blotch", 2.1),
               Tint=vector(cloth, "Tint", (1, 1, 1)), Dirt=scalar(cloth, "Dirt", 0.5), Pattern=scalar(cloth, "Pattern", 1)), "MP_BASE_COLOR")
    out(picture(cloth, "Normal", uv, "Normal", "painted_plaster_wall_nor"), "MP_NORMAL", "RGB")
    out(scalar(cloth, "Roughness", 0.95), "MP_ROUGHNESS")
    out(scalar(cloth, "Specular", 0.15), "MP_SPECULAR")
    materials.recompile_material(cloth)
    for name, scan, tint, pattern in (("CoatCloth", "wool_boucle", (0.022, 0.020, 0.018), 0.12), ("Sack", "rough_linen", (0.042, 0.033, 0.022), 1.0), ("Trousers", "rough_linen", (0.030, 0.026, 0.022), 0.5),
                                      ("Socks", "wool_boucle", (0.11, 0.10, 0.085), 0.6)):
        instance(f"MI_{name}", cloth, {"Pattern": pattern}, {"Tint": tint}, {"Colour": f"/Game/Textures/{scan}_diff", "Normal": f"/Game/Textures/{scan}_nor"})
    for name, tint, rough in (("Uniform", (0.105, 0.062, 0.034), 0.82), ("UniformTrousers", (0.36, 0.265, 0.15), 0.85), ("Tie", (0.020, 0.020, 0.022), 0.6), ("Patch", (0.62, 0.42, 0.12), 0.8)):
        instance(f"MI_{name}", cloth, {"Pattern": 0.9, "Roughness": rough, "Specular": 0.25, "Dirt": 0.22, "Blotch": 0.31, "Folds": 1.0 if name.startswith("Uniform") else 0.0}, {"Tint": tint},
                 {"Colour": "/Game/Textures/twill_diff", "Normal": "/Game/Textures/twill_nor"})

    glass = new_material("M_Glass", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT,
                         translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE)
    out(vector(glass, "Colour", (0.02, 0.03, 0.035)), "MP_BASE_COLOR")
    out(scalar(glass, "Roughness", 0.08), "MP_ROUGHNESS")
    out(scalar(glass, "Opacity", 0.16), "MP_OPACITY")
    materials.recompile_material(glass)

    bulb = new_material("M_Bulb", shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    glow = node(bulb, unreal.MaterialExpressionMultiply)
    link(vector(bulb, "Colour", (1, 0.8, 0.55)), glow, "A")
    link(scalar(bulb, "Glow", 45), glow, "B")
    out(glow, "MP_EMISSIVE_COLOR")
    materials.recompile_material(bulb)
    return plain, m, glass, bulb


def make_ground():
    """Mossy grass by the house, needles and leaves under the trees, and a wet, rutted drive."""
    m = new_material("M_Ground", tangent_space_normal=False)
    where = node(m, unreal.MaterialExpressionWorldPosition)
    masks_, pictures = None, {}
    for name, scan, size in (("Yard", "forest_leaves_02", 300), ("Forest", "forest_leaves_04", 150), ("Drive", "leaf_scattered_gravel", 180)):
        uv = custom(m, f"return LWCToFloat(Where).xy / {size};", "FLOAT2", Where=where)
        pictures[name] = (picture(m, name + "Colour", uv, "Color", scan + "_diff"), picture(m, name + "Normal", uv, "Normal", scan + "_nor"),
                          picture(m, name + "Masks", uv, "Masks", scan + "_arm"))
    # x is how much forest floor, y how much drive, z how much standing water.
    blend = custom(m, _BLOTCHES + """
float2 P = LWCToFloat(Where).xy;
float2 Away = max(max(-P, P - float2(900, 1200)), 0);
float Patch = Noise.Rough(P / 260), Fine = Noise.Rough(P / 45);
float Forest = smoothstep(300, 620, length(Away) + (Patch - 0.5) * 520);
float FromMiddle = abs(P.y - 575);
float Drive = smoothstep(225, 150, FromMiddle + (Fine - 0.5) * 110) * smoothstep(-235, -290, P.x + Fine * 40);
float Rut = exp(-pow((FromMiddle - 78) / 30, 2));
float Water = Drive * smoothstep(0.50, 0.62, Noise.Rough(P / 140 + 9) + Rut * 0.16) + 0.6 * (1 - Drive) * smoothstep(0.72, 0.8, Patch);
return float3(Forest, Drive, saturate(Water));
""", "FLOAT3", Where=where)
    code = "return lerp(lerp(Yard, Forest, Blend.x), Drive, Blend.y)"
    parts = {name: pictures[name] for name in pictures}
    out(custom(m, code + " * lerp(0.62, 0.35, Blend.z) * lerp(0.75, 1.2, Blend.y);", "FLOAT3", Blend=blend, **{n: (v[0], "RGB") for n, v in parts.items()}), "MP_BASE_COLOR")
    out(custom(m, "float R = lerp(lerp(Yard.g, Forest.g, Blend.x), Drive.g, Blend.y); return lerp(R * 0.72, 0.03, Blend.z);", "FLOAT1",
               Blend=blend, **{n: (v[2], "RGB") for n, v in parts.items()}), "MP_ROUGHNESS")
    out(custom(m, "float3 b = lerp(lerp(Yard, Forest, Blend.x), Drive, Blend.y); b.xy *= lerp(1.2, 0.04, Blend.z); return normalize(b.x * float3(1, 0, 0) + b.y * float3(0, 1, 0) + b.z * N);", "FLOAT3",
               Blend=blend, N=node(m, unreal.MaterialExpressionVertexNormalWS), **{n: (v[1], "RGB") for n, v in parts.items()}), "MP_NORMAL")
    materials.recompile_material(m)


LEAVES = {"FirA": "FirANeedles", "FirB": "FirBNeedles", "FirC": "FirCNeedles", "FirFarA": "FirFarA", "FirFarB": "FirFarB", "Fern": "FernLeaves", "GrassPatch": "GrassBlades"}


def make_leaves():
    """Cut-out leaves that let light through and stir in the wind."""
    m = new_material("M_Leaves", blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE,
                     used_with_instanced_static_meshes=True, max_world_position_offset_displacement=20.0, opacity_mask_clip_value=0.33)
    leaf = picture(m, "Leaf", node(m, unreal.MaterialExpressionTextureCoordinate))
    colour = custom(m, "return Leaf * Tint;", "FLOAT3", Leaf=(leaf, "RGB"), Tint=vector(m, "Tint", (0.8, 0.8, 0.75)))
    out(colour, "MP_BASE_COLOR")
    out(custom(m, "return Colour * 0.55;", "FLOAT3", Colour=colour), "MP_SUBSURFACE_COLOR")
    # The alpha gets thin at a distance, so give it a push.
    out(custom(m, "return saturate(Alpha * 1.5);", "FLOAT1", Alpha=(leaf, "A")), "MP_OPACITY_MASK")
    out(scalar(m, "Roughness", 0.62), "MP_ROUGHNESS")
    out(custom(m, "return float3(0, 0, Side);", "FLOAT3", Side=node(m, unreal.MaterialExpressionTwoSidedSign)), "MP_NORMAL")
    out(custom(m, """
float3 P = LWCToFloat(Where);
float Gust = sin(Clock * 0.9 + P.x * 0.0031 + P.y * 0.0023) + 0.5 * sin(Clock * 2.3 + P.x * 0.011 - P.y * 0.007);
float Shiver = sin(Clock * 6.1 + P.x * 0.09 + P.y * 0.07 + P.z * 0.05);
return float3(Gust * 0.8, Gust * 0.6, Gust * 0.15) * saturate((P.z + 40) / 500) * 5 * Sway + Shiver * 0.35 * Sway;
""", "FLOAT3", Where=node(m, unreal.MaterialExpressionWorldPosition), Clock=node(m, unreal.MaterialExpressionTime), Sway=scalar(m, "Sway", 1)), "MP_WORLD_POSITION_OFFSET")
    materials.recompile_material(m)


PLANTS = set(LEAVES) | {"Branches", "Stump", "DeadTrunk"}


def make_bark():
    """Imported models use a base material that belongs to Unreal, which can't be drawn on many copies at once.

    The editor quietly works around that, but an exported game shows plain grey instead. So wood in the forest gets its own."""
    m = new_material("M_Bark", used_with_instanced_static_meshes=True, two_sided=True)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate)
    out(custom(m, "return Colour * Tint;", "FLOAT3", Colour=(picture(m, "Colour", uv), "RGB"), Tint=vector(m, "Tint", (1, 1, 1))), "MP_BASE_COLOR")
    out(picture(m, "Normal", uv, "Normal", "painted_plaster_wall_nor"), "MP_NORMAL", "RGB")
    masks = picture(m, "Masks", uv, "Masks", "painted_plaster_wall_arm")
    out(masks, "MP_ROUGHNESS", "G")
    out(masks, "MP_AMBIENT_OCCLUSION", "R")
    materials.recompile_material(m)


def dress_plants(names):
    """Puts leaves and bark on the trees and plants, all of it fit to be drawn on many copies at once."""
    m = unreal.load_asset("/Game/Materials/M_Leaves")
    for model, slot in ((n, LEAVES[n]) for n in names if n in LEAVES):
        assets_here = [unreal.load_asset(p) for p in assets.list_assets(f"/Game/Models/{model}")]
        mesh = next(a for a in assets_here if isinstance(a, unreal.StaticMesh))
        textures = [a for a in assets_here if isinstance(a, unreal.Texture2D)]
        texture = next(a for a in textures if slot in a.get_name() or len(textures) == 1)
        far = model.startswith("FirFar")
        i = instance("MI_" + slot, m, {"Sway": 0.0 if far else 1.0}, {"Tint": (0.62, 0.66, 0.6) if far else (0.8, 0.8, 0.75)})
        materials.set_material_instance_texture_parameter_value(i, "Leaf", texture)
        materials.update_material_instance(i)
        index = next(n for n, s in enumerate(mesh.static_materials) if slot in str(s.material_slot_name) or len(mesh.static_materials) == 1)
        mesh.set_material(index, i)
    bark = unreal.load_asset("/Game/Materials/M_Bark")
    for model in (n for n in names if n in PLANTS):
        mesh = next(a for a in map(unreal.load_asset, assets.list_assets(f"/Game/Models/{model}")) if isinstance(a, unreal.StaticMesh))
        for index in range(len(mesh.static_materials)):
            old = mesh.get_material(index)
            if not old.get_base_material().get_editor_property("used_with_instanced_static_meshes"):
                found = {str(t.parameter_info.name): t.parameter_value.get_path_name() for t in old.get_editor_property("texture_parameter_values")}
                mesh.set_material(index, instance(f"MI_Bark_{model}", bark, textures={
                    "Colour": found["BaseColorTexture"], "Normal": found["NormalTexture"], "Masks": found["MetallicRoughnessTexture"]}))
            if not mesh.get_material(index).get_base_material().get_editor_property("used_with_instanced_static_meshes"):
                raise RuntimeError(f"{model} would turn grey in an exported game")


def make_screens():
    """A television with no station, and the uneven beam of a cheap flashlight."""
    m = new_material("M_Static", shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    out(custom(m, """
float Frame = floor(Clock * 30);
float2 Cell = floor(UV * float2(300, 220));
float Snow = frac(sin(dot(Cell + frac(Frame * 0.137) * 91, float2(12.9898, 78.233)) + Frame) * 43758.5453);
// The picture tears where the signal slips, and a dark band rolls down.
float Row = floor(UV.y * 55);
float Tear = frac(sin(Row * 7.31 + floor(Clock * 9)) * 9631.7) > 0.93 ? 1.6 : 1;
float Roll = 0.62 + 0.38 * smoothstep(0, 0.35, abs(frac(UV.y - Clock * 0.23) - 0.5));
float Lines = 0.78 + 0.22 * sin(UV.y * 220 * 3.14159);
float2 Middle = UV * 2 - 1;
float Edge = saturate(1.25 - dot(Middle, Middle) * 0.55);
float Level = (0.12 + pow(Snow, 1.7)) * Tear * Roll * Lines * Edge;
return Level * float3(0.72, 0.86, 1.0) * Glow;
""", "FLOAT3", UV=node(m, unreal.MaterialExpressionTextureCoordinate), Clock=node(m, unreal.MaterialExpressionTime), Glow=scalar(m, "Glow", 1.1)), "MP_EMISSIVE_COLOR")
    materials.recompile_material(m)

    beam = new_material("M_FlashlightBeam", material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION, shading_model=unreal.MaterialShadingModel.MSM_UNLIT)
    out(custom(beam, _BLOTCHES + """
float2 P = UV * 2 - 1;
float R = length(P), Angle = atan2(P.y, P.x);
// A hot centre, a dim ring from the reflector, and smudges on the lens.
float Shape = 0.95 * exp(-R * R * 14) + 0.30 * exp(-R * R * 2.6) + 0.13 * exp(-pow((R - 0.62) / 0.07, 2)) - 0.05 * exp(-pow((R - 0.42) / 0.06, 2));
Shape *= 0.86 + 0.28 * Noise.Rough(P * 3.2 + 4) + 0.05 * sin(Angle * 7 + 1) * R;
return saturate(Shape * smoothstep(1.0, 0.82, R)).xxx;
""", "FLOAT3", UV=node(beam, unreal.MaterialExpressionTextureCoordinate)), "MP_EMISSIVE_COLOR")
    materials.recompile_material(beam)


def make_tape():
    """The whole picture, played back from a tape that has been watched too often."""
    m = new_material("M_Tape", material_domain=unreal.MaterialDomain.MD_POST_PROCESS, blendable_location=unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    screen = node(m, unreal.MaterialExpressionSceneTexture, scene_texture_id=unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    out(custom(m, _BLOTCHES + """
#define TAPE(p) SceneTextureLookup(ClampSceneTextureUV(ViewportUVToSceneTextureUV(saturate(p), 14), 14), 14, true).rgb
float A = saturate(Amount), Slow = floor(Clock * 12) / 12;
float2 P = UV;
float Row = floor(UV.y * 240);
// Lines slip sideways, a band of trouble rolls up, and a tear throws everything out.
float Slip = (Noise.At(float2(Row * 0.11, Slow * 9)) - 0.5) * 0.0022 * A;
float Band = saturate(1 - abs(frac(UV.y + Clock * 0.07) - 0.5) * 14) * step(0.55, Noise.At(float2(floor(Clock * 0.7), 3)));
Slip += Band * (Noise.At(float2(Row * 0.9, Clock * 40)) - 0.5) * 0.020 * A;
Slip += Tear * (Noise.At(float2(Row * 0.23, floor(Clock * 25))) - 0.5) * 0.30;
P.x += Slip;
P.y += Tear * 0.05 * sin(Clock * 31);
float Shift = 0.0012 * A + 0.010 * Tear;
float3 C = float3(TAPE(P + float2(Shift, 0)).r, TAPE(P).g, TAPE(P - float2(Shift, 0)).b);
// Colour smears further than brightness does.
float3 Smear = (TAPE(P + float2(0.0035, 0)) + TAPE(P - float2(0.0035, 0)) + TAPE(P + float2(0.007, 0))) / 3;
float Bright = dot(C, float3(0.3, 0.59, 0.11)), Soft = dot(Smear, float3(0.3, 0.59, 0.11));
C = lerp(C, Bright + (Smear - Soft) * 0.8, 0.65 * A);
C *= 1 - 0.10 * A * (0.5 + 0.5 * sin(UV.y * 1080 * 3.14159 / 2));
float Speck = frac(sin(dot(floor(UV * float2(960, 540)) + frac(Clock) * 71, float2(12.9898, 78.233))) * 43758.5453);
C += (Speck - 0.5) * (0.045 * A + 0.35 * Tear + 0.10 * Band * A);
// The head switching at the very bottom of the frame.
float Foot = smoothstep(0.985, 1.0, UV.y) * A;
C = lerp(C, TAPE(float2(frac(P.x + 0.05 * sin(Clock * 17 + Row)), P.y)) + Speck * 0.08, Foot);
return max(C, 0);
""", "FLOAT3", Here=(screen, "Color"), UV=custom(m, "return GetViewportUV(Parameters);", "FLOAT2"), Clock=node(m, unreal.MaterialExpressionTime),
               Amount=scalar(m, "Amount", 0.2), Tear=scalar(m, "Tear", 0.0)), "MP_EMISSIVE_COLOR")
    materials.recompile_material(m)


def make_weather():
    """Moves each drop down and back to the top, using only the clock and a random number per drop."""
    m = new_material("M_Falling", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, used_with_instanced_static_meshes=True,
                     shading_model=unreal.MaterialShadingModel.MSM_UNLIT, max_world_position_offset_displacement=950.0)
    # Without that last setting, Unreal hides every drop whose starting point is out of view.
    # Unlit, because lit drops vanish completely in a night this dark.
    out(vector(m, "Colour", (0.06, 0.07, 0.085)), "MP_EMISSIVE_COLOR")
    # Drops right in front of the eyes would be thick white bars, so they fade out.
    out(custom(m, "return Opacity * saturate((Depth - 70) / 420);", "FLOAT1", Opacity=scalar(m, "Opacity", 0.3), Depth=node(m, unreal.MaterialExpressionPixelDepth)), "MP_OPACITY")

    def op(cls, a, b):
        e = node(m, cls)
        link(a, e, "A")
        link(b, e, "B")
        return e

    clock, chance = node(m, unreal.MaterialExpressionTime), node(m, unreal.MaterialExpressionPerInstanceRandom)
    turns = op(unreal.MaterialExpressionMultiply, clock, scalar(m, "FallsPerSecond", 1.0))
    # Drops fall at slightly different speeds, so they never line up.
    pace = op(unreal.MaterialExpressionMultiply, turns, op(unreal.MaterialExpressionAdd, op(
        unreal.MaterialExpressionMultiply, chance, node(m, unreal.MaterialExpressionConstant, r=0.3)), node(m, unreal.MaterialExpressionConstant, r=0.85)))
    fraction = node(m, unreal.MaterialExpressionFrac)
    link(op(unreal.MaterialExpressionAdd, pace, op(unreal.MaterialExpressionMultiply, chance, node(m, unreal.MaterialExpressionConstant, r=37.7))), fraction)
    down = op(unreal.MaterialExpressionMultiply, fraction, scalar(m, "MinusFallHeight", -900.0))
    sway = node(m, unreal.MaterialExpressionSine, period=1.0)
    link(op(unreal.MaterialExpressionAdd, op(unreal.MaterialExpressionMultiply, clock, scalar(m, "SwaysPerSecond", 0.0)), chance), sway)
    side = op(unreal.MaterialExpressionMultiply, sway, scalar(m, "SwayCm", 0.0))
    move = op(unreal.MaterialExpressionAppendVector, op(unreal.MaterialExpressionAppendVector, side, side), down)
    out(move, "MP_WORLD_POSITION_OFFSET")
    materials.recompile_material(m)
    instance("MI_Rain", m, {"FallsPerSecond": 1.0, "Opacity": 0.20})
    instance("MI_Snow", m, {"FallsPerSecond": 0.13, "Opacity": 0.95, "SwaysPerSecond": 0.22, "SwayCm": 22.0}, {"Colour": (0.14, 0.155, 0.18)})


def make_instances(plain, surface, glass, bulb):
    def laid(name, scan, size, rough=(0.25, 1.0), tint=(1, 1, 1), wear=0.5, depth=1.0, saturation=1.0, wet=0.0, turn=0.0):
        instance(f"MI_{name}", surface, {"SizeCm": size, "RoughLow": rough[0], "RoughHigh": rough[1], "Wear": wear, "Depth": depth, "Saturation": saturation, "Wet": wet, "Turn": turn},
                 {"Tint": tint}, {"Colour": f"/Game/Textures/{scan}_diff", "Normal": f"/Game/Textures/{scan}_nor", "Masks": f"/Game/Textures/{scan}_arm"})

    laid("wall", "decrepit_wallpaper", 250, tint=(1.15, 1.05, 0.88), wear=0.7)
    laid("wall_kitchen", "yellow_plaster", 200, tint=(1.05, 1.0, 0.9), wear=0.8)
    laid("wall_bath", "painted_plaster_wall", 200, tint=(0.72, 0.78, 0.70), wear=0.8)
    laid("wall_ellen", "beige_wall_001", 300, tint=(0.62, 0.66, 0.70), wear=0.8)
    laid("ceiling", "painted_plaster_wall", 200, tint=(0.80, 0.76, 0.66), wear=0.9)
    laid("floor", "old_wooden_floor_02", 203, (0.12, 1.0), (0.95, 0.9, 0.85), 0.5)
    laid("lino", "old_linoleum_flooring_01", 199, (0.1, 0.9), (0.72, 0.66, 0.56), 0.8, saturation=0.7)
    laid("tile", "long_white_tiles", 127, (0.05, 0.9), (0.80, 0.80, 0.72), 0.9)
    laid("tile_floor", "square_tiles_03", 200, (0.08, 0.9), (0.8, 0.8, 0.8), 0.8)
    laid("siding", "weathered_plank_siding", 157, wet=0.45, tint=(1.5, 1.5, 1.5), wear=0.3, saturation=0.6)
    laid("wood", "wood_planks_grey", 150, wet=0.55, wear=0.3)
    laid("roof", "grey_roof_01", 800, wet=0.6, wear=0.2)
    laid("trim", "painted_plaster_wall", 120, (0.35, 0.7), (0.62, 0.57, 0.45), 0.6, 0.35, saturation=0.3)
    # He stays a dark shape even with a flashlight on him.
    instance("MI_Coat", plain, {"Roughness": 1.0, "Specular": 0.0}, {"Colour": (0.003, 0.0028, 0.0026)})
    instance("MI_Boots", plain, {"Roughness": 0.42, "Specular": 0.4}, {"Colour": (0.010, 0.008, 0.007)})
    instance("MI_Leather", plain, {"Roughness": 0.5, "Specular": 0.4}, {"Colour": (0.006, 0.006, 0.006)})
    instance("MI_Button", plain, {"Roughness": 0.35, "Specular": 0.5}, {"Colour": (0.020, 0.012, 0.007)})
    instance("MI_Gear", plain, {"Roughness": 0.62, "Specular": 0.35}, {"Colour": (0.009, 0.009, 0.010)})
    instance("MI_Hands", plain, {"Roughness": 0.55, "Specular": 0.35}, {"Colour": (0.30, 0.165, 0.115)})
    instance("MI_Badge", plain, {"Roughness": 0.25, "Specular": 1.0}, {"Colour": (0.55, 0.36, 0.09)})
    instance("MI_glass", glass)
    instance("MI_BulbWarm", bulb, None, {"Colour": (1.0, 0.62, 0.28)})
    instance("MI_BulbCold", bulb, None, {"Colour": (0.95, 0.88, 0.72)})
    instance("MI_BeaconRed", bulb, {"Glow": 60}, {"Colour": (1.0, 0.03, 0.02)})
    instance("MI_BeaconBlue", bulb, {"Glow": 60}, {"Colour": (0.03, 0.12, 1.0)})
    instance("MI_Headlight", bulb, {"Glow": 70}, {"Colour": (1.0, 0.90, 0.72)})


def finish_textures(names):
    """Tells Unreal which pictures are colours and which are measurements."""
    for name in names:
        texture = unreal.load_asset(f"/Game/Textures/{name}")
        kind = name.rsplit("_", 1)[1]
        if kind == "nor":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        elif kind == "arm":
            texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        texture.set_editor_property("srgb", kind == "diff")


def save_all():
    for folder in ("Textures", "Audio", "Models", "Materials"):
        assets.save_directory(f"/Game/{folder}", only_if_is_dirty=True, recursive=True)


finish_textures(import_folder("Textures", lambda n: "/Game/Textures"))
sounds = import_folder("Sounds", lambda n: "/Game/Audio")
for name in LOOPS:
    sound = unreal.load_asset(f"/Game/Audio/{name}")
    sound.set_editor_property("looping", True)
    if name.startswith("Music_"):
        # The layers of the hunt keep time with each other even while nobody can hear them.
        sound.set_editor_property("virtualization_mode", unreal.VirtualizationMode.PLAY_WHEN_SILENT)
models = import_folder("Models", lambda n: f"/Game/Models/{n}")
save_all()
if assets.does_asset_exist("/Game/Materials/M_Plain"):
    unreal.log("Kept the existing materials.")
else:
    make_instances(*make_surfaces())
    make_ground()
    make_leaves()
    make_bark()
    make_screens()
    make_tape()
    make_weather()
dress_plants(models)
finish_models(models)
save_all()
unreal.log(f"IMPORT_OK models={len(models)} sounds={len(sounds)}")
