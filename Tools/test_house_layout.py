"""Run with: python -m unittest discover -s Tools"""
import itertools
import unittest
from collections import deque

import house_layout as h

STEP = 0.05
PLAYER_RADIUS = 0.28  # Matches AEllenCharacter's capsule.


def overlap(a, b, slack=0.001):
    return min(a[1], b[1]) - max(a[0], b[0]) > slack


def blocks_player(box):
    return overlap(box.z, (0.3, 1.68))  # Above step height, below head height.


def open_leaf(door):
    (hx, hy), _, (dx, dy) = h.door_placement(door)
    half = h.LEAF_THICKNESS / 2
    x = sorted((hx, hx + dx * door.width)) if dx else (hx - half, hx + half)
    y = sorted((hy, hy + dy * door.width)) if dy else (hy - half, hy + half)
    return h.Box(f"Leaf_{door.name}", "", tuple(x), tuple(y), (0, h.DOOR_HEIGHT))


def solids_with_doors_open():
    solids = [b for b in h.shell_boxes() + list(h.FURNITURE) if blocks_player(b)]
    solids += [open_leaf(d) for d in h.DOORS if not d.refusal]
    # The back door stays shut and the front door is where the house ends.
    solids.append(h.Box("BackDoor", "", (1.05, 1.95), (8.95, 9.05), (0, 2)))
    solids.append(h.Box("FrontDoor", "", (5.3, 6.2), (-0.05, 0.05), (0, 2)))
    return solids


def walkable(starts, x_range, y_range):
    """Every spot a player-sized circle can reach from the starts without leaving the given area."""
    solids = [b for b in solids_with_doors_open() if overlap(b.x, (x_range[0] - 1, x_range[1] + 1)) and overlap(b.y, (y_range[0] - 1, y_range[1] + 1))]

    def free(x, y):
        if not (x_range[0] < x < x_range[1] and y_range[0] < y < y_range[1]):
            return False
        return all(
            max(b.x[0] - x, 0, x - b.x[1]) ** 2 + max(b.y[0] - y, 0, y - b.y[1]) ** 2 >= PLAYER_RADIUS ** 2 for b in solids)

    cells = [(round(x / STEP), round(y / STEP)) for x, y in starts]
    seen = {c for c in cells if free(c[0] * STEP, c[1] * STEP)}
    queue = deque(seen)
    while queue:
        cx, cy = queue.popleft()
        for n in ((cx + 1, cy), (cx - 1, cy), (cx, cy + 1), (cx, cy - 1)):
            if n not in seen and free(n[0] * STEP, n[1] * STEP):
                seen.add(n)
                queue.append(n)
    return [(x * STEP, y * STEP) for x, y in seen]


