"""Copies the head, eyes, teeth and skin detail that make_heads.py starts from out of your own Unreal into Art/Faces.

They are Epic's MetaHuman files, so they are not in the public repository. Please don't add them to it.
Tools/setup.ps1 runs this with -EnablePlugins=MetaHuman,MetaHumanCharacter -ExecutePythonScript=<this file>.
"""
import os

import unreal

FACES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Faces")
HEAD = "/MetaHumanCharacter/Face/SKM_Face"
PICTURES = ("/MetaHumanCharacter/Lookdev_UHM/Skin/Textures/Scalable_Normals/T_Pores_Neutral_Normal3C",
            "/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_EyeSclera_D",
            "/MetaHumanCharacter/Lookdev_UHM/Eye/Textures/T_Iris001_01_D",
            "/MetaHumanCharacter/Lookdev_UHM/Teeth/Textures/T_Teeth_BaseColor",
            "/MetaHumanCharacter/Textures/T_SkinMicroNormal")


def export(asset_path, file, exporter, options=None):
    asset = unreal.load_asset(asset_path)
    if not asset:
        raise RuntimeError(f"Unreal has no {asset_path}. Is MetaHuman installed with it?")
    task = unreal.AssetExportTask()
    task.object, task.filename, task.exporter = asset, os.path.abspath(os.path.join(FACES, file)), exporter
    task.automated, task.prompt, task.replace_identical = True, False, True
    if options:
        task.options = options
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError(f"Couldn't export {asset_path}")


os.makedirs(FACES, exist_ok=True)
plain = unreal.FbxExportOption()
plain.set_editor_property("level_of_detail", False)
plain.set_editor_property("collision", False)
export(HEAD, "head.fbx", unreal.SkeletalMeshExporterFBX(), plain)
for picture in PICTURES:
    export(picture, picture.rsplit("/", 1)[1] + ".png", unreal.TextureExporterPNG())
unreal.log(f"FACES_OK {len(os.listdir(FACES))}")
