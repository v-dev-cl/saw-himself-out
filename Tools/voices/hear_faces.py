"""Lets Unreal work out how a face moves while saying each line. Every line the deputies say face to face becomes an animation in
/Game/Temp/Speech, and so does idle.wav, in which nobody says anything.

  UnrealEditor-Cmd.exe <project> -EnablePlugins=MetaHuman,MetaHumanCharacter -ExecutePythonScript="<path to this file>"
"""
import json
import os

import unreal

HERE, FOLDER = os.path.dirname(os.path.abspath(__file__)), "/Game/Temp/Speech"
VOICES = os.path.abspath(os.path.join(HERE, "..", "..", "Art", "Voices"))
MOODS = {"idle": "NEUTRAL"}  # NEUTRAL, HAPPY, SAD, DISGUST, ANGER, SURPRISE or FEAR. Unreal guesses the others from the voice.
with open(os.path.join(HERE, "lines.json"), encoding="utf-8") as f:
    said = [line["name"] for line in json.load(f)["lines"] if line["who"] in ("ruiz", "partner") and line.get("sound") != "radio"]
files = {name.replace(".", "_"): os.path.join(VOICES, "Lines", name + ".wav") for name in said}
files["idle"] = os.path.join(VOICES, "idle.wav")
assets, tools = unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools()
skeleton = unreal.load_asset("/MetaHumanCharacter/Face/Face_Archetype_Skeleton")
if not skeleton:
    raise RuntimeError("MetaHumanCharacter is not enabled")
if assets.does_directory_exist(FOLDER):
    assets.delete_directory(FOLDER)

done = 0
for name, path in sorted(files.items()):
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = path, FOLDER + "/Sound", "S_" + name
    task.automated, task.replace_existing, task.save = True, True, False
    tools.import_asset_tasks([task])
    sound = unreal.load_asset(f"{FOLDER}/Sound/S_{name}")
    take = tools.create_asset("P_" + name, FOLDER + "/Takes", unreal.MetaHumanPerformance, unreal.MetaHumanPerformanceFactoryNew())
    take.set_editor_property("input_type", unreal.DataInputType.AUDIO)
    take.set_editor_property("audio", sound)
    if name in MOODS:
        solve = unreal.AudioDrivenAnimationSolveOverrides()
        solve.mood = getattr(unreal.AudioDrivenAnimationMood, MOODS[name])
        solve.mood_intensity = 0.7
        take.set_editor_property("audio_driven_animation_solve_overrides", solve)
    take.set_editor_property("head_movement_mode", unreal.PerformanceHeadMovementMode.DISABLED)
    take.set_blocking_processing(True)
    problem = take.start_pipeline()
    if problem != unreal.StartPipelineErrorType.NONE:
        raise RuntimeError(f"{name}: {problem}")
    out = unreal.MetaHumanPerformanceExportAnimationSettings()
    out.show_export_dialog, out.auto_save_anim_sequence, out.enable_head_movement = False, True, False
    out.package_path, out.asset_name = FOLDER, name
    out.target_skeleton_or_skeletal_mesh = skeleton
    out.export_range = unreal.PerformanceExportRange.WHOLE_SEQUENCE
    line = unreal.MetaHumanPerformanceExportUtils.export_animation_sequence(take, out)
    if not line:
        raise RuntimeError(f"{name}: no animation came out")
    unreal.log(f"HEARD {name}: {line.get_play_length():.2f} s")
    done += 1
unreal.log(f"HEARD_OK {done}")