class HouseLayout(unittest.TestCase):
    def test_boxes_have_volume_and_unique_names(self):
        boxes = h.all_boxes()
        self.assertEqual(len(boxes), len({b.name for b in boxes}))
        for b in boxes:
            for lo, hi in (b.x, b.y, b.z):
                self.assertGreater(hi, lo, b.name)

    def test_openings_fit_their_walls_without_overlapping(self):
        for wall in h.WALLS:
            edges = [(o.centre - o.width / 2, o.centre + o.width / 2) for o in wall.openings]
            for lo, hi in edges:
                self.assertGreater(lo, wall.start, wall.name)
                self.assertLess(hi, wall.end, wall.name)
            for a, b in itertools.combinations(edges, 2):
                self.assertFalse(overlap(a, b), wall.name)

    def test_every_door_fills_an_opening(self):
        for d in h.DOORS:
            match = [o for o in h.wall_named(d.wall).openings if (o.centre, o.width) == (d.centre, d.width)]
            self.assertEqual(len(match), 1, d.name)
            self.assertFalse(match[0].glass, d.name)

    def test_crossing_walls_do_not_cut_through_openings(self):
        for wall in h.WALLS:
            for o in wall.openings:
                along = (o.centre - o.width / 2, o.centre + o.width / 2)
                hole = h._wall_box(wall, "hole", "", along, (o.bottom, o.top))
                for other in h.WALLS:
                    if other is wall:
                        continue
                    for b in h.wall_boxes(other):
                        hit = overlap(hole.x, b.x) and overlap(hole.y, b.y) and overlap(hole.z, b.z)
                        self.assertFalse(hit, f"{b.name} is inside an opening of {wall.name}")

    def test_doors_swing_clear(self):
        solids = [b for b in h.shell_boxes() + list(h.FURNITURE) if overlap(b.z, (0.05, 2.0))]
        for d in h.DOORS:
            if d.refusal:
                continue  # Blocked on purpose.
            for x, y in h.door_swing(d):
                for b in solids:
                    inside = b.x[0] < x < b.x[1] and b.y[0] < y < b.y[1]
                    self.assertFalse(inside, f"{d.name} door hits {b.name}")

    def test_blocked_door_really_is_blocked(self):
        for d in (d for d in h.DOORS if d.refusal):
            hits = {b.name for x, y in h.door_swing(d) for b in h.FURNITURE if b.x[0] < x < b.x[1] and b.y[0] < y < b.y[1]}
            self.assertTrue(hits, d.name)

    def test_furniture_stays_clear_of_walls_and_each_other(self):
        for a, b in itertools.combinations(h.FURNITURE, 2):
            hit = overlap(a.x, b.x, 0.01) and overlap(a.y, b.y, 0.01) and overlap(a.z, b.z, 0.01)
            self.assertFalse(hit, f"{a.name} overlaps {b.name}")
        for b in h.FURNITURE:
            self.assertLess(b.z[1], h.CEILING, f"{b.name} goes through the ceiling")
            for wall in (w for w in h.shell_boxes() if "_skirting_" not in w.name):  # Furniture stands in front of those.
                hit = overlap(b.x, wall.x, 0.01) and overlap(b.y, wall.y, 0.01) and overlap(b.z, wall.z, 0.01)
                self.assertFalse(hit, f"{b.name} is inside {wall.name}")

    def test_no_two_surfaces_share_a_place(self):
        """Two different materials in exactly the same place flicker as the player moves."""
        faces, boxes = {}, h.shell_boxes() + list(h.OUTSIDE)

        def covered(axis, side, at, along):
            """Whether something else hides the middle of the shared part."""
            point = [sum(s) / 2 for s in along]
            point.insert(axis, at + (0.001 if side else -0.001))
            return any(all(s[0] < v < s[1] for s, v in zip((b.x, b.y, b.z), point)) for b in boxes)

        for b in boxes:
            for axis, (span, others) in enumerate(((b.x, (b.y, b.z)), (b.y, (b.x, b.z)), (b.z, (b.x, b.y)))):
                for side in (0, 1):
                    faces.setdefault((axis, side, round(span[side], 4)), []).append((b, others))
        for (axis, side, at), same in faces.items():
            if axis == 2 and side == 0 and at < 0.001:
                continue  # Undersides at floor level, which nobody can look at.
            for (a, (a1, a2)), (b, (b1, b2)) in itertools.combinations(same, 2):
                shared = [(max(s[0], o[0]), min(s[1], o[1])) for s, o in ((a1, b1), (a2, b2))]
                if a.kind != b.kind and all(hi - lo > 0.003 for lo, hi in shared) and not covered(axis, side, at, shared):
                    self.fail(f"{a.name} ({a.kind}) and {b.name} ({b.kind}) share a surface")

    def test_things_on_walls_do_not_cut_into_furniture(self):
        for d in (h.prop_box(p) for p in h.DECOR):
            for b in h.FURNITURE:
                hit = overlap(d.x, b.x, 0.01) and overlap(d.y, b.y, 0.01) and overlap(d.z, b.z, 0.01)
                self.assertFalse(hit, f"{d.name} cuts into {b.name}")
            against = [w for w in h.shell_boxes() if overlap(d.x, w.x, -0.08) and overlap(d.y, w.y, -0.08) and overlap(d.z, w.z)]
            self.assertTrue(against, f"{d.name} is not on a wall")

    def test_batteries_lie_on_furniture(self):
        for p in h.BATTERIES:
            under = [b for b in h.FURNITURE if b.x[0] < p.x < b.x[1] and b.y[0] < p.y < b.y[1] and b.z[1] > p.z - 0.01]
            self.assertTrue(under, f"{p.name} is not on anything")

    def test_forest_leaves_the_house_and_drive_clear(self):
        trees = [p for p in h.forest() if p.model.startswith("Fir") and p.model != "FirC"]
        self.assertGreater(len(trees), 500)
        for p in trees:
            self.assertGreater(h._outside(p.x, p.y, ((0, h.WIDTH), (-2.4, h.DEPTH))), 3.5, p)
            self.assertGreater(h._outside(p.x, p.y, h.DRIVE), 1.0, p)
        for x, y in h.YARD_SPOTS:
            self.assertEqual(h._outside(x, y, h.YARD), 0)
            self.assertGreater(min((p.x - x) ** 2 + (p.y - y) ** 2 for p in trees) ** 0.5, 0.6, (x, y))

    def test_ground_is_level_at_the_house(self):
        for x, y in ((0, 0), (12, 9), (5.75, -2.4), (5.75, -20), (9.6, -6.9)):
            self.assertAlmostEqual(h.ground_height(x, y), h.GROUND, places=3)

    def test_raised_things_rest_on_something(self):
        for b in (b for b in h.FURNITURE if b.z[0] > 0 and b.name != "BreakerPanel"):
            under = [o for o in h.FURNITURE if abs(o.z[1] - b.z[0]) < 0.02 and overlap(o.x, b.x) and overlap(o.y, b.y)]
            self.assertTrue(under, f"{b.name} floats")

    def test_switches_are_on_a_wall_and_name_real_lamps(self):
        lamps = {l.prop.name for l in h.LAMPS}
        for s in h.SWITCHES:
            self.assertLessEqual(set(s.lamps), lamps, s.name)
            touching = [w for w in h.shell_boxes() if w.kind == "wall" and w.x[0] - 0.02 < s.x < w.x[1] + 0.02
                        and w.y[0] - 0.02 < s.y < w.y[1] + 0.02 and w.z[0] < 1.15 and w.z[1] > 1.3]
            self.assertTrue(touching, f"{s.name} is not on a wall")
        wired = {name for s in h.SWITCHES for name in s.lamps}
        self.assertEqual(wired, {l.prop.name for l in h.LAMPS if not l.own_switch})

    def test_tom_can_reach_every_spot_he_searches(self):
        spots = walkable([h.HATCH], (0, h.WIDTH), (0, h.DEPTH))
        for x, y in h.HUNT_SPOTS:
            near = min((x - a) ** 2 + (y - b) ** 2 for a, b in spots) ** 0.5
            self.assertLess(near, 0.1, f"can't reach ({x}, {y})")

    def test_player_can_walk_into_every_room(self):
        spots = walkable([h.PLAYER_START[:2]], (0, h.WIDTH), (0, h.DEPTH))
        for room, (x, y) in h.ROOMS.items():
            inside = [p for p in spots if x[0] + 0.1 < p[0] < x[1] - 0.1 and y[0] + 0.1 < p[1] < y[1] - 0.1]
            self.assertTrue(inside, f"can't reach the {room}")

    def test_no_open_door_blocks_another_doorway(self):
        """Each inside doorway must work directly, not only by walking round the house."""
        near = 1.3
        for wall in (w for w in h.WALLS if w.name not in ("north", "south", "east", "west")):
            for o in wall.openings:
                x, y = (o.centre, wall.at) if wall.axis == "x" else (wall.at, o.centre)
                area = (x - near, x + near), (y - near, y + near)
                across = 1 if wall.axis == "x" else 0
                grid = [(x + i * 0.1, y + j * 0.1) for i in range(-12, 13) for j in range(-12, 13)]
                spots = walkable([p for p in grid if p[across] < wall.at - 0.4], *area)
                through = [p for p in spots if p[across] > wall.at + 0.4]
                self.assertTrue(through, f"can't walk through {wall.name} at {o.centre}")


if __name__ == "__main__":
    unittest.main()
