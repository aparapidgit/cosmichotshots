"""
create_track_elements.py  -  Test map for the track ELEMENTS (Cosmic Hotshots, UE 5.7)

The map on which the pieces of the track kit are built and tried, one step at a time (see CLAUDE.md,
"Track elements: modular kit"). Built by the same code as the test track (generate_test_track.py)
for the checkpoints, grid, item boxes and race line; this script builds the road (its width changes
along the lap), the slow ground and the walls, from what the race line actor reports, so what is
seen is what the race reads. The other tracks are not touched.

The pieces, on the layout of Track_Terrain:
  narrowing     390 to 560 m: the road is 12 m wide instead of 24 m, walls on both sides
  puddles       water over the right half at 700 to 760 m, mud on the left at 820 to 850 m
  rock          1180 m, 8 m left of the middle of the open area, 10 m across
  water         1560 to 1590 m, from wall to wall
  bridge        1920 to 2030 m: 12 m wide and no wall on either side (also the platform a car can fall off)
  open area     1100 to 1400 m: the road is 48 m wide
  jump          a Turbo Hub at 90 m, a ramp 120 to 160 m (2.5 m up), a chasm 160 to 192 m
  small chasm   a ramp 302 to 330 m (1 m up), a chasm 330 to 338 m, no Turbo Hub
  tunnel        400 to 550 m, over the narrowing
  concave road  610 to 700 m, the edges 1.5 m higher than the middle
  wavy road     860 to 935 m
  rise          938 to 1080 m, 10 m up; the open area lies on top; downhill 1420 to 1542 m
  open edge     1790 to 2130 m: no wall on the LEFT (the car can drive off the road; the rule for a
                fall is step 2, until then the off-track rule puts the car back)
  grass         710 to 900 m on the left, 8 m: one strip of slow ground, beside a road of normal width

Creates what is missing and never replaces what exists:
  /Game/Maps/Track_Elements             the map
  /Game/Data/Tracks/DA_Track_Elements   track definition (name, map, 3 laps)
It does NOT list the track in Config/DefaultGame.ini (Tracks): run it with -Map or from the editor.

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
  To rebuild the track actors of the existing map after changing the layout below, set the environment
  variable CH_TRACK_REBUILD=1 first (only the folder "Track_Elements" of that map is rebuilt).
"""
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import generate_test_track as track  # noqa: E402

MAP_PATH = "/Game/Maps/Track_Elements"
TRACK_DATA_DIR = "/Game/Data/Tracks"
TRACK_ASSET = "DA_Track_Elements"
TRACK_DISPLAY_NAME = "Elements"
DEFAULT_LAPS = 3
SURFACE_DIR = "/Game/Data/Surfaces"
SURFACE_MATERIAL_DIR = "/Game/VFX/Surfaces"

# ---------------------------------------------------------------- layout
# Straight lines and arcs from the start line; a positive angle turns right. The straights of 366.17 m
# and 74.72 m are solved so that the loop closes exactly.
PATH = [
    ("line", 420.0),
    ("arc", 120.0, 90.0),
    ("line", 330.0),
    ("arc", 90.0, 90.0),
    ("line", 340.0),
    ("arc", 100.0, -35.0), ("arc", 100.0, 35.0),   # S-bend
    ("line", 60.0),
    ("arc", 110.0, 90.0),
    ("line", 366.1695911422016),
    ("arc", 100.0, 90.0),
    ("line", 74.71528727020923),
]
TRACK_WIDTH_M = 24.0
SAMPLE_STEP_M = 4.0
SEGMENT_OVERLAP = 1.5
HILLS = []                                       # flat: rises and jumps come with the later track elements
# All on straights, on the road, and well clear of the narrow parts: a row is 14 m wide, and drivers lining
# up for a box at the end of the 12 m bridge drove off its edge (3 to 4 falls a race).
ITEM_BOX_SPOTS = [0.10, 0.33, 0.53, 0.785, 0.885]
ITEM_BOX_LATERAL_M = [-7.0, 0.0, 7.0]
FOLDER = "Track_Elements"

