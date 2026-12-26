"""Saves a picture of each room to Saved/Views, for checking the house without playing it.

Uses the editor's own view. A scene capture would be simpler, but it leaves out most of the bounced light.
Start the editor with -ExecCmds="py <path to this file>". It quits by itself when done. SHO_VIEWS picks views by name.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from views import VIEWS  # noqa: E402

OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Views").replace("\\", "/")
wanted = [n for n in os.environ.get("SHO_VIEWS", "").split(",") if n]
views = [v for v in VIEWS if not wanted or v[0] in wanted]
SETTLE, SAVE = 2.6, 0.7  # Seconds for the lighting to settle, and to write the picture.

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels.load_level("/Game/Maps/House")
levels.editor_set_game_view(True)
state = {"view": 0, "time": -2.0, "shot": False}


def tick(delta):
    state["time"] += delta
    if state["view"] >= len(views):
        if state["time"] > 1.0:
            unreal.unregister_slate_post_tick_callback(handle)
            unreal.SystemLibrary.quit_editor()
        return
    name, (x, y, z), pitch, yaw = views[state["view"]]
    editor.set_level_viewport_camera_info(unreal.Vector(y * 100, x * 100, z * 100), unreal.Rotator(pitch=pitch, yaw=yaw))
    if state["time"] > SETTLE and not state["shot"]:
        state["shot"] = True
        unreal.SystemLibrary.execute_console_command(editor.get_editor_world(), f'HighResShot 1280x720 filename="{OUT}/{name}.png"')
        unreal.log(f"VIEW_SAVED {name}")
    if state["time"] > SETTLE + SAVE:
        state.update(view=state["view"] + 1, time=0.0, shot=False)


handle = unreal.register_slate_post_tick_callback(tick)
