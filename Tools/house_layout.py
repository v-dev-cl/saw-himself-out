"""The house as plain data. No Unreal needed, so it can be tested on its own.

Plan units are metres: x runs east, y runs north, z runs up from the floor.
See design.md for the drawing this follows.
"""
import json
import math
import os
from dataclasses import dataclass

WALL = 0.12
CEILING = 2.4
EAVES = 0.4
WIDTH, DEPTH = 12.0, 9.0
DOOR_HEIGHT = 2.05
LEAF_THICKNESS = 0.045
GROUND = -0.4  # The floor is raised, which leaves room for the crawlspace.


@dataclass(frozen=True)
class Box:
    name: str
    kind: str  # Picks the colour.
    x: tuple
    y: tuple
    z: tuple


@dataclass(frozen=True)
class Opening:
    centre: float  # Along the wall.
    width: float
    bottom: float = 0.0
    top: float = DOOR_HEIGHT
    glass: bool = False


@dataclass(frozen=True)
class Wall:
    name: str
    axis: str  # The direction it runs: "x" or "y".
    at: float  # Position on the other axis.
    start: float
    end: float
    openings: tuple = ()


@dataclass(frozen=True)
class Door:
    name: str
    wall: str
    centre: float
    width: float
    hinge: str  # "low" or "high" end of the opening.
    into: str  # The room it swings into.
    refusal: str = ""


@dataclass(frozen=True)
class Prop:
    """A model standing at a point. Facing is a compass bearing: 0 north, 90 east, 180 south, 270 west."""
    name: str
    model: str
    x: float
    y: float
    facing: float
    z: float = 0.0
    scale: float = 1.0
    solid: bool = True


@dataclass(frozen=True)
class Lamp:
    prop: Prop
    candelas: float
    colour: tuple
    bulb: tuple  # The bulb in the model's own space, in metres: right, back, up.
    bulb_size: float = 0.05
    reach: float = 7.0
    own_switch: bool = True
    on: bool = True
    shaded: bool = False  # A desk lamp's shade blocks its light. A bare bulb's socket doesn't matter.


@dataclass(frozen=True)
class Receiver:
    """A television or radio, named after its model in PROPS."""
    name: str
    sound: str
    needs_power: bool
    screen: str = ""
    candelas: float = 0.0
    glow: tuple = (0, 0, 0)  # Where the light sits in the model's own space: right, back, up.


@dataclass(frozen=True)
class Switch:
    name: str
    x: float
    y: float
    facing: float
    lamps: tuple


ROOMS = {
    "living": ((0.0, 5.0), (0.0, 5.0)),
    "kitchen": ((0.0, 5.0), (5.0, 9.0)),
    "hall": ((5.0, 6.5), (0.0, 7.5)),
    "utility": ((5.0, 6.5), (7.5, 9.0)),
    "dad": ((6.5, 12.0), (0.0, 4.5)),
    "bathroom": ((6.5, 12.0), (4.5, 6.3)),
    "ellen": ((6.5, 12.0), (6.3, 9.0)),
    "closet": ((10.2, 12.0), (3.7, 4.5)),
}


def window(centre, width=1.3, bottom=0.9, top=2.0):
    return Opening(centre, width, bottom, top, glass=True)


_h = WALL / 2
WALLS = (
    # Outside. The north and south walls own the corners.
    Wall("south", "x", 0.0, -_h, WIDTH + _h, (window(2.5, 1.8), Opening(5.75, 0.9), window(9.25))),
    Wall("north", "x", DEPTH, -_h, WIDTH + _h, (Opening(1.5, 0.9), window(3.6), window(9.25))),
    Wall("west", "y", 0.0, _h, DEPTH - _h, (window(2.5),)),
    Wall("east", "y", WIDTH, _h, DEPTH - _h, (window(2.0), window(5.4, 0.7, 1.4, 2.0))),
    # Inside.
    Wall("hall_west", "y", 5.0, _h, DEPTH - _h, (Opening(3.4, 1.2), Opening(6.7, 0.9))),
    Wall("hall_east", "y", 6.5, _h, DEPTH - _h, (Opening(2.6, 0.9), Opening(5.4, 0.8), Opening(6.92, 0.9))),
    Wall("living_kitchen", "x", 5.0, _h, 5.0 - _h, (Opening(2.5, 1.2),)),
    Wall("utility_front", "x", 7.5, 5.0 + _h, 6.5 - _h, (Opening(5.75, 0.8),)),
    Wall("dad_bathroom", "x", 4.5, 6.5 + _h, WIDTH - _h),
    Wall("bathroom_ellen", "x", 6.3, 6.5 + _h, WIDTH - _h),
    Wall("closet_front", "x", 3.7, 10.2 + _h, WIDTH - _h, (Opening(11.1, 0.8),)),
    Wall("closet_side", "y", 10.2, 3.7 - _h, 4.5 - _h),
)