# Slow ground beside the road: (from m, to m, side, width m, taper m, surface). Metres from the start line
# along the centre line; side "R" = right of the driving direction (the inside of this clockwise track).
# A strip widens from nothing over its taper at each end, so the wall at its outer edge has no step. The taper
# is about 7 times the width: the wall closes in at about 8 degrees (at 17 to 20 degrees a car on the strip
# hit it hard at the strip's end).
STRIPS = [
    (710.0, 900.0, "L", 8.0, 56.0, "Grass"),
]
# Road width: (from m, to m, half width m, taper m). Elsewhere the road is TRACK_WIDTH_M wide.
WIDTHS = [
    (390.0, 560.0, 6.0, 40.0),       # narrowing between walls: half as wide
    (1100.0, 1400.0, 24.0, 80.0),    # open area: twice as wide
    (1920.0, 2030.0, 6.0, 40.0),     # bridge without walls: half as wide
]
# Open edges, no wall: (from m, to m, side).
OPEN_EDGES = [
    (1790.0, 2130.0, "L"),           # cliff on the left
    (1900.0, 2050.0, "R"),           # and on the right at the bridge: a platform a car can fall off
]
# Slow ground ON the road: (from m, to m, from m sideways, to m sideways, surface); right = positive.
PATCHES = [
    (700.0, 760.0, 0.0, 12.0, "Water"),      # a puddle over the right half: around it on the left, or through
    (820.0, 850.0, -12.0, -2.0, "Mud"),      # a mud patch on the left
    (1560.0, 1590.0, -12.0, 12.0, "Water"),  # a water crossing from wall to wall
]
# Solid things on the road: (at m, sideways m, radius m).
OBSTACLES = [
    (1180.0, -8.0, 5.0),             # a huge rock at a third of the open area's width
]
PATCH_THICK_M = 0.04
ROCK_HEIGHT_M = 7.0
# Chasms, no road: (from m, to m, run-up m). A car that falls in is put back the run-up before the chasm.
# Whole road pieces are left out (SAMPLE_STEP_M each); their neighbours reach 1 m into the hole.
GAPS = [
    (160.0, 192.0, 110.0),           # the jump: 32 m, with a ramp and a Turbo Hub before it
    (330.0, 338.0, 110.0),           # a smaller chasm: 8 m, a ramp alone
]
# Ramps: (from m, to m, height m). The road rises ever more steeply up to the ramp's end, which must be a
# chasm's start; past the chasm the road is back at the height it had before the ramp.
RAMPS = [
    (120.0, 160.0, 2.5),
    (302.0, 330.0, 1.0),
]
# Turbo Hubs (boost pads): (at m, sideways m).
TURBO_HUBS = [
    (90.0, 0.0),
]
# Rises: (from m, to m, metres up; negative = a downhill). The road stays at the new height after it.
RISES = [
    (938.0, 1080.0, 10.0),           # up through the corner to the open area
    (1420.0, 1542.0, -10.0),         # and down again through the S-bend
]
# Wavy road: (from m, to m, amplitude m, wavelength m). Whole half waves, so it ends level.
WAVES = [
    (860.0, 935.0, 0.8, 30.0),
]
# Concave road, rounded like the inside of a pipe: (from m, to m, metres the edges are higher than the
# middle, m over which it comes on and goes off). On a stretch with walls, no strips and no patches.
CONCAVE = [
    (610.0, 700.0, 1.5, 30.0),
]
CONCAVE_FACETS = 8
# Tunnels: (from m, to m). The walls are raised and a roof lies on them.
TUNNELS = [
    (400.0, 550.0),
]
# Higher walls: (from m, to m, height m). Beside a jump: a car is up to 3.7 m above the road in the air
# (measured, with the Turbo Hub) and flew over the 4 m wall when it was pushed sideways.
HIGH_WALLS = [
    (120.0, 270.0, 9.0),
    (302.0, 370.0, 7.0),
]
TUNNEL_HEIGHT_M = 7.0
ROOF_THICK_M = 0.5
# The floor of a strip reaches this far (m) past its wall, so no gap shows where the wall is slanted.
STRIP_FLOOR_EXTRA_M = 1.0
# Wall pieces share their end points; a little extra length hides the hairline between two of them.
WALL_OVERLAP = 1.05
# A strip narrower than this (m) at both ends of a road piece gets no floor there.
STRIP_MIN_WIDTH_M = 0.05

