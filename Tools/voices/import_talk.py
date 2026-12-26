"""Brings the talking heads and the voices into the game. Run it in the editor after make_talk.py:

  UnrealEditor-Cmd.exe <project> -ExecutePythonScript="<path to this file>"
TALK_IN: the folder with Talk_<name>.glb. SPEECH_IN: the folder with the .wav files that belong in the game.
"""
import glob
import os

import unreal

assets, tools = unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools()


def bring(path, folder, name):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = path, folder, name
    task.automated, task.replace_existing, task.save = True, True, False
    tools.import_asset_tasks([task])


for path in glob.glob(os.path.join(os.environ["TALK_IN"], "Talk_*.glb")):
    name = os.path.splitext(os.path.basename(path))[0]
    folder = f"/Game/Characters/{name}"
    if assets.does_directory_exist(folder):
        assets.delete_directory(folder)
    bring(path, folder, name)
    found = [unreal.load_asset(p) for p in assets.list_assets(folder)]
    heads = [a for a in found if isinstance(a, unreal.SkeletalMesh)]
    if len(heads) != 1:
        raise RuntimeError(f"{name} came in as {[(type(a).__name__, a.get_name()) for a in found]}")
    head = heads[0]
    for slot in head.materials:
        paint = slot.material_interface.get_base_material()
        for use in (unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH, unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS):
            unreal.MaterialEditingLibrary.set_material_usage(paint, use)
        if not paint.get_editor_property("used_with_morph_targets"):
            raise RuntimeError(f"{paint.get_name()} would be gray in the game")
        assets.save_loaded_asset(paint, only_if_is_dirty=False)
    shapes = head.get_all_morph_target_names()
    box = head.get_bounds()
    unreal.log(f"TALKING {head.get_path_name()} shapes={len(shapes)} first={shapes[0] if shapes else None} middle={box.origin} half={box.box_extent} "
               f"slots={[str(m.material_slot_name) for m in head.materials]}")
for path in glob.glob(os.path.join(os.environ["SPEECH_IN"], "*.wav")):
    name = "V_" + os.path.splitext(os.path.basename(path))[0].replace(".", "_")
    bring(path, "/Game/Audio/Voices", name)
    sound = unreal.load_asset("/Game/Audio/Voices/" + name)
    unreal.log(f"VOICE {name} {sound.get_editor_property('duration'):.2f} s")
assets.save_directory("/Game/Characters", only_if_is_dirty=True)
assets.save_directory("/Game/Audio/Voices", only_if_is_dirty=False)
unreal.log("TALK_IMPORTED")
