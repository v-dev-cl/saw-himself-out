"""Plays the start of a hunt and saves what the player sees to Saved/Night, including the text on screen.

Start the editor with -ExecCmds="py <path to this file>". It quits by itself when done.
"""
import os

import unreal

OUT = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "Night").replace("\\", "/")
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
unreal.SystemLibrary.execute_console_command(None, "sho.Start 3")  # The house on its own, with no menus and no story.
levels.load_level("/Game/Maps/House")
levels.editor_request_begin_play()
state = {"time": 0.0, "done": set(), "shots": 0, "hunt": None, "caught": None}


def place(pawn, x, y, yaw, pitch=0):
    """Plan position in metres, and a compass bearing."""
    pawn.set_actor_location(unreal.Vector(y * 100, x * 100, 90), False, True)
    pawn.get_controller().set_control_rotation(unreal.Rotator(pitch=pitch, yaw=yaw))


def shoot(world, name):
    unreal.SystemLibrary.execute_console_command(world, f'HighResShot 1280x720 filename="{OUT}/{name}.png"')
    unreal.log(f"NIGHT_SHOT {name}")


def once(name, when, action):
    if name not in state["done"] and when:
        state["done"].add(name)
        action()


def tick(delta):
    world = editor.get_game_world()
    pawn = world and unreal.GameplayStatics.get_player_pawn(world, 0)
    if not pawn:
        return
    state["time"] += delta
    t = state["time"]
    night = unreal.GameplayStatics.get_actor_of_class(world, unreal.NightDirector)

    once("setup", True, lambda: night.set_editor_property("evening_seconds", 9999.0))
    once("start", t > 2.5, lambda: shoot(world, "1_start"))
    once("porch", t > 3.5, lambda: place(pawn, 5.6, -0.9, 175, -4))
    once("rain", t > 6, lambda: shoot(world, "2_rain_from_porch"))
    weather = unreal.GameplayStatics.get_actor_of_class(world, unreal.WeatherActor)
    once("snow", t > 6.6, lambda: weather.set_weather(unreal.Weather.SNOW))
    once("snow2", t > 7.4, lambda: shoot(world, "2_snow_from_porch"))
    once("rain again", t > 8, lambda: weather.set_weather(unreal.Weather.RAIN))
    once("window", t > 8, lambda: place(pawn, 2.5, 1.0, 180, 2))
    once("rain2", t > 9, lambda: shoot(world, "3_rain_from_window"))
    television = next(a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ReceiverActor) if a.get_editor_property("needs_power"))
    once("tv", t > 10, lambda: (place(pawn, 2.6, 1.95, 90, -12), television.set_on(True)))
    once("tv2", t > 12.5, lambda: shoot(world, "3_television"))
    once("woods", t > 13, lambda: (television.set_on(False), place(pawn, 5.2, -12.5, 215, 0), pawn.set_flashlight(True)))
    once("woods2", t > 15.5, lambda: shoot(world, "3_woods"))
    once("cut", t > 16, lambda: (place(pawn, 5.75, 1.4, 0), night.set_editor_property("head_start_seconds", 3.2), night.cut_power()))
    tom = night.get_visitor()
    if tom and state["hunt"] is None:
        state["hunt"] = t
        pawn.set_flashlight(True)
    if state["hunt"] is not None and state["caught"] is None:
        for i in range(10):
            once(f"tom{i}", t > state["hunt"] + 0.8 + i * 0.7, lambda i=i: shoot(world, f"4_tom_{i}"))
        if night.get_phase() == unreal.NightPhase.CAUGHT:
            state["caught"] = t
    if state["caught"] is not None:
        once("caught", t > state["caught"] + 1.5, lambda: shoot(world, "5_caught"))
    if t > 46 or (state["caught"] is not None and t > state["caught"] + 3):
        unreal.unregister_slate_post_tick_callback(handle)
        unreal.log(f"NIGHT_DONE caught={state['caught'] is not None} after {t:.0f}s")
        unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
