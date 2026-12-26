"""Builds /Game/Maps/House from house_layout.py. Run import_assets.py first, then this in a new editor session.

It replaces the whole level, so once the level is being edited by hand, stop using it.
"""
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import house_layout as house  # noqa: E402

LEVEL = "/Game/Maps/House"
SWITCH_HEIGHT = 1.15

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assets = unreal.EditorAssetLibrary
cube = unreal.load_asset("/Engine/BasicShapes/Cube")
loaded = {}


def to_unreal(x, y, z=0.0):
    """Plan metres to Unreal cm. North is +X and east is +Y, which keeps the plan unmirrored."""
    return unreal.Vector(y * 100, x * 100, z * 100)


def yaw_of(direction):
    dx, dy = direction
    return math.degrees(math.atan2(dx, dy))


def material(kind):
    if kind not in loaded:
        loaded[kind] = unreal.load_asset(f"/Game/Materials/MI_{kind}")
        if not loaded[kind]:
            raise RuntimeError(f"There is no material for {kind}")
    return loaded[kind]


def model(name):
    if name not in loaded:
        found = [a for a in (unreal.load_asset(p) for p in assets.list_assets(f"/Game/Models/{name}")) if isinstance(a, unreal.StaticMesh)]
        if len(found) != 1:
            raise RuntimeError(f"Expected one model called {name}, found {len(found)}")
        loaded[name] = found[0]
    mesh = loaded[name]
    # An import that stopped halfway leaves this on, and then the materials go missing in an exported game.
    if mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
        raise RuntimeError(f"{name} was only half imported. Run import_assets.py again.")
    return mesh


def spawn(cls, location, name, folder, rotation=None):
    actor = actors.spawn_actor_from_class(cls, location, rotation or unreal.Rotator())
    actor.set_actor_label(name)
    actor.set_folder_path(folder)
    # Labels don't exist in an exported game. Tags do, and the tests find things by them.
    actor.set_editor_property("tags", [name])
    return actor


def build_boxes():
    for folder, boxes in (("House", house.shell_boxes()), ("Outside", house.OUTSIDE)):
        for b in boxes:
            centre = [sum(axis) / 2 for axis in (b.x, b.y, b.z)]
            size = [axis[1] - axis[0] for axis in (b.x, b.y, b.z)]
            actor = spawn(unreal.StaticMeshActor, to_unreal(*centre), b.name, folder)
            actor.set_actor_scale3d(unreal.Vector(size[1], size[0], size[2]))
            mesh = actor.static_mesh_component
            mesh.set_static_mesh(cube)
            mesh.set_material(0, material(b.kind))
            if b.kind == "glass":
                mesh.set_cast_shadow(False)
                # You can see out of a window, and Tom can see in.
                mesh.set_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionResponseType.ECR_IGNORE)


def facing(bearing):
    """Models face east when unturned."""
    return unreal.Rotator(yaw=bearing - 90)


def build_item(p, folder, hidden=False, upright=False):
    turn = facing(p.facing)
    if upright:
        turn.roll = 90
    actor = spawn(unreal.StoryItem, to_unreal(p.x, p.y, p.z), p.name, folder, turn)
    actor.set_actor_scale3d(unreal.Vector(p.scale, p.scale, p.scale))
    actor.get_editor_property("body").set_static_mesh(model(p.model))
    actor.set_editor_property("starts_hidden", hidden)
    # Last, because this is what makes the actor measure its model.
    actor.set_editor_property("solid", p.solid)