# Placeholder lighting (degrees, cm).
SUN_PITCH = -50.0
SUN_YAW = 35.0
LIGHTS_HEIGHT = 2000.0


def apply_layout():
    """The generator reads its layout from module settings: put this track's values there."""
    track.PATH = PATH
    track.TRACK_WIDTH_M = TRACK_WIDTH_M
    track.SAMPLE_STEP_M = SAMPLE_STEP_M
    track.SEGMENT_OVERLAP = SEGMENT_OVERLAP
    track.HILLS = HILLS
    track.ITEM_BOX_SPOTS = ITEM_BOX_SPOTS
    track.ITEM_BOX_LATERAL_M = ITEM_BOX_LATERAL_M
    track.FOLDER = FOLDER
    track.BUILD_WALLS = False
    track.BUILD_ROAD = False
    track.HEIGHT_FN = height_at


def _smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3.0 - 2.0 * t)


def height_at(s, length):
    """Height of the centre line (m) at s metres along the lap: rises, waves and ramps."""
    z = 0.0
    for start, end, up in RISES:
        z += up * _smooth((s - start) / (end - start))
    for start, end, amplitude, wavelength in WAVES:
        if start <= s <= end:
            z += amplitude * math.sin(2.0 * math.pi * (s - start) / wavelength)
    for start, end, height in RAMPS:
        if start <= s <= end:
            t = (s - start) / (end - start)
            z += height * t * t
        else:
            # Over the chasm the line comes down to the landing's height (nothing is built there).
            for gap_start, gap_end, _ in GAPS:
                if abs(gap_start - end) < 1e-6 and gap_start < s < gap_end:
                    z += height * (gap_end - s) / (gap_end - gap_start)
    return z


def _in_span(metres, start, end, length):
    return (metres - start) % length <= (end - start) % length


def concave_depth(metres, length):
    """How much higher (m) the road's edges are than its middle at a place."""
    for start, end, depth, blend in CONCAVE:
        if _in_span(metres, start, end, length):
            return depth * _smooth(min(metres - start, end - metres) / blend)
    return 0.0


def spawn_box_rot(sub, mesh, loc_m, rot, size_m, label, folder):
    """As the generator's _spawn_box, with any rotation."""
    actor = sub.spawn_actor_from_class(unreal.StaticMeshActor,
                                       unreal.Vector(loc_m[0] * track.UU, loc_m[1] * track.UU, loc_m[2] * track.UU), rot)
    actor.set_actor_scale3d(unreal.Vector(size_m[0] * track.UU / 100.0, size_m[1] * track.UU / 100.0, size_m[2] * track.UU / 100.0))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    actor.static_mesh_component.set_static_mesh(mesh)
    return actor


def add_lights():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    above = unreal.Vector(0.0, 0.0, LIGHTS_HEIGHT)
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, above, unreal.Rotator(roll=0.0, pitch=SUN_PITCH, yaw=SUN_YAW))
    sun.get_component_by_class(unreal.DirectionalLightComponent).set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_light = actors.spawn_actor_from_class(unreal.SkyLight, above)
    sky_component = sky_light.get_component_by_class(unreal.SkyLightComponent)
    sky_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_component.set_editor_property("real_time_capture", True)
    actors.spawn_actor_from_class(unreal.SkyAtmosphere, above)


def find_spline_actor(sub):
    for actor in sub.get_all_level_actors():
        if isinstance(actor, unreal.TrackSplineActor):
            return actor
    return None