DOORS = (
    Door("Front", "south", 5.75, 0.9, "high", "hall"),
    Door("Back", "north", 1.5, 0.9, "low", "kitchen", "The boxes. I'd have to move every one of them."),
    Door("Utility", "utility_front", 5.75, 0.8, "low", "utility"),
    Door("Dad", "hall_east", 2.6, 0.9, "low", "dad"),
    Door("Bathroom", "hall_east", 5.4, 0.8, "low", "bathroom"),
    Door("Ellen", "hall_east", 6.92, 0.9, "low", "ellen"),
    Door("Closet", "closet_front", 11.1, 0.8, "low", "dad"),
)

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "models.json"), encoding="utf-8") as _f:
    MODELS = json.load(_f)

PROPS = (
    # Living room. The sofa faces the television.
    Prop("Sofa", "Sofa_01", 0.62, 2.15, 90),
    Prop("SofaTable", "side_table_01", 0.36, 3.35, 90),
    Prop("CoffeeTable", "CoffeeTable_01", 1.68, 2.15, 90),
    Prop("Books", "book_encyclopedia_set_01", 1.55, 2.52, 75, z=0.523),
    Prop("TelevisionStand", "side_table_01", 4.68, 1.95, 270),
    Prop("Television", "Television_01", 4.68, 1.95, 270, z=0.551),
    Prop("PackingBox1", "cardboard_box_01", 3.15, 0.75, 20),
    Prop("PackingBox2", "cardboard_box_01", 3.75, 0.62, 95),
    Prop("PackingBox3", "cardboard_box_01", 3.45, 1.50, 330),
    # Kitchen. The stacked boxes are what blocks the back door.
    Prop("Fridge", "Fridge", 0.45, 5.50, 90),
    Prop("Stove", "electric_stove", 0.40, 6.15, 90),
    Prop("Cabinet", "painted_wooden_cabinet", 0.39, 7.10, 90),
    Prop("Counter", "Counter", 3.60, 8.58, 180),
    Prop("KitchenTable", "dining_table", 2.95, 7.00, 0, scale=0.84),
    Prop("ChairSouth", "dining_chair_02", 3.30, 6.08, 0),
    Prop("ChairWest", "dining_chair_02", 1.65, 7.05, 78),
    Prop("BoxStack1", "cardboard_box_01", 1.10, 8.64, 0),
    Prop("BoxStack2", "cardboard_box_01", 1.51, 8.64, 180),
    Prop("BoxStack3", "cardboard_box_01", 1.92, 8.64, 0),
    Prop("BoxStack4", "cardboard_box_01", 1.29, 8.65, 0, z=0.342),
    Prop("BoxStack5", "cardboard_box_01", 1.71, 8.63, 180, z=0.342),
    Prop("Broom", "plastic_broom", 4.71, 8.64, 180),
    Prop("KitchenTrash", "trashbag", 0.42, 8.14, 60),
    # Utility closet. The rug covers the crawlspace hatch.
    Prop("Washer", "Washer", 5.39, 8.63, 180),
    Prop("BreakerPanel", "power_box_01", 6.24, 8.62, 270, z=1.2),
    Prop("HatchRug", "HatchRug", 6.07, 7.95, 0, solid=False),
    # Dad's room.
    Prop("BedFrame", "old_bed_frame", 11.27, 1.18, 0),
    Prop("Nightstand", "ClassicNightstand_01", 10.36, 0.30, 0),
    Prop("AlarmClock", "alarm_clock_01", 10.55, 0.30, 0, z=0.70),
    Prop("DadsChair", "ArmChair_01", 8.00, 0.75, 40),
    Prop("Drawers", "drawer_cabinet", 8.60, 4.18, 180),
    Prop("Shelves", "Shelf_01", 6.70, 0.90, 90),
    # Bathroom.
    Prop("Bath", "Bath", 11.10, 4.95, 0),
    Prop("Toilet", "Toilet", 9.60, 5.90, 180),
    Prop("Sink", "Sink", 8.40, 6.01, 180),
    # Ellen's room.
    Prop("Mattress", "Mattress", 10.92, 8.29, 270),
    Prop("LampBox", "cardboard_box_01", 9.55, 8.55, 0),
    Prop("Radio", "boombox", 8.40, 8.80, 180),
    Prop("Suitcases", "vintage_suitcase", 9.75, 6.52, 0),
    Prop("RoomBox1", "cardboard_box_01", 6.90, 8.60, 0),
    Prop("RoomBox2", "cardboard_box_01", 7.32, 8.60, 180),
    Prop("RoomBox3", "cardboard_box_01", 7.10, 8.60, 0, z=0.342),
)