def build_story():
    for item in house.ITEMS:
        build_item(item.prop, "Story", item.hidden, item.upright)
    (x, y, z), (wide, deep, high) = house.BOX_PLACE
    place = spawn(unreal.StoryItem, to_unreal(x, y, z), "BoxPlace", "Story")
    place.get_editor_property("aim_box").set_box_extent(unreal.Vector(deep * 100, wide * 100, high * 100))
    for name, (where, bearing, pitch, view) in house.CAMERAS.items():
        camera = spawn(unreal.CameraActor, to_unreal(*where), name, "Story", unreal.Rotator(pitch=pitch, yaw=bearing))
        lens = camera.camera_component
        lens.set_editor_property("field_of_view", view)
        lens.set_editor_property("constrain_aspect_ratio", False)

    # The interview room: a table, two chairs, a cup, and a light nobody has cleaned.
    x, y, z = house.INTERVIEW
    for name, kind, (w, d, h), (dx, dy, dz) in (("Floor", "lino", (4.2, 3.6, 0.1), (0, 0, -0.05)), ("Ceiling", "ceiling", (4.2, 3.6, 0.1), (0, 0, 2.65)),
                                                ("West", "wall_bath", (0.1, 3.6, 2.6), (-2.05, 0, 1.3)), ("East", "wall_bath", (0.1, 3.6, 2.6), (2.05, 0, 1.3)),
                                                ("North", "wall_bath", (4.2, 0.1, 2.6), (0, 1.75, 1.3)), ("South", "wall_bath", (4.2, 0.1, 2.6), (0, -1.75, 1.3)),
                                                ("SkirtNorth", "trim", (4.0, 0.02, 0.12), (0, 1.69, 0.06)), ("SkirtWest", "trim", (0.02, 3.4, 0.12), (-1.99, 0, 0.06))):
        actor = spawn(unreal.StaticMeshActor, to_unreal(x + dx, y + dy, z + dz), "Interview" + name, "Story")
        actor.set_actor_scale3d(unreal.Vector(d, w, h))
        actor.static_mesh_component.set_static_mesh(cube)
        actor.static_mesh_component.set_material(0, material(kind))
    top = house.MODELS["InterviewTable"]["top"][2]
    for name, kind, dx, dy, dz, turn in (("Table", "InterviewTable", -0.25, 0.25, 0, 0), ("ChairNear", "dining_chair_02", 0.02, -0.52, 0, 12), ("ChairFar", "dining_chair_02", -0.42, 0.98, 0, 171),
                                         ("Cup", "PaperCup", -0.10, 0.08, top, 0), ("Clock", "wall_clock", -0.9, 1.655, 1.75, 180)):
        actor = spawn(unreal.StaticMeshActor, to_unreal(x + dx, y + dy, z + dz), "Interview" + name, "Story", facing(turn))
        actor.static_mesh_component.set_static_mesh(model(kind))
    lamp = spawn(unreal.PointLight, to_unreal(x - 0.25, y + 0.25, z + 2.35), "InterviewLight", "Story")
    light = lamp.point_light_component
    light.set_mobility(unreal.ComponentMobility.MOVABLE)
    light.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    light.set_editor_property("intensity", 9.0)
    light.set_editor_property("attenuation_radius", 700)
    light.set_editor_property("source_length", 60)
    light.set_editor_property("source_radius", 3)
    light.set_editor_property("light_color", unreal.Color(r=226, g=255, b=228))
    spawn(unreal.StoryDirector, to_unreal(6, 4.5, 1), "StoryDirector", "Story")


def build_props():
    receivers = {r.name for r in house.RECEIVERS}
    for folder, props in (("Furniture", house.PROPS), ("Furniture", house.DECOR), ("Outside", house.PORCH_PROPS)):
        for p in props:
            if p.name in receivers:
                continue
            if p.name in house.STORY_PROPS:
                build_item(p, "Furniture")
                continue
            actor = spawn(unreal.StaticMeshActor, to_unreal(p.x, p.y, p.z), p.name, folder, facing(p.facing))
            actor.set_actor_scale3d(unreal.Vector(p.scale, p.scale, p.scale))
            mesh = actor.static_mesh_component
            mesh.set_static_mesh(model(p.model))
            if not p.solid:
                mesh.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)


def build_receivers():
    for r in house.RECEIVERS:
        p = next(p for p in house.PROPS if p.name == r.name)
        actor = spawn(unreal.ReceiverActor, to_unreal(p.x, p.y, p.z), p.name, "Furniture", facing(p.facing))
        actor.get_editor_property("body").set_static_mesh(model(p.model))
        actor.set_editor_property("sound", unreal.load_asset(f"/Game/Audio/{r.sound}"))
        actor.set_editor_property("needs_power", r.needs_power)
        actor.set_editor_property("glow_strength", r.candelas)
        right, back, up = r.glow
        actor.get_editor_property("glow").set_relative_location(unreal.Vector(right * 100, -back * 100, up * 100), False, False)
        if r.screen:
            screen = actor.get_editor_property("screen")
            screen.set_static_mesh(model(r.screen))
            screen.set_material(0, unreal.load_asset("/Game/Materials/M_Static"))
    for p in house.BATTERIES:
        actor = spawn(unreal.BatteryPickup, to_unreal(p.x, p.y, p.z), p.name, "Furniture", facing(p.facing))
        actor.get_editor_property("body").set_static_mesh(model(p.model))


