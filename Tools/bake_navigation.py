"""Works out where Tom can walk, checks he can reach every room, and saves it in the level.

Run it after build_house.py. Start the editor with -ExecCmds="py <path to this file>". It quits by itself.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import house_layout as house  # noqa: E402

LIMIT = 45.0
navigation = unreal.NavigationSystemV1
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
levels.load_level("/Game/Maps/House")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
state = {"time": 0.0, "started": False}


def on_floor(x, y):
    outside = (x, y) in house.YARD_SPOTS
    height = house.ground_height(x, y) * 100 if outside else 0
    return navigation.project_point_to_navigation(world, unreal.Vector(y * 100, x * 100, height + 5), None, None, unreal.Vector(25, 25, 40))


def problems():
    start = on_floor(*house.HATCH)
    if not start:
        return ["the hatch"]
    missing = []
    for spot in house.HUNT_SPOTS + house.YARD_SPOTS:
        end = on_floor(*spot)
        path = end and navigation.find_path_to_location_synchronously(world, start, end)
        if not path or not path.is_valid() or path.is_partial():
            missing.append(spot)
    return missing


def finish(message):
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.log(message)
    unreal.SystemLibrary.quit_editor()


def tick(delta):
    state["time"] += delta
    meshes = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.RecastNavMesh)
    if not meshes:
        if state["time"] > LIMIT:
            finish("NAV_FAILED there is no navigation in the level")
        return
    if not state["started"] and state["time"] > 1.5:
        state["started"] = True
        meshes[0].set_editor_property("agent_radius", 26.0)
        meshes[0].set_editor_property("agent_height", 180.0)
        unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
        return
    if not state["started"] or navigation.is_navigation_being_built_or_locked(world):
        return
    missing = problems()
    if not missing:
        saved = levels.save_current_level()
        finish(f"NAV_OK every spot is reachable, saved={saved}, after {state['time']:.0f}s")
    elif state["time"] > LIMIT:
        finish(f"NAV_FAILED Tom can't reach {missing}")


handle = unreal.register_slate_post_tick_callback(tick)