PORCH_PROPS = (
    Prop("DadsBoots", "rubber_boots", 6.75, -0.30, 170),
    Prop("TrashBag", "trashbag", 7.14, -0.42, 200),
    # Dad's car. Nobody has driven it since spring.
    Prop("DadsCar", "covered_car", 9.6, -6.9, 8, z=GROUND),
)

# Things that hang on a wall. They stop nobody.
_CLEAR_OF_TRIM = WALL / 2 + 0.03 + 0.0475 + 0.006
DECOR = (
    Prop("CurtainsLivingSouth", "CurtainsWide", 2.5, _CLEAR_OF_TRIM, 0, z=0.79, solid=False),
    Prop("CurtainsLivingWest", "Curtains", _CLEAR_OF_TRIM, 2.5, 90, z=0.79, solid=False),
    Prop("CurtainsDadSouth", "Curtains", 9.25, _CLEAR_OF_TRIM, 0, z=0.79, solid=False),
    Prop("CurtainsDadEast", "Curtains", WIDTH - _CLEAR_OF_TRIM, 2.0, 270, z=0.79, solid=False),
    Prop("CurtainsEllen", "Curtains", 9.25, DEPTH - _CLEAR_OF_TRIM, 180, z=0.79, solid=False),
    Prop("KitchenClock", "wall_clock", 4.910, 7.95, 270, z=1.66, solid=False),
    Prop("HallPicture", "hanging_picture_frame_02", 5.078, 1.45, 90, z=1.32, solid=False),
    Prop("HallPortrait", "hanging_picture_frame_03", 6.422, 4.10, 270, z=1.36, solid=False),
    Prop("LivingPicture", "hanging_picture_frame_03", 4.922, 1.35, 270, z=1.42, solid=False),
)

# Spare batteries, each on top of something. The last two cost the most nerve.
BATTERIES = (
    Prop("BatteriesLiving", "Batteries", 1.90, 1.75, 30, z=0.523, solid=False),
    Prop("BatteriesKitchen", "Batteries", 2.95, 8.42, 100, z=0.90, solid=False),
    Prop("BatteriesBathroom", "Batteries", 9.55, 6.11, 60, z=0.79, solid=False),
    Prop("BatteriesUtility", "Batteries", 5.33, 8.52, 15, z=0.915, solid=False),
)

@dataclass(frozen=True)
class Item:
    """Something the story can make usable, show or hide."""
    prop: Prop
    hidden: bool = False  # Only there once the story puts it there.
    upright: bool = False  # Turned from lying flat to hanging down.