def build_forest():
    ground = spawn(unreal.StaticMeshActor, unreal.Vector(), "Ground", "Outside")
    ground.static_mesh_component.set_static_mesh(model("Terrain"))
    kinds = {}
    for plant in house.forest():
        kinds.setdefault(plant.model, []).append(plant)
    for kind, plants in kinds.items():
        actor = spawn(unreal.PlantsActor, unreal.Vector(), kind, "Forest")
        bunch, trunks = actor.get_editor_property("plants"), actor.get_editor_property("trunks")
        bunch.set_static_mesh(model(kind))
        places, solid = [], []
        for p in plants:
            # A little below ground, so no roots hang in the air on a slope.
            sink = 0.0 if kind in ("Fern", "GrassPatch", "Branches") else 0.06
            where = to_unreal(p.x, p.y, house.ground_height(p.x, p.y) - sink)
            places.append(unreal.Transform(where, unreal.Rotator(yaw=p.turn), unreal.Vector(p.scale, p.scale, p.scale)))
            if kind in ("FirA", "FirB"):
                solid.append(unreal.Transform(where + unreal.Vector(0, 0, 150), unreal.Rotator(), unreal.Vector(0.26 * p.scale, 0.26 * p.scale, 3.4)))
            elif kind == "Stump":
                solid.append(unreal.Transform(where, unreal.Rotator(), unreal.Vector(0.75 * p.scale, 0.75 * p.scale, 0.7 * p.scale)))
        bunch.add_instances(places, False, True)
        if solid:
            trunks.add_instances(solid, False, True)
        if kind.startswith("FirFar"):
            bunch.set_cast_shadow(False)
        if kind in ("Fern", "GrassPatch", "Branches"):
            bunch.set_cull_distances(1500, 2200)
            bunch.set_cast_shadow(kind != "GrassPatch")


def build_doors():
    for d in house.DOORS:
        hinge, shut, opened = house.door_placement(d)
        turn = (yaw_of(opened) - yaw_of(shut) + 180) % 360 - 180
        door = spawn(unreal.DoorActor, to_unreal(*hinge), f"Door_{d.name}", "Doors", unreal.Rotator(yaw=yaw_of(shut)))
        door.set_editor_property("leaf_mesh", model("Door"))
        door.set_editor_property("width", d.width * 100 - 1)
        door.set_editor_property("height", house.DOOR_HEIGHT * 100 - 1)
        door.set_editor_property("open_angle", turn)
        door.set_editor_property("refuses", bool(d.refusal))
        door.set_editor_property("refusal_text", d.refusal)
        door.set_editor_property("has_lock", d.name == "Bathroom")


def build_lamps():
    made = {}
    for lamp in house.LAMPS:
        p = lamp.prop
        actor = spawn(unreal.LampActor, to_unreal(p.x, p.y, p.z), p.name, "Lamps", facing(p.facing))
        actor.set_actor_scale3d(unreal.Vector(p.scale, p.scale, p.scale))
        actor.set_editor_property("switched_on", lamp.on)
        actor.set_editor_property("has_own_switch", lamp.own_switch)
        body, bulb, light = (actor.get_editor_property(n) for n in ("body", "bulb", "light"))
        body.set_static_mesh(model(p.model))
        # Blender's "back" is Unreal's -Y.
        right, back, up = lamp.bulb
        where = unreal.Vector(right * 100, -back * 100, up * 100)
        bulb.set_relative_location(where, False, False)
        bulb.set_relative_scale3d(unreal.Vector(lamp.bulb_size, lamp.bulb_size, lamp.bulb_size))
        bulb.set_material(0, material("BulbCold" if lamp.colour == house.DIM_WHITE else "BulbWarm"))
        # Under a shade, the light comes from near its opening.
        light.set_relative_location(where + (unreal.Vector(0, -5, -6.5) if lamp.shaded else unreal.Vector()), False, False)
        # Real lamps throw real shadows of their own shade.
        body.set_cast_shadow(lamp.shaded)
        light.set_editor_property("source_radius", 1.6 if lamp.shaded else 2.5)
        light.set_editor_property("intensity", lamp.candelas)
        light.set_editor_property("attenuation_radius", lamp.reach * 100)
        r, g, b = (int(channel * 255) for channel in lamp.colour)
        light.set_editor_property("light_color", unreal.Color(r=r, g=g, b=b))
        made[p.name] = actor
    for s in house.SWITCHES:
        actor = spawn(unreal.LightSwitchActor, to_unreal(s.x, s.y, SWITCH_HEIGHT), s.name, "Lamps", facing(s.facing))
        actor.get_editor_property("plate").set_static_mesh(model("LightSwitch"))
        actor.set_editor_property("lamps", [made[name] for name in s.lamps])


