"""
place_track_content.py  -  Item boxes and zones on the tracks (Cosmic Hotshots, UE 5.7 editor Python)

CHANGES the maps in MAPS: it removes every ItemBoxCluster and TrackZone actor on the map (and the test
track's first placeholder boxes, the meshes labelled ItemBox_<row>_<n>) and places
new ones along the map's race line (its TrackSplineActor), then saves the map. Road, walls, grid,
checkpoints and the race line are not touched. Run it again after changing a value here.

What it places (developer decisions):
  - Item boxes: BOX_ROWS rows a lap, in turn a row of three and a row of two, never in a tight
    corner, never right after the start and never on a zone.
  - Turbo Hubs ("boost pads"): one on each of the longest straights, to one side of the middle.
  - Magnetonium: two, MAGNET_SPACING_M apart, both AT THE WALL of a straight, so they pull the cars
    into that wall.
  - Dust Vortex: one, in the middle of the longest straight.

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import math

import unreal

MAPS = ["/Game/Maps/TestTrack", "/Game/Maps/Track_Corners"]
ZONE_DIR = "/Game/Data/Zones"
UU = 100.0  # Unreal units per metre

# The race line is looked at every STEP_M metres; the turn at a point is the angle (degrees) between its
# direction LOOK_M behind and LOOK_M ahead.
STEP_M = 10.0
LOOK_M = 20.0
# A straight: the turn stays below this for at least this long.
STRAIGHT_MAX_TURN = 3.0
STRAIGHT_MIN_M = 120.0
# Nothing is placed this close after the start line (the grid and the start boost) ...
START_CLEAR_M = 150.0
# ... or this close before it.
FINISH_CLEAR_M = 40.0

# Item boxes.
BOX_ROWS = 10
BOX_MAX_TURN = 8.0                 # no row where the track turns more than this
BOX_ZONE_CLEAR_M = 50.0            # distance kept to any zone
BOX_HOVER_M = 2.0                  # height of a box above the road
BOX_ROW_OF_THREE = [-0.6, 0.0, 0.6]    # across the track, as shares of its half width
BOX_ROW_OF_TWO = [-0.3, 0.3]

# Zones.
TURBO_HUBS = 4                     # at most; one on each of the longest straights
TURBO_ALONG_SHARE = 0.15           # where on its straight
TURBO_SPACING_M = 350.0            # distance kept to every other zone by a hub that is not on a straight
# No hub where the track turns more than TURBO_MAX_TURN_AHEAD (degrees over 2 x LOOK_M) within TURBO_AHEAD_M
# after it: its push lasts about 3 s, and a hub 70 m before the hairpin of Track_Corners gave 5.3 wall
# touches per pass there.
TURBO_AHEAD_M = 300.0
TURBO_MAX_TURN_AHEAD = 40.0
TURBO_SIDE_SHARE = 0.35            # how far from the middle, as a share of the half width (sides in turn)
VORTEX_ALONG_SHARE = 0.6           # on the longest straight ...
VORTEX_MIN_START_M = 400.0         # ... that puts it at least this far after the start (the field is still one pack there)
MAGNET_ALONG_SHARE = 0.45          # on the second longest straight
MAGNET_SPACING_M = 15.0
ZONE_CLEAR_M = 60.0                # distance kept between zones


def angle_between(a, b):
    dot = max(-1.0, min(1.0, a.x * b.x + a.y * b.y))
    return math.degrees(math.acos(dot))


class Line(object):
    """The map's race line."""

    def __init__(self, actor):
        self.spline = actor.get_component_by_class(unreal.SplineComponent)
        self.length = self.spline.get_spline_length() / UU
        self.actor = actor
        self.world = unreal.SplineCoordinateSpace.WORLD

    def half_width(self, s):
        """Centre line to wall at s metres along the line: a road may be wider in some places than in others."""
        return self.actor.get_half_width_at_spline_distance(self.wrap(s) * UU) / UU

    def wrap(self, s):
        return s % self.length

    def direction(self, s):
        d = self.spline.get_direction_at_distance_along_spline(self.wrap(s) * UU, self.world)
        size = math.hypot(d.x, d.y) or 1.0
        return unreal.Vector(d.x / size, d.y / size, 0.0)

    def turn(self, s):
        return angle_between(self.direction(s - LOOK_M), self.direction(s + LOOK_M))

    def place(self, s, lateral_m, height_m):
        """World location and yaw at s metres along the line, lateral_m to the right of it."""
        loc = self.spline.get_location_at_distance_along_spline(self.wrap(s) * UU, self.world)
        d = self.direction(s)
        right = unreal.Vector(-d.y, d.x, 0.0)
        yaw = math.degrees(math.atan2(d.y, d.x))
        return (unreal.Vector(loc.x + right.x * lateral_m * UU, loc.y + right.y * lateral_m * UU, loc.z + height_m * UU),
                unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))

    def straights(self):
        """(start, length) of every straight, longest first, inside the part of the lap that may be used."""
        runs = []
        start = None
        s = START_CLEAR_M
        end = self.length - FINISH_CLEAR_M
        while s <= end:
            straight = self.turn(s) < STRAIGHT_MAX_TURN
            if straight and start is None:
                start = s
            if start is not None and (not straight or s + STEP_M > end):
                if s - start >= STRAIGHT_MIN_M:
                    runs.append((start, s - start))
                start = None
            s += STEP_M
        runs.sort(key=lambda run: -run[1])
        return runs