# These are in PROPS and DECOR too, because they stand in the house like everything else.
STORY_PROPS = {"PackingBox1", "PackingBox2", "PackingBox3", "HatchRug", "Mattress", "HallPortrait", "Stove", "Washer", "Drawers", "Sink", "Suitcases", "Broom", "KitchenTrash"}
_SINK = 0.778  # The bottom of the kitchen sink.
ITEMS = (
    Item(Prop("Pot", "Pot", 0.52, 6.02, 40, z=0.826, solid=False), hidden=True),
    # He ate from the first one. Nobody says a word about it.
    Item(Prop("OtherBowl", "Bowl", 3.47, 8.60, 200, z=_SINK, solid=False)),
    Item(Prop("HerBowl", "Bowl", 3.70, 8.55, 130, z=_SINK, solid=False), hidden=True),
    Item(Prop("Thermostat", "Thermostat", 5.0785, 4.75, 90, z=1.38, solid=False)),
    Item(Prop("KeyHook", "KeyHook", 5.081, 0.76, 90, z=1.42, solid=False)),
    Item(Prop("KeyOnHook", "Key", 5.112, 0.76, 90, z=1.375, solid=False), hidden=True, upright=True),
    Item(Prop("KeyByHatch", "Key", 5.36, 7.74, 35, z=0.006, solid=False), hidden=True),
    Item(Prop("HatchOpen", "HatchOpen", 6.05, 7.96, 180, z=0.004, solid=False), hidden=True),
    Item(Prop("BrokenPane", "BrokenPane", 3.60, DEPTH, 0, z=0.90, solid=False), hidden=True),
    # All of it lies outside.
    Item(Prop("GlassShards", "GlassShards", 3.60, DEPTH + 0.16, 0, z=0.002, solid=False), hidden=True),
)
# Tape on every packed box, in the same place as its box. She tapes the last three herself, and somebody else tapes one of them again.
TAPED = ("BoxStack1", "BoxStack2", "BoxStack3", "BoxStack4", "BoxStack5", "RoomBox1", "RoomBox2", "RoomBox3")
TAPES = (("Tape1", "BoxTape"), ("Tape2", "BoxTape"), ("Tape3", "BoxTape"), ("TapeAgain", "BoxTapeAgain"))
# Invisible things to aim at: centre, and half its size.
PLACES = {
    "BoxPlace": ((1.85, 8.55, 0.62), (0.80, 0.34, 0.62)),  # In front of the boxes at the back door.
    "SinkPlace": ((3.60, 8.50, 0.95), (0.34, 0.26, 0.17)),  # Higher than the tap, which the counter's outline includes.
    "WindowPlace": ((3.60, 8.97, 1.45), (0.64, 0.10, 0.54)),
    "TrashPlace": ((7.02, -1.00, 0.25), (0.36, 0.36, 0.32)),  # On the porch, by the other bag.
}

# Places to film from: plan position, bearing, pitch and field of view.
CAMERAS = {
    "TitleCamera": ((3.0, -7.4, 0.7), 344, 6, 66),
    # Leaning over the sink, through the broken window.
    "GlassCamera": ((3.60, 8.92, 1.62), 2, -47, 78),
    # The morning after, if he gets her.
    "MorningDrive": ((3.2, -12.4, 1.15), 24, 3, 62),
    "MorningBed": ((8.05, 7.05, 1.45), 62, -16, 62),
    "MorningHook": ((5.62, 0.93, 1.46), 254, -4, 44),
    "MorningRug": ((5.72, 6.75, 1.60), 14, -44, 58),
}

RECEIVERS = (
    Receiver("Television", "TV_Static", True, "TelevisionScreen", 2.4, (-0.065, -0.75, 0.30)),
    # Runs on its own batteries, so it still works in a power cut. That is worth knowing.
    Receiver("Radio", "Radio_Static", False),
)

_out_face = _h + 0.02  # Where the siding ends.
OUTSIDE = (
    Box("Porch", "wood", (4.0, 7.5), (-2.0, -_h), (-0.15, 0)),
    Box("PorchStep", "wood", (4.8, 6.7), (-2.35, -2.0), (GROUND, -0.2)),
    Box("PorchRoof", "roof", (3.8, 7.7), (-2.2, -_h), (2.4, 2.5)),
    Box("PorchPostWest", "wood", (4.0, 4.12), (-2.0, -1.88), (0, 2.4)),
    Box("PorchPostEast", "wood", (7.38, 7.5), (-2.0, -1.88), (0, 2.4)),
    # The back porch, under the kitchen window and outside the blocked door.
    Box("BackPorch", "wood", (0.7, 5.0), (DEPTH + _out_face, 11.1), (-0.15, 0)),
    Box("BackStep", "wood", (2.2, 3.8), (11.1, 11.45), (GROUND, -0.2)),
    Box("GatePostWest", "wood", (3.7, 3.9), (-27, -26.8), (GROUND, 1.0)),
    Box("GatePostEast", "wood", (7.6, 7.8), (-27, -26.8), (GROUND, 1.0)),
)