def set_strips(actor, spline, point_count, lap_length_m):
    """Writes STRIPS into the race line actor, as distances along its spline (what the race reads)."""
    def spline_distance(metres):
        # Spline point i is centre line point i; between two points the spline distance is taken in proportion.
        position = (metres % lap_length_m) / lap_length_m * point_count
        index = int(position) % point_count
        here = spline.get_distance_along_spline_at_spline_point(index)
        after = spline.get_distance_along_spline_at_spline_point(index + 1) if index + 1 < point_count else spline.get_spline_length()
        return here + (after - here) * (position - int(position))

    spans = []
    for start_m, end_m, side, width_m, taper_m, surface_name in STRIPS:
        surface = unreal.EditorAssetLibrary.load_asset("%s/DA_Surface_%s" % (SURFACE_DIR, surface_name))
        if surface is None:
            unreal.log_error("no surface %s: run create_surface_assets.py first. Strip left out." % surface_name)
            continue
        span = unreal.TrackStripSpan()
        span.set_editor_property("start_distance", spline_distance(start_m))
        span.set_editor_property("end_distance", spline_distance(end_m))
        span.set_editor_property("right_side", side == "R")
        span.set_editor_property("width", width_m * track.UU)
        span.set_editor_property("taper_length", taper_m * track.UU)
        span.set_editor_property("surface", surface)
        spans.append(span)
    actor.set_editor_property("strips", spans)

    widths = []
    for start_m, end_m, half_m, taper_m in WIDTHS:
        span = unreal.TrackWidthSpan()
        span.set_editor_property("start_distance", spline_distance(start_m))
        span.set_editor_property("end_distance", spline_distance(end_m))
        span.set_editor_property("half_width", half_m * track.UU)
        span.set_editor_property("taper_length", taper_m * track.UU)
        widths.append(span)
    actor.set_editor_property("widths", widths)

    edges = []
    for start_m, end_m, side in OPEN_EDGES:
        span = unreal.TrackOpenEdgeSpan()
        span.set_editor_property("start_distance", spline_distance(start_m))
        span.set_editor_property("end_distance", spline_distance(end_m))
        span.set_editor_property("right_side", side == "R")
        edges.append(span)
    actor.set_editor_property("open_edges", edges)

    gaps = []
    for start_m, end_m, run_up_m in GAPS:
        span = unreal.TrackGapSpan()
        span.set_editor_property("start_distance", spline_distance(start_m))
        span.set_editor_property("end_distance", spline_distance(end_m))
        span.set_editor_property("run_up_distance", run_up_m * track.UU)
        gaps.append(span)
    actor.set_editor_property("gaps", gaps)

    patches = []
    for start_m, end_m, from_m, to_m, surface_name in PATCHES:
        span = unreal.TrackSurfacePatch()
        span.set_editor_property("start_distance", spline_distance(start_m))
        span.set_editor_property("end_distance", spline_distance(end_m))
        span.set_editor_property("lateral_from", from_m * track.UU)
        span.set_editor_property("lateral_to", to_m * track.UU)
        span.set_editor_property("surface", unreal.EditorAssetLibrary.load_asset("%s/DA_Surface_%s" % (SURFACE_DIR, surface_name)))
        patches.append(span)
    actor.set_editor_property("patches", patches)

    obstacles = []
    for at_m, side_m, radius_m in OBSTACLES:
        spot = unreal.TrackObstacleSpot()
        spot.set_editor_property("distance", spline_distance(at_m))
        spot.set_editor_property("lateral", side_m * track.UU)
        spot.set_editor_property("radius", radius_m * track.UU)
        obstacles.append(spot)
    actor.set_editor_property("obstacles", obstacles)


def surface_material_at(metres, side, lap_length_m, materials):
    """Material of the strip that covers a spot (the widest one there, as the race picks it)."""
    best, best_width = None, 0.0
    for start_m, end_m, strip_side, width_m, taper_m, surface_name in STRIPS:
        span = (end_m - start_m) % lap_length_m
        along = (metres - start_m) % lap_length_m
        if strip_side != side or along > span:
            continue
        taper = min(taper_m, span * 0.5)
        width = width_m * (min(1.0, along / taper, (span - along) / taper) if taper > 0.0 else 1.0)
        if width >= best_width:
            best, best_width = surface_name, width
    return materials.get(best)


