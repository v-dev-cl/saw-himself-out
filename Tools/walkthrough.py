"""Plays the house with the real player: opens every door, enters every room, tries the blocked door.

Start the editor with -ExecCmds="py <path to this file>". It logs WALK_OK or WALK_FAILED and quits.
"""
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import house_layout as house  # noqa: E402

GO, USE, REFUSED = "go", "use", "refused"
ROUTE = (
    (GO, 3.2, 3.4), (GO, 5.75, 3.4), (GO, 5.75, 2.6),
    (USE, "Dad"), (GO, 7.4, 2.6), (GO, 9.0, 2.9), (GO, 11.1, 2.8),
    (USE, "Closet"), (GO, 11.1, 4.1), (GO, 11.1, 2.8), (GO, 9.0, 2.9), (GO, 7.4, 2.6), (GO, 5.75, 2.6),
    (GO, 5.75, 5.4), (USE, "Bathroom"), (GO, 7.6, 5.4), (GO, 5.75, 5.4),
    (GO, 5.75, 6.4), (USE, "Utility"), (GO, 5.85, 7.0), (GO, 5.9, 8.0), (GO, 5.85, 7.0),
    (USE, "Ellen"), (GO, 5.75, 6.92), (GO, 7.7, 7.0), (GO, 5.75, 6.92),
    (GO, 4.4, 6.7), (GO, 4.4, 7.93), (GO, 1.5, 7.93), (REFUSED, "Back"),
    (GO, 4.4, 7.93), (GO, 4.4, 5.45), (GO, 2.5, 5.45), (GO, 2.75, 3.6), (GO, 5.75, 3.4), (GO, 5.75, 1.5),
    (USE, "Front"), (GO, 5.75, -1.2),
)
STEP_LIMIT = 6.0  # Seconds before a step counts as stuck.

editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
unreal.SystemLibrary.execute_console_command(None, "sho.Start 3")  # The house on its own, with no menus and no story.
levels.load_level("/Game/Maps/House")
levels.editor_request_begin_play()
state = {"step": 0, "time": 0.0, "used": False, "waiting": 0.0, "rooms": set(), "calm": False}


def finish(problem=None):
    unreal.unregister_slate_post_tick_callback(handle)
    missed = set(house.ROOMS) - state["rooms"]
    if not problem and missed:
        problem = f"never entered {sorted(missed)}"
    unreal.log(f"WALK_FAILED {problem}" if problem else f"WALK_OK rooms={len(state['rooms'])} doors={len(house.DOORS)}")
    unreal.SystemLibrary.quit_editor()


def next_step():
    state.update(step=state["step"] + 1, time=0.0, used=False)


def tick(delta):
    world = editor.get_game_world()
    pawn = world and unreal.GameplayStatics.get_player_pawn(world, 0)
    if not pawn:
        state["waiting"] += delta
        if state["waiting"] > 30:
            finish("the game never started")
        return
    if state["step"] >= len(ROUTE):
        return finish()

    if not state["calm"]:
        # Nothing should interrupt the tour.
        unreal.GameplayStatics.get_actor_of_class(world, unreal.NightDirector).set_editor_property("evening_seconds", 9999.0)
        state["calm"] = True

    here = pawn.get_actor_location()
    x, y = here.y / 100, here.x / 100
    state["rooms"] |= {r for r, (rx, ry) in house.ROOMS.items() if rx[0] < x < rx[1] and ry[0] < y < ry[1]}
    state["time"] += delta
    step = ROUTE[state["step"]]
    if state["time"] > STEP_LIMIT:
        return finish(f"stuck at step {state['step']} {step}, standing at ({x:.2f}, {y:.2f})")

    controller = pawn.get_controller()
    if step[0] == GO:
        dx, dy = step[1] - x, step[2] - y
        if math.hypot(dx, dy) < 0.08:
            return next_step()
        controller.set_control_rotation(unreal.Rotator(yaw=math.degrees(math.atan2(dx, dy))))
        pawn.add_movement_input(unreal.Vector(dy, dx, 0).normal(), min(1.0, math.hypot(dx, dy) * 4))
        return

    # Look at the middle of the leaf, above the furniture, and use it.
    data = next(d for d in house.DOORS if d.name == step[1])
    door = next(d for d in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.DoorActor) if d.get_actor_label() == f"Door_{step[1]}")
    (hx, hy), (sx, sy), _ = house.door_placement(data)
    aim = unreal.Vector((hy + sy * data.width / 2) * 100, (hx + sx * data.width / 2) * 100, 145)
    eyes = unreal.GameplayStatics.get_player_camera_manager(world, 0).get_camera_location()
    controller.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(eyes, aim))
    if state["time"] < 0.4:
        return  # Give the view time to turn.
    if not state["used"]:
        state["used"] = True
        if not pawn.get_component_by_class(unreal.InteractionComponent).try_interact():
            return finish(f"couldn't use the {step[1]} door from ({x:.2f}, {y:.2f})")
    if step[0] == USE and door.get_open_amount() >= 1.0:
        next_step()
    elif step[0] == REFUSED and state["time"] > 1.5:
        if door.get_open_amount() > 0:
            return finish(f"the {step[1]} door opened, but it should be blocked")
        next_step()


handle = unreal.register_slate_post_tick_callback(tick)