WARM, DIM_WHITE, SODIUM = (1.0, 0.71, 0.42), (1.0, 0.86, 0.66), (1.0, 0.66, 0.34)
_SHADE = (0.025, 0.149, 0.80)
_CEILING_BULB = dict(z=CEILING - 0.166, solid=False)
_BARE = dict(bulb=(0, 0, 0.058), bulb_size=0.036, own_switch=False)
LAMPS = (
    Lamp(Prop("LivingLamp", "desk_lamp_arm_01", 0.40, 3.35, 270, z=0.551, solid=False), 26.0, WARM, _SHADE, shaded=True),
    Lamp(Prop("DadsLamp", "desk_lamp_arm_01", 10.23, 0.40, 180, z=0.70, solid=False), 20.0, WARM, _SHADE, on=False, shaded=True),
    Lamp(Prop("EllenLamp", "desk_lamp_arm_01", 9.55, 8.55, 0, z=0.342, solid=False), 20.0, WARM, _SHADE, reach=6.0, shaded=True),
    Lamp(Prop("HallLight", "BareBulb", 5.75, 4.3, 0, **_CEILING_BULB), 7.0, WARM, **_BARE),
    Lamp(Prop("KitchenLight", "BareBulb", 2.95, 7.0, 0, **_CEILING_BULB), 9.0, DIM_WHITE, **_BARE),
    Lamp(Prop("BathroomLight", "industrial_wall_lamp", 8.40, 6.16, 180, z=1.72, solid=False), 5.0, DIM_WHITE, (0, -0.10, 0.22), own_switch=False, reach=5.0),
    Lamp(Prop("PorchLight", "industrial_wall_lamp", 5.02, -0.14, 180, z=1.72, solid=False), 7.0, SODIUM, (0, -0.12, 0.22), own_switch=False, reach=9.0),
)

SWITCHES = (
    # Behind Dad's bedroom door. Nobody finds this one without being told.
    Switch("HallSwitch", 6.57, 1.92, 90, ("HallLight",)),
    Switch("KitchenSwitch", 4.93, 7.40, 270, ("KitchenLight",)),
    Switch("BathroomSwitch", 6.57, 5.98, 90, ("BathroomLight",)),
    Switch("PorchSwitch", 5.18, 0.07, 0, ("PorchLight",)),
)

# In the clear part of the living room, facing the hall.
PLAYER_START = (2.75, 3.4, 0.0)

# Where he looks for her, one or two spots in each room, and where he comes from.
HUNT_SPOTS = ((2.75, 2.6), (1.4, 4.4), (4.3, 5.6), (1.5, 7.9), (5.75, 1.3), (5.75, 5.9), (9.4, 2.4), (7.4, 3.4), (7.9, 5.2), (8.6, 7.5))
HATCH = (5.95, 7.98)

# The same, for when she runs outside.
YARD_SPOTS = ((5.75, -5.0), (0.5, -6.0), (13.5, -4.5), (-4.0, 4.5), (5.0, 13.0), (16.0, 6.0), (5.75, -14.0), (14.0, 13.5))


def prop_box(prop):
    """The space a model takes up, as a box lined up with the walls."""
    width, depth, height = (s * prop.scale for s in MODELS[prop.model]["size"])
    a = math.radians(prop.facing)
    # Facing north or south, the width runs east to west.
    half_x = (abs(width * math.cos(a)) + abs(depth * math.sin(a))) / 2
    half_y = (abs(width * math.sin(a)) + abs(depth * math.cos(a))) / 2
    return Box(prop.name, prop.model, (prop.x - half_x, prop.x + half_x), (prop.y - half_y, prop.y + half_y), (prop.z, prop.z + height))


FURNITURE = tuple(prop_box(p) for p in PROPS)


def wall_named(name):
    return next(w for w in WALLS if w.name == name)


# Thin layers over the walls: siding outside, tiles low down in the bathroom.
_out = _h + 0.01
_tile = _h + 0.005