def far_enough(s, taken, clear, length):
    return all(min(abs(s - t), length - abs(s - t)) >= clear for t in taken)


def hub_fits(line, s):
    ahead = 0.0
    while ahead <= TURBO_AHEAD_M:
        if line.turn(s + ahead) > TURBO_MAX_TURN_AHEAD:
            return False
        ahead += STEP_M
    return True


def plan_zones(line):
    """[(type name, metres along, metres to the right)]"""
    straights = line.straights()
    if not straights:
        unreal.log_warning("place_track_content: no straight found, no zones placed")
        return []
    zones = []
    taken = []

    for start, length in straights:
        unreal.log_warning("  straight from %.0f m, %.0f m long" % (start, length))
    late = [run for run in straights if run[0] + run[1] * VORTEX_ALONG_SHARE >= VORTEX_MIN_START_M]
    longest = late[0] if late else straights[0]
    s = longest[0] + longest[1] * VORTEX_ALONG_SHARE
    zones.append(("DustVortex", s, 0.0))
    taken.append(s)

    others = [run for run in straights if run != longest]
    second = others[0] if others else longest
    s = second[0] + second[1] * MAGNET_ALONG_SHARE
    if not far_enough(s, taken, ZONE_CLEAR_M, line.length):
        s = second[0] + second[1] * 0.2
    for index in range(2):
        zones.append(("Magnetonium", s + index * MAGNET_SPACING_M, line.half_width(s + index * MAGNET_SPACING_M)))
        taken.append(s + index * MAGNET_SPACING_M)

    side = 1.0
    for start, length in straights[:TURBO_HUBS]:
        s = start + length * TURBO_ALONG_SHARE
        if far_enough(s, taken, ZONE_CLEAR_M, line.length) and hub_fits(line, s):
            zones.append(("TurboHub", s, line.half_width(s) * TURBO_SIDE_SHARE * side))
            taken.append(s)
            side = -side
    # A track with few straights: the rest go where the track turns least, far from every other zone.
    hubs = len([zone for zone in zones if zone[0] == "TurboHub"])
    spots = []
    s = START_CLEAR_M
    while s <= line.length - FINISH_CLEAR_M:
        spots.append((line.turn(s), s))
        s += STEP_M
    for turn, s in sorted(spots):
        if hubs >= TURBO_HUBS or turn > BOX_MAX_TURN:
            break
        if far_enough(s, taken, TURBO_SPACING_M, line.length) and hub_fits(line, s):
            zones.append(("TurboHub", s, line.half_width(s) * TURBO_SIDE_SHARE * side))
            taken.append(s)
            side = -side
            hubs += 1
    return zones