def build_terrain(sub):
    """Floors of slow ground and the walls of the whole track, at the outer edge the race line actor reports."""
    actor = find_spline_actor(sub)
    if actor is None:
        unreal.log_error("no race line actor: slow ground and walls not built")
        return
    spline = actor.get_component_by_class(unreal.SplineComponent)
    pts, length = track.build_centerline()
    count = len(pts)
    set_strips(actor, spline, count, length)

    mesh = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
    materials = {}
    for surface_name in [strip[5] for strip in STRIPS] + [patch[4] for patch in PATCHES]:
        materials[surface_name] = unreal.EditorAssetLibrary.load_asset("%s/MI_Surface_%s" % (SURFACE_MATERIAL_DIR, surface_name))

    spline_length = spline.get_spline_length()

    def spline_at(index):
        distance = spline.get_distance_along_spline_at_spline_point(index % count) if index % count else 0.0
        return min(distance, spline_length)

    def half_at(index):
        return actor.get_half_width_at_spline_distance(spline_at(index)) / track.UU

    def right_at(index):
        # Horizontal unit vector to the right of the driving direction at a centre line point.
        before, after = pts[(index - 1) % count], pts[(index + 1) % count]
        yaw = math.atan2(after[1] - before[1], after[0] - before[0])
        return -math.sin(yaw), math.cos(yaw)

    def width_at(index, right_side):
        return actor.get_strip_width_at_spline_distance(spline_at(index), right_side) / track.UU

    step = length / count
    for i in range(count):
        a, b = pts[i], pts[(i + 1) % count]
        ra, rb = right_at(i), right_at(i + 1)
        seg_yaw = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
        flat_len = math.hypot(b[0] - a[0], b[1] - a[1])
        seg_len = math.hypot(flat_len, b[2] - a[2])
        seg_pitch = math.degrees(math.atan2(b[2] - a[2], flat_len))
        seg_mid_m = (i + 0.5) * step
        mid = ((a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5, (a[2] + b[2]) * 0.5)
        dip = concave_depth(seg_mid_m, length)
        in_tunnel = any(_in_span(seg_mid_m, start, end, length) for start, end in TUNNELS)
        wall_height = TUNNEL_HEIGHT_M if in_tunnel else track.WALL_HEIGHT_M
        for start, end, height in HIGH_WALLS:
            if _in_span(seg_mid_m, start, end, length):
                wall_height = max(wall_height, height)
        rm = (-math.sin(math.radians(seg_yaw)), math.cos(math.radians(seg_yaw)))
        lift = 0.003 * (i % 2)  # tiny offset against z-fighting, as the road has
        ha, hb = half_at(i), half_at(i + 1)
        half = max(ha, hb)

        # The road, as wide as the wider end of this piece. A chasm has none.
        in_gap = actor.is_gap_at_spline_distance(spline_at(i) + spline_length / count * 0.5)
        if not in_gap and dip > 0.0:
            # Concave: facets across the road, each rolled to follow the round cross-section.
            forward = unreal.Vector(math.cos(math.radians(seg_yaw)), math.sin(math.radians(seg_yaw)), 0.0)
            for k in range(CONCAVE_FACETS):
                l0 = -half + 2.0 * half * k / CONCAVE_FACETS
                l1 = -half + 2.0 * half * (k + 1) / CONCAVE_FACETS
                z0, z1 = dip * (l0 / half) ** 2, dip * (l1 / half) ** 2
                across = unreal.Vector(rm[0] * (l1 - l0), rm[1] * (l1 - l0), z1 - z0)
                rot = unreal.MathLibrary.make_rot_from_xy(forward, across)
                lc, zc = (l0 + l1) * 0.5, (z0 + z1) * 0.5
                spawn_box_rot(sub, mesh, (mid[0] + rm[0] * lc, mid[1] + rm[1] * lc, mid[2] + zc - track.ROAD_THICK_M * 0.5 + lift),
                              rot, (seg_len * SEGMENT_OVERLAP, math.hypot(l1 - l0, z1 - z0) * 1.02, track.ROAD_THICK_M),
                              "Road_%03d_%d" % (i, k), FOLDER + "/Road")
        elif not in_gap:
            track._spawn_box(sub, mesh, (mid[0], mid[1], mid[2] - track.ROAD_THICK_M * 0.5 + lift),
                             seg_yaw, seg_pitch, (seg_len * SEGMENT_OVERLAP, 2.0 * half, track.ROAD_THICK_M),
                             "Road_%03d" % i, FOLDER + "/Road")
        # A roof of slats with a gap after each: a closed roof left the tunnel pitch black (no lights in it).
        if in_tunnel and i % 2 == 0:
            track._spawn_box(sub, mesh, (mid[0], mid[1], mid[2] + TUNNEL_HEIGHT_M - track.ROAD_THICK_M * 0.5 + ROOF_THICK_M * 0.5),
                             seg_yaw, seg_pitch, (seg_len, 2.0 * (half + track.WALL_THICK_M), ROOF_THICK_M),
                             "Roof_%03d" % i, FOLDER + "/Tunnel")

        # Slow ground on the road: a thin coloured sheet on top of the road piece.
        for index, (start_m, end_m, from_m, to_m, surface_name) in enumerate(PATCHES):
            if ((i + 0.5) * step - start_m) % length > (end_m - start_m) % length:
                continue
            side = (from_m + to_m) * 0.5
            sheet = track._spawn_box(sub, mesh, (mid[0] + rm[0] * side, mid[1] + rm[1] * side, mid[2] + PATCH_THICK_M * 0.5),
                                     seg_yaw, seg_pitch, (seg_len, abs(to_m - from_m), PATCH_THICK_M),
                                     "Patch%d_%03d" % (index, i), FOLDER + "/Terrain")
            if materials.get(surface_name) is not None:
                sheet.static_mesh_component.set_material(0, materials[surface_name])

        for sign, name, right_side in ((1.0, "R", True), (-1.0, "L", False)):
            wa, wb = width_at(i, right_side), width_at(i + 1, right_side)

            # Wall from the outer edge at this point to the outer edge at the next one.
            pa = (a[0] + ra[0] * sign * (ha + wa), a[1] + ra[1] * sign * (ha + wa))
            pb = (b[0] + rb[0] * sign * (hb + wb), b[1] + rb[1] * sign * (hb + wb))
            wall_yaw = math.atan2(pb[1] - pa[1], pb[0] - pa[0])
            out = (-math.sin(wall_yaw) * sign, math.cos(wall_yaw) * sign)
            wall_len = math.hypot(math.hypot(pb[0] - pa[0], pb[1] - pa[1]), b[2] - a[2]) * WALL_OVERLAP
            centre = ((pa[0] + pb[0]) * 0.5 + out[0] * track.WALL_THICK_M * 0.5,
                      (pa[1] + pb[1]) * 0.5 + out[1] * track.WALL_THICK_M * 0.5,
                      mid[2] + dip + wall_height * 0.5 - track.ROAD_THICK_M * 0.5)
            # An open edge has no wall: the car can drive off the road there.
            if not actor.is_edge_open_at_spline_distance(spline_at(i), right_side):
                track._spawn_box(sub, mesh, centre, math.degrees(wall_yaw), seg_pitch,
                                 (wall_len, track.WALL_THICK_M, wall_height + 2.0 * dip),
                                 "Wall%s_%03d" % (name, i), FOLDER + "/Walls")

            # Floor of the slow ground, flush with the road.
            widest = max(wa, wb)
            if widest < STRIP_MIN_WIDTH_M:
                continue
            floor_width = widest + STRIP_FLOOR_EXTRA_M
            offset = half + floor_width * 0.5
            floor = track._spawn_box(sub, mesh,
                                     (mid[0] + rm[0] * sign * offset, mid[1] + rm[1] * sign * offset,
                                      mid[2] - track.ROAD_THICK_M * 0.5 + lift),
                                     seg_yaw, seg_pitch, (seg_len * SEGMENT_OVERLAP, floor_width, track.ROAD_THICK_M),
                                     "Ground%s_%03d" % (name, i), FOLDER + "/Terrain")
            material = surface_material_at((i + 0.5) * step, name, length, materials)
            if material is not None:
                floor.static_mesh_component.set_material(0, material)
    cylinder = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
    for index, (at_m, side_m, radius_m) in enumerate(OBSTACLES):
        i = int((at_m % length) / step) % count
        a, ra = pts[i], right_at(i)
        track._spawn_box(sub, cylinder, (a[0] + ra[0] * side_m, a[1] + ra[1] * side_m, a[2] + ROCK_HEIGHT_M * 0.5),
                         0.0, 0.0, (2.0 * radius_m, 2.0 * radius_m, ROCK_HEIGHT_M), "Rock_%d" % index, FOLDER + "/Obstacles")
    hub = unreal.EditorAssetLibrary.load_asset("/Game/Data/Zones/DA_Zone_TurboHub")
    for index, (at_m, side_m) in enumerate(TURBO_HUBS):
        pos, yaw = track.sample_at(pts, length, at_m)
        right = (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))
        zone = sub.spawn_actor_from_class(unreal.TrackZone,
                                          unreal.Vector((pos[0] + right[0] * side_m) * track.UU, (pos[1] + right[1] * side_m) * track.UU, pos[2] * track.UU),
                                          unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        zone.set_actor_label("Zone_TurboHub_%d" % index)
        zone.set_folder_path(FOLDER + "/Zones")
        zone.set_editor_property("definition", hub)
    unreal.log_warning("road, slow ground and walls built: %d strips, %d widths, %d open edges" % (len(STRIPS), len(WIDTHS), len(OPEN_EDGES)))


def create_map():
    exists = unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH)
    rebuild = os.environ.get("CH_TRACK_REBUILD", "") == "1"
    if exists and not rebuild:
        unreal.log_warning("exists, left as it is: %s" % MAP_PATH)
        return

    if exists:
        world = unreal.EditorLoadingAndSavingUtils.load_map(MAP_PATH)
    else:
        world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    if world is None:
        unreal.log_error("could not open a map for %s" % MAP_PATH)
        return
    if not exists:
        world.get_world_settings().set_editor_property("default_game_mode", unreal.RaceGameMode)
        add_lights()

    apply_layout()
    track.build_in_unreal()
    build_terrain(unreal.get_editor_subsystem(unreal.EditorActorSubsystem))

    if unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH):
        unreal.log_warning("%s: %s" % ("rebuilt" if exists else "created", MAP_PATH))
    else:
        unreal.log_error("saving %s failed" % MAP_PATH)


def create_track_definition():
    path = "%s/%s" % (TRACK_DATA_DIR, TRACK_ASSET)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log_warning("exists, left as it is: %s" % path)
        return
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(TRACK_ASSET, TRACK_DATA_DIR, unreal.TrackDefinition, unreal.DataAssetFactory())
    if asset is None:
        unreal.log_error("could not create %s" % path)
        return
    asset.set_editor_property("display_name", TRACK_DISPLAY_NAME)
    asset.set_editor_property("map", unreal.SoftObjectPath("%s.%s" % (MAP_PATH, MAP_PATH.rsplit("/", 1)[1])))
    asset.set_editor_property("default_laps", DEFAULT_LAPS)
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    unreal.log_warning("created: %s" % path)


def main():
    create_map()
    create_track_definition()


# Another script builds its own track with this one's code (create_track_crossing.py): it sets this first.
if os.environ.get("CH_ELEMENTS_NO_MAIN", "") != "1":
    main()