def room_faces(room):
    """The inside faces of a room, as walls cut to its length."""
    faces = []
    for w in WALLS:
        across, along = (ROOMS[room][1], ROOMS[room][0]) if w.axis == "x" else (ROOMS[room][0], ROOMS[room][1])
        if w.at not in across:
            continue
        lo, hi = max(w.start, along[0] + _h), min(w.end, along[1] - _h)
        if hi - lo > 0.05:
            into = 1 if w.at == across[0] else -1
            faces.append((w, into, lo, hi, tuple(o for o in w.openings if lo < o.centre < hi)))
    return faces


def _finish(room, kind, thickness=0.004, height=CEILING, name=""):
    return tuple((Wall(f"{room}{name}_{w.name}", w.axis, w.at + into * (_h + thickness / 2), lo, hi, openings), kind, thickness, height)
                 for w, into, lo, hi, openings in room_faces(room))


SKINS = tuple((Wall(f"{w.name}_siding", w.axis, w.at + (_out if w.at > 0 else -_out), w.start, w.end, w.openings), "siding", 0.02, CEILING)
              for w in WALLS if w.name in ("north", "south", "east", "west")) + (
    (Wall("bath_tiles_west", "y", 6.5 + _tile, 4.5 + _h, 6.3 - _h, (Opening(5.4, 0.8),)), "tile", 0.01, 1.1),
    (Wall("bath_tiles_east", "y", WIDTH - _tile, 4.5 + _h, 6.3 - _h), "tile", 0.01, 1.1),
    (Wall("bath_tiles_south", "x", 4.5 + _tile, 6.5 + _h, WIDTH - _h), "tile", 0.01, 1.1),
    (Wall("bath_tiles_north", "x", 6.3 - _tile, 6.5 + _h, WIDTH - _h), "tile", 0.01, 1.1),
) + _finish("kitchen", "wall_kitchen") + _finish("bathroom", "wall_bath") + _finish("ellen", "wall_ellen") + tuple(
    skirting for room in ROOMS if room != "bathroom" for skirting in _finish(room, "trim", 0.012, 0.11, "_skirting"))

TILED_FLOORS = tuple(Box(f"TiledFloor_{room}", "tile_floor" if room == "bathroom" else "lino", *(tuple(v + s * _h for v, s in zip(r, (1, -1))) for r in ROOMS[room]), (0, 0.004))
                     for room in ("kitchen", "utility", "bathroom"))


def _wall_box(wall, name, kind, along, z, thickness=WALL):
    across = (wall.at - thickness / 2, wall.at + thickness / 2)
    x, y = (along, across) if wall.axis == "x" else (across, along)
    return Box(name, kind, x, y, z)


def trim_boxes(wall):
    """Wooden casing round every doorway and window, and bars across the glass."""
    boxes = []
    for i, o in enumerate(wall.openings):
        lo, hi, w = o.centre - o.width / 2, o.centre + o.width / 2, 0.06
        parts = [("low", (lo - w, lo), (max(o.bottom - w, 0), o.top + w)), ("high", (hi, hi + w), (max(o.bottom - w, 0), o.top + w)), ("top", (lo, hi), (o.top, o.top + w))]
        if o.glass:
            parts.append(("sill", (lo, hi), (o.bottom - w, o.bottom)))
        boxes += [_wall_box(wall, f"Trim_{wall.name}_{i}_{part}", "trim", along, z, WALL + 0.06) for part, along, z in parts]
        if o.glass:
            middle = (o.bottom + o.top) / 2
            boxes.append(_wall_box(wall, f"Trim_{wall.name}_{i}_bar", "trim", (lo, hi), (middle - 0.02, middle + 0.02), 0.05))
            boxes.append(_wall_box(wall, f"Trim_{wall.name}_{i}_post", "trim", (o.centre - 0.018, o.centre + 0.018), (o.bottom, o.top), 0.045))
    return boxes