def plan_boxes(line, zones):
    """[(metres along, [metres to the right, ...])]"""
    taken = [s for _, s, _ in zones]
    candidates = []
    s = START_CLEAR_M
    while s <= line.length - FINISH_CLEAR_M:
        if line.turn(s) <= BOX_MAX_TURN and far_enough(s, taken, BOX_ZONE_CLEAR_M, line.length):
            candidates.append(s)
        s += STEP_M
    rows = []
    usable = line.length - FINISH_CLEAR_M - START_CLEAR_M
    for index in range(BOX_ROWS):
        target = START_CLEAR_M + usable * (index + 0.5) / BOX_ROWS
        free = [c for c in candidates if all(abs(c - r[0]) >= usable / BOX_ROWS * 0.5 for r in rows)]
        if not free:
            break
        best = min(free, key=lambda c: abs(c - target))
        shares = BOX_ROW_OF_THREE if index % 2 == 0 else BOX_ROW_OF_TWO
        rows.append((best, [share * line.half_width(best) for share in shares]))
    return rows


def place_on(map_path):
    world = unreal.EditorLoadingAndSavingUtils.load_map(map_path)
    if world is None:
        unreal.log_error("place_track_content: could not load %s" % map_path)
        return
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = sub.get_all_level_actors()
    spline_actor = next((a for a in actors if isinstance(a, unreal.TrackSplineActor)), None)
    if spline_actor is None:
        unreal.log_error("place_track_content: %s has no TrackSplineActor" % map_path)
        return
    line = Line(spline_actor)
    folder = str(spline_actor.get_folder_path()).split("/")[0] or "Track"

    removed = 0
    for actor in actors:
        # Also the first placeholder boxes of the test track: plain meshes labelled ItemBox_<row>_<n>.
        old_box = isinstance(actor, unreal.StaticMeshActor) and str(actor.get_actor_label()).startswith("ItemBox_")
        if old_box or isinstance(actor, (unreal.ItemBoxCluster, unreal.TrackZone)):
            sub.destroy_actor(actor)
            removed += 1

    zones = plan_zones(line)
    for index, (type_name, s, lateral) in enumerate(zones):
        definition = unreal.EditorAssetLibrary.load_asset("%s/DA_Zone_%s" % (ZONE_DIR, type_name))
        if definition is None:
            unreal.log_error("place_track_content: no zone type %s" % type_name)
            continue
        loc, rot = line.place(s, lateral, 0.0)
        zone = sub.spawn_actor_from_class(unreal.TrackZone, loc, rot)
        zone.set_actor_label("Zone_%02d_%s" % (index, type_name))
        zone.set_folder_path(folder + "/Zones")
        zone.set_editor_property("definition", definition)
        unreal.log_warning("  zone %s at %.0f m, %.1f m to the right" % (type_name, line.wrap(s), lateral))

    rows = plan_boxes(line, zones)
    for index, (s, laterals) in enumerate(sorted(rows)):
        loc, rot = line.place(s, 0.0, BOX_HOVER_M)
        cluster = sub.spawn_actor_from_class(unreal.ItemBoxCluster, loc, rot)
        cluster.set_actor_label("ItemBoxCluster_%02d" % index)
        cluster.set_folder_path(folder + "/ItemBoxes")
        cluster.set_editor_property("lateral_offsets", [lateral * UU for lateral in laterals])
        unreal.log_warning("  boxes at %.0f m: a row of %d" % (s, len(laterals)))

    if unreal.EditorLoadingAndSavingUtils.save_map(world, map_path):
        unreal.log_warning("place_track_content: saved %s (lap %.0f m, removed %d, %d zones, %d rows of boxes)"
                           % (map_path, line.length, removed, len(zones), len(rows)))
    else:
        unreal.log_error("place_track_content: saving %s failed" % map_path)


for path in MAPS:
    place_on(path)