def build_sky():
    moon = spawn(unreal.DirectionalLight, to_unreal(6, 4, 8), "Moon", "Sky", unreal.Rotator(pitch=-32, yaw=-50))
    m = moon.get_component_by_class(unreal.DirectionalLightComponent)
    m.set_mobility(unreal.ComponentMobility.MOVABLE)
    m.set_editor_property("intensity", 3.0)
    m.set_editor_property("light_color", unreal.Color(r=150, g=180, b=255))

    # The faint glow of a clouded sky, so the woods have a shape. Indoors, Lumen only lets it in through the windows.
    glow = spawn(unreal.SkyLight, to_unreal(6, 4, 9), "SkyGlow", "Sky").get_component_by_class(unreal.SkyLightComponent)
    glow.set_mobility(unreal.ComponentMobility.MOVABLE)
    glow.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    glow.set_cubemap(unreal.load_asset("/Engine/EngineResources/GrayLightTextureCube"))
    glow.set_editor_property("intensity", 0.12)
    glow.set_editor_property("light_color", unreal.Color(r=140, g=175, b=255))

    fog = spawn(unreal.ExponentialHeightFog, to_unreal(6, -10, 0), "NightFog", "Sky")
    f = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
    f.set_editor_property("fog_density", 0.05)
    f.set_editor_property("enable_volumetric_fog", True)
    # Just enough to tell the sky from the ground.
    f.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.006, 0.009, 0.014))

    weather = spawn(unreal.WeatherActor, unreal.Vector(), "Weather", "Sky")
    weather.set_editor_property("roofs", [
        unreal.Box2D(unreal.Vector2D(y[0] * 100, x[0] * 100), unreal.Vector2D(y[1] * 100, x[1] * 100)) for x, y in house.roofs()])
    (x0, x1), (y0, y1) = house.YARD
    weather.set_editor_property("area", unreal.Box2D(unreal.Vector2D(y0 * 100 - 300, x0 * 100 - 300), unreal.Vector2D(y1 * 100 + 300, x1 * 100 + 300)))
    weather.set_editor_property("drops", 15000)
    weather.set_weather(unreal.Weather.RAIN)

    # Fixed exposure. Automatic exposure would brighten the dark, which defeats the point.
    volume = spawn(unreal.PostProcessVolume, to_unreal(6, 4, 1), "Exposure", "Sky")
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                        ("auto_exposure_apply_physical_camera_exposure", False), ("auto_exposure_bias", 1.35),
                        # A cheap camcorder's eye: a little soft, a little noisy, tired colours.
                        ("vignette_intensity", 0.55), ("film_grain_intensity", 0.55), ("film_grain_intensity_shadows", 1.3),
                        ("scene_fringe_intensity", 0.35), ("bloom_intensity", 0.9), ("bloom_threshold", -1.0),
                        ("color_saturation", unreal.Vector4(0.84, 0.86, 0.84, 1.0)), ("color_contrast", unreal.Vector4(1.06, 1.06, 1.06, 1.0)),
                        ("color_gain_shadows", unreal.Vector4(0.94, 1.0, 1.04, 1.0)),
                        ("motion_blur_amount", 0.28), ("motion_blur_max", 3.0),
                        ("lumen_scene_detail", 2.0)):
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)


def build_night():
    (x0, x1), (y0, y1) = house.YARD
    middle = to_unreal((x0 + x1) / 2, (y0 + y1) / 2, 0.4)
    bounds = spawn(unreal.NavMeshBoundsVolume, middle, "WhereTomCanWalk", "Night")
    # A new volume is 2 m on each side.
    bounds.set_actor_scale3d(unreal.Vector((y1 - y0) / 2, (x1 - x0) / 2, 1.8))
    for i, (x, y) in enumerate(house.HUNT_SPOTS):
        spawn(unreal.TargetPoint, to_unreal(x, y, 0.9), f"HuntSpot{i + 1}", "Night").set_editor_property("tags", ["Room"])
    for i, (x, y) in enumerate(house.YARD_SPOTS):
        spawn(unreal.TargetPoint, to_unreal(x, y, house.ground_height(x, y) + 0.9), f"YardSpot{i + 1}", "Night").set_editor_property("tags", ["Yard"])
    hatch = spawn(unreal.TargetPoint, to_unreal(*house.HATCH), "Hatch", "Night", unreal.Rotator(yaw=180))
    hatch.set_editor_property("tags", ["Hatch"])
    night = spawn(unreal.NightDirector, to_unreal(6, 4.5, 1), "NightDirector", "Night")
    night.set_editor_property("yard", unreal.Box2D(unreal.Vector2D(y0 * 100, x0 * 100), unreal.Vector2D(y1 * 100, x1 * 100)))
    x, y, z = house.PLAYER_START
    spawn(unreal.PlayerStart, to_unreal(x, y, z + 0.9), "PlayerStart", "Night", unreal.Rotator(yaw=90))


def main():
    if assets.does_asset_exist(LEVEL):
        levels.load_level(LEVEL)
        actors.destroy_actors([a for a in actors.get_all_level_actors() if not isinstance(a, unreal.WorldSettings)])
    else:
        levels.new_level(LEVEL)
    for step in (build_boxes, build_props, build_receivers, build_forest, build_doors, build_lamps, build_sky, build_night, build_story):
        step()
    if not levels.save_current_level():
        raise RuntimeError("The level did not save.")
    unreal.log(f"HOUSE_OK actors={len(actors.get_all_level_actors())} props={len(house.PROPS)} lamps={len(house.LAMPS)} doors={len(house.DOORS)}")


main()