def wall_boxes(wall, kind="wall", thickness=WALL, height=CEILING):
    """Splits a wall into solid boxes around its openings."""
    boxes, cursor = [], wall.start
    # The hole is a little bigger than the opening, so its edge stays out of sight behind the wooden frame.
    more = 0.01
    for i, o in enumerate(sorted(wall.openings, key=lambda o: o.centre)):
        lo, hi = o.centre - o.width / 2 - more, o.centre + o.width / 2 + more
        boxes.append(_wall_box(wall, f"Wall_{wall.name}_{i}", kind, (cursor, lo), (0, height), thickness))
        if o.top + more < height:
            boxes.append(_wall_box(wall, f"Wall_{wall.name}_{i}_over", kind, (lo, hi), (o.top + more, height), thickness))
        if o.bottom > 0:
            boxes.append(_wall_box(wall, f"Wall_{wall.name}_{i}_under", kind, (lo, hi), (0, min(o.bottom - more, height)), thickness))
        if o.glass and kind == "wall":
            boxes.append(_wall_box(wall, f"Window_{wall.name}_{i}", "glass", (lo + more, hi - more), (o.bottom, o.top), 0.02))
        cursor = hi
    boxes.append(_wall_box(wall, f"Wall_{wall.name}_end", kind, (cursor, wall.end), (0, height), thickness))
    return boxes


def shell_boxes():
    x, y = (-_h, WIDTH + _h), (-_h, DEPTH + _h)
    boxes = [
        Box("Floor", "floor", x, y, (-0.15, 0)),
        Box("Ceiling", "ceiling", x, y, (CEILING, CEILING + 0.15)),
        Box("Roof", "roof", (x[0] - EAVES, x[1] + EAVES), (y[0] - EAVES, y[1] + EAVES), (CEILING + 0.15, CEILING + 0.32)),
        # Closes the gap under the house so the crawlspace is dark.
        Box("SkirtSouth", "wood", (x[0] - 0.01, x[1] + 0.01), (-_h - 0.01, _h), (GROUND, -0.005)),  # Just proud of the floor, to hide its edge.
        Box("SkirtNorth", "wood", (x[0] - 0.01, x[1] + 0.01), (DEPTH - _h, DEPTH + _h + 0.01), (GROUND, -0.005)),
        Box("SkirtWest", "wood", (-_h - 0.01, _h), (_h, DEPTH - _h), (GROUND, -0.005)),
        Box("SkirtEast", "wood", (WIDTH - _h, WIDTH + _h + 0.01), (_h, DEPTH - _h), (GROUND, -0.005)),
    ]
    for wall in WALLS:
        boxes += wall_boxes(wall) + trim_boxes(wall)
    for wall, kind, thickness, height in SKINS:
        boxes += wall_boxes(wall, kind, thickness, height)
    return boxes + list(TILED_FLOORS)


def roofs():
    """Everywhere that is dry, as x and y ranges."""
    porch = next(b for b in OUTSIDE if b.name == "PorchRoof")
    edge = _h + EAVES
    return ((-edge, WIDTH + edge), (-edge, DEPTH + edge)), (porch.x, porch.y)


def _noise(x, y, seed=0):
    """Smooth bumps between -1 and 1, the same every time."""
    def corner(i, j):
        v = math.sin(i * 127.1 + j * 311.7 + seed * 74.7) * 43758.5453
        return (v - math.floor(v)) * 2 - 1
    i, j = math.floor(x), math.floor(y)
    u, v = x - i, y - j
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    return ((corner(i, j) * (1 - u) + corner(i + 1, j) * u) * (1 - v)
            + (corner(i, j + 1) * (1 - u) + corner(i + 1, j + 1) * u) * v)


def _outside(x, y, area):
    """Distance from a point to a rectangle."""
    (x0, x1), (y0, y1) = area
    return math.hypot(max(x0 - x, 0, x - x1), max(y0 - y, 0, y - y1))


def _ease(lo, hi, v):
    t = min(max((v - lo) / (hi - lo), 0), 1)
    return t * t * (3 - 2 * t)


DRIVE = ((4.0, 7.5), (-70.0, -2.4))
CAR_SPACE = ((8.0, 11.2), (-9.6, -4.2))
_LEVEL = (((-1.2, 13.2), (-3.0, 10.2)), DRIVE, CAR_SPACE)

# How far she can wander. Past this it is all trees.
YARD = ((-13.0, 25.0), (-24.0, 21.0))


def ground_height(x, y):
    """Level by the house and along the drive, then rougher, rising into the trees."""
    away = min(_outside(x, y, area) for area in _LEVEL)
    rough = _ease(0, 7, away)
    bumps = 0.22 * _noise(x / 6.5, y / 6.5) + 0.07 * _noise(x / 1.9, y / 1.9, 5)
    hill = 3.2 * _ease(16, 46, _outside(x, y, ((0, WIDTH), (0, DEPTH)))) * _ease(2, 14, away)
    return GROUND + rough * bumps + hill


@dataclass(frozen=True)
class Plant:
    model: str
    x: float
    y: float
    turn: float
    scale: float


def forest():
    """Every tree and plant. The same forest every time."""
    import random
    rng = random.Random(1014)
    house = ((0, WIDTH), (-2.4, DEPTH))
    plants, taken = [], {}

    def clear(x, y, gap, kind):
        """Keeps its distance from its own kind, and just off the trunk of anything else."""
        cells = [(i, j) for i in range(int((x - gap) // 4), int((x + gap) // 4) + 1) for j in range(int((y - gap) // 4), int((y + gap) // 4) + 1)]
        return all(math.hypot(x - a, y - b) >= (gap if k == kind else 0.6) for c in cells for a, b, k in taken.get(c, ()))

    def grow(models, tries, gap, near, far, scales, from_house, from_drive):
        for _ in range(tries):
            x, y = rng.uniform(-48, 60), rng.uniform(-58, 56)
            edge = _outside(x, y, YARD)
            if not near <= edge < far or _outside(x, y, house) < from_house or _outside(x, y, DRIVE) < from_drive or _outside(x, y, CAR_SPACE) < from_drive:
                continue
            if not clear(x, y, gap, models[0]):
                continue
            taken.setdefault((int(x // 4), int(y // 4)), []).append((x, y, models[0]))
            plants.append(Plant(rng.choice(models), round(x, 2), round(y, 2), round(rng.uniform(0, 360)), round(rng.uniform(*scales), 2)))

    # Trees she can walk between, then a wall of them behind. Those are flat pictures, too far away to tell.
    grow(("FirA", "FirA", "FirB"), 5200, 2.9, 0, 7, (0.95, 1.45), 4.2, 2.0)
    grow(("FirFarA", "FirFarB", "FirFarA"), 14000, 1.9, 7, 60, (1.1, 1.7), 4, 1.6)
    grow(("DeadTrunk",), 90, 2.4, 0, 3, (0.8, 1.1), 4.5, 1.6)
    grow(("Stump",), 120, 1.6, 0, 3, (0.6, 0.9), 4.0, 1.4)
    grow(("FirC",), 700, 1.5, 0, 5, (0.22, 0.60), 2.6, 1.0)
    grow(("Fern",), 1500, 1.2, 0, 4, (0.8, 1.3), 1.4, 0.9)
    grow(("Branches",), 260, 1.0, 0, 3, (0.8, 1.4), 1.6, 0.6)
    grow(("GrassPatch",), 5200, 0.8, 0, 3, (0.8, 1.5), 0.6, 0.25)
    # Cut back around the back porch, afterwards, so that the rest of the forest stays as it was.
    deck = next(b for b in OUTSIDE if b.name == "BackPorch")
    return [p for p in plants if _outside(p.x, p.y, (deck.x, (deck.y[0], deck.y[1] + 0.35))) > 0.55]


def all_boxes():
    return shell_boxes() + list(FURNITURE) + list(OUTSIDE)


def door_placement(door):
    """Hinge position, plus unit directions of the leaf when shut and when open."""
    wall = wall_named(door.wall)
    side = -1 if door.hinge == "low" else 1
    along = door.centre + side * door.width / 2
    room_x, room_y = ROOMS[door.into]
    if wall.axis == "x":
        hinge, shut = (along, wall.at), (-side, 0)
        opened = (0, 1 if sum(room_y) / 2 > wall.at else -1)
    else:
        hinge, shut = (wall.at, along), (0, -side)
        opened = (1 if sum(room_x) / 2 > wall.at else -1, 0)
    return hinge, shut, opened


def door_swing(door, steps=9):
    """Points along the leaf's outer edge as it opens, for checking what it hits."""
    import math
    (hx, hy), (sx, sy), (ox, oy) = door_placement(door)
    points = []
    for i in range(1, steps + 1):
        a = math.pi / 2 * i / steps
        dx, dy = sx * math.cos(a) + ox * math.sin(a), sy * math.cos(a) + oy * math.sin(a)
        points += [(hx + dx * door.width * r, hy + dy * door.width * r) for r in (0.35, 0.7, 1.0)]
    return points
