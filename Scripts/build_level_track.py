"""
build_level_track.py  -  Builder for the Adventure level tracks (Cosmic Hotshots, UE 5.7)

A level track is a LIST OF PIECES (Scripts/level_tracks/track_NN.py): straights and arcs, each with its road
width, what is at its left and right edge (wall, slow ground, open edge), its height and what stands on it
(item box rows, zones, puddles, rocks, a jump). This script turns that list into the lists the track kit
reads (create_track_elements.py: PATH, WIDTHS, STRIPS, OPEN_EDGES, PATCHES, OBSTACLES, GAPS, RAMPS, RISES,
WAVES, CONCAVE, TUNNELS, HIGH_WALLS), in metres along the lap, so moving one piece moves everything after it.

DRY RUN (plain Python, no Unreal, the editor may stay open, nothing in the project is written):
  python Scripts/build_level_track.py track_01
    - solves the straights marked SOLVE so that the loop closes
    - prints the lap length, an estimate of the lap time and the place of every piece, box row and zone
    - checks the placement rules learned on the test maps (see check_rules) and refuses a track that breaks one
    - writes a picture of the track from above: Saved/TrackPreviews/<track>.svg

BUILDING THE MAP (the editor must be closed; set the environment variable CH_LEVEL_TRACK to the track file's name):
  set CH_LEVEL_TRACK=track_01
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
    - refuses a track that breaks a rule
    - creates what is missing and never replaces what exists: the map /Game/Maps/<NAME>, the track definition
      /Game/Data/Tracks/DA_<NAME>, the theme's road and kerb materials, a surface the track uses that has no asset yet
    - CH_TRACK_REBUILD=1 rebuilds the track's actors in the existing map (only the folder <NAME> of that map)
  The road, the slow ground, the walls, the grid and the race line are built by the track kit's own code
  (create_track_elements.py), from the lists this file compiles; item box rows, zones and kerbs are placed here.
"""
import bisect
import importlib
import math
import os
import sys

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
TRACKS_PACKAGE = "level_tracks"
PREVIEW_DIR = os.path.join(SCRIPT_DIR, "..", "Saved", "TrackPreviews")

# A straight with this length is solved by the builder; a track has exactly two, in different directions.
SOLVE = "solve"

# ---------------------------------------------------------------- values of the kit and the rules
SAMPLE_M = 1.0                    # the centre line is looked at every metre
# Lap time estimate: the two kit maps measured 2373 m in about 54 s and 1880 m in about 41 s (a Hard driver alone).
ESTIMATE_SPEED_MPS = 44.0
LAP_MIN_M, LAP_MAX_M = 2000.0, 2600.0         # a lap of about 45 to 60 s
MIN_RADIUS_M = 35.0               # computer drivers were measured down to this radius ...
MIN_ROAD_WIDTH_M = 12.0           # ... and this road width
GRID_POINTS_RADIUS_M = 150.0
JUMP_HUB_SPACING_M = 8.1            # a little more than a Turbo Hub's width, so two pads never count together
GRID_POINTS_M = 43.0              # a track from points: the four rows themselves (the last one 42 m behind the line)
GRID_STRAIGHT_M = 70.0            # before the line: the grid (4 rows, 14 m apart), straight, default width, walls
WIDTH_TAPER_PER_M = 6.7           # metres of taper per metre of change of the half width (6 m over 40 m on Track_Elements)
WIDTH_TAPER_MIN_M = 20.0
STRIP_TAPER_PER_M = 7.0           # a strip widens over 7 times its width: its wall closes in at about 8 degrees
# Item box rows.
BOX_START_CLEAR_M = 150.0
BOX_FINISH_CLEAR_M = 40.0
BOX_MIN_RADIUS_M = 180.0          # no row in a tighter corner (a wide sweep may have one: Claude's number)
BOX_ZONE_CLEAR_M = 50.0
BOX_EDGE_ROOM_M = 2.0             # between the outermost box and the road's edge
BOX_BEFORE_OPEN_NARROW_M = 60.0   # rows near a narrow part without walls sent drivers off its edge
BOX_AFTER_OPEN_NARROW_M = 70.0
BOX_AFTER_GAP_M = 80.0            # the landing
BOX_ROW_OF_THREE = (-0.6, 0.0, 0.6)           # across the road, as shares of its half width there
BOX_ROW_OF_TWO = (-0.3, 0.3)
# Zones.
ZONE_TYPES = ("TurboHub", "EnergyDock", "Magnetonium", "DustVortex", "SpectralTower", "MeteorCluster",
              "GravityAbyss", "WarpGate", "ArrowsPad")
ZONE_CLEAR_M = 60.0
HUB_AHEAD_M = 300.0               # no Turbo Hub this far before a tight corner (5.3 wall touches per pass at 70 m)
HUB_TIGHT_RADIUS_M = 100.0
VORTEX_MIN_START_M = 400.0        # the field is still one pack before that
MAGNET_WALL_REACH_M = 2.0         # a Magnetonium stands this near the wall at most
WARP_AHEAD_M = 150.0              # no Warp Gate this far before a chasm or a tight corner
# Jumps.
JUMP_MIN_START_M = 600.0          # cars of the packed field collided in the air at 160 m
JUMP_HUB_BEFORE_RAMP_M = 30.0     # Track_Elements: hub at 90 m, ramp from 120 m
JUMP_BIG_GAP_M = 12.0             # a wider chasm needs the hub's speed
JUMP_RUN_UP_M = 110.0
JUMP_WALL_M, JUMP_WALL_AFTER_M = 9.0, 80.0    # a car is up to 3.7 m above the road and flew over a 4 m wall
CONCAVE_BLEND_M = 30.0
CONCAVE_PUDDLE_CLEAR_M = 100.0    # drivers going early around a puddle tipped over on the concave road's raised wall
CROSSING_MIN_HEIGHT_M = 8.0       # between two levels of a track that crosses over itself
CROSSING_MIN_ALONG_M = 150.0      # places nearer than this along the lap are neighbours, not a crossing
WALL_THICK_M = 1.0
# A track from POINTS (the developer's centre line: level_tracks/data/<file>.csv, columns x, y, z, width, air;
# metres, x ahead at the start line, y to the right).
POINT_CURVE_WINDOW_M = 8.0        # a place's radius is measured over this much road before and after it
POINT_STRAIGHT_RADIUS_M = 1500.0  # gentler than this counts as straight
POINT_WIDTH_STEP_M = 0.5          # the road's width is followed in steps of this size
POINT_JUMP_WALL_BEFORE_M = 60.0
POINT_JUMP_WALL_AFTER_GAPS = 3.0   # high walls after a jump: this many times the chasm's length
POINT_JUMP_WALL_M = 16.0           # with ramps of 8 and 9 m
BOX_AUTO_SPACING_M = 260.0        # BOXES = "auto": a row about this often, where the rules allow one
BRANCH_SAMPLE_M = 2.0             # a branch's centre line is a point every 2 m
BRANCH_JUNCTION_EXTRA_M = 5.0     # past the place where a branch's road has left the main road
BRANCH_MIN_LENGTH_M = 80.0
BRANCH_CLEAR_M = 2.0              # between a branch's wall and the main road's wall, away from its two ends
BRANCH_OPENING_BEFORE_M = 4.5     # the main wall's opening for a branch starts this far before the branch's road reaches it
BRANCH_OPENING_AFTER_M = 0.5
BRANCH_WALL_INTO_MAIN_M = 0.5     # a branch's wall starts this far inside the main road's edge
BRANCH_ROAD_LIFT_M = 0.006        # a branch's road lies this much above the main road where the two overlap

# Ground beside or on the road. Sand drives as the road does (developer decision): it only raises dust.
# Surfaces the kit's own script (create_surface_assets.py) does not write yet: created here when missing.
# Sand (developer decision): as fast as the road, no sinking; its spray is the dust.
EXTRA_SURFACES = {
    "Sand": {"display_name": "Sand", "colour": (0.76, 0.6, 0.3), "max_speed_multiplier": 1.0, "acceleration_multiplier": 1.0,
             "sink_depth": 0.0, "boost_cancel_share": 1.0, "spray_rate": 30.0, "spray_up_speed": 320.0,
             "spray_side_speed": 260.0, "spray_size": 30.0, "leaves_tracks": False},
    # Short grass (developer decision): ordinary low grass drives as the road does. Only TALL grass is slow ground:
    # that is the surface "Grass" of the kit, with its values unchanged.
    "ShortGrass": {"display_name": "Short grass", "colour": (0.3, 0.62, 0.18), "max_speed_multiplier": 1.0,
                   "acceleration_multiplier": 1.0, "sink_depth": 0.0, "boost_cancel_share": 1.0, "spray_rate": 6.0,
                   "spray_up_speed": 120.0, "spray_side_speed": 100.0, "spray_size": 12.0, "leaves_tracks": False},
}
# Kerbs: seen only, a car drives over them (developer decision). One block on every second road piece.
KERB_WIDTH_M, KERB_HEIGHT_M = 0.9, 0.06
KERB_COLOUR = (1.0, 0.42, 0.05)
# Road pieces are this much longer than their spacing: on the outside of a tight, very wide corner (the fork)
# the kit's 1.5 leaves wedge-shaped gaps between the pieces of the ground beside the road.
SEGMENT_OVERLAP = 1.8

SURFACE_COLOURS = {"Sand": "#e2b866", "ShortGrass": "#8fd06a", "Grass": "#2f7a24", "Snow": "#e6f0ff", "Mud": "#3a2414", "Water": "#2a62c8"}
ZONE_COLOURS = {"TurboHub": "#19c37d", "EnergyDock": "#28b4e6", "Magnetonium": "#d03030", "DustVortex": "#b06a2a",
                "SpectralTower": "#7fd47f", "MeteorCluster": "#ff5a1f", "GravityAbyss": "#101018",
                "WarpGate": "#9b4be0", "ArrowsPad": "#c58af5"}


# ---------------------------------------------------------------- pieces (used by the track files)
def straight(length, **features):
    """A straight piece; length in metres, or SOLVE."""
    return dict(features, kind="line", length=length)


def arc(radius, angle, **features):
    """A circular arc; a positive angle (degrees) turns right."""
    return dict(features, kind="arc", radius=float(radius), angle=float(angle))


# Features of a piece (all optional; "at" / "from" / "to" are metres from the piece's start):
#   width=m             road width on this piece (default: the track's ROAD_WIDTH_M)
#   left=, right=       "wall" (default), "open" (no wall: a cliff, a platform) or (surface, width m): ground beside
#                       the road. "Grass" is TALL grass (slow); "ShortGrass" and "Sand" drive as the road does.
#   rise=m              the road is this much higher at the piece's end (negative: a downhill)
#   waves=(amplitude m, wavelength m)       wavy road over the piece
#   concave=m           the edges are this much higher than the middle
#   tunnel=True
#   boxes=[at, ...]     item box rows
#   zones=[(type, at, sideways m), ...]     sideways: right of the middle is positive; "wallL" / "wallR" = at that wall
#   patches=[(from, to, sideways from, sideways to, surface), ...]      slow ground ON the road
#   rocks=[(at, sideways, radius), ...]
#   jump=dict(ramp_from=, ramp_height=, gap_from=, gap_length=)         ramp up to gap_from, then the chasm


class TrackError(Exception):
    pass


def _read_points(file_name):
    """Rows (x, y, z, width, air) of a points file in level_tracks/data."""
    path = os.path.join(SCRIPT_DIR, TRACKS_PACKAGE, "data", file_name)
    rows = []
    with open(path) as handle:
        for number, text in enumerate(handle):
            if number == 0 or not text.strip():
                continue
            rows.append([float(value) for value in text.split(",")[:5]])
    if len(rows) < 10:
        raise TrackError("%s: no points" % file_name)
    return rows


# ---------------------------------------------------------------- compiling a track
class Track(object):
    """A piece list compiled into the centre line and the kit's lists."""

    def __init__(self, spec):
        self.name = spec.NAME
        self.display_name = spec.DISPLAY_NAME
        self.road_width = float(spec.ROAD_WIDTH_M)
        self.road_colour = getattr(spec, "ROAD_COLOUR", "#8a8a8a")
        self.default_laps = int(getattr(spec, "DEFAULT_LAPS", 3))
        self.theme = getattr(spec, "THEME", spec.NAME)
        self.spec = spec
        self.from_points = hasattr(spec, "CENTRE_LINE")
        self.centre_line = None
        if self.from_points:
            self.pieces, self.starts = [], []
            self._trace_points(spec.CENTRE_LINE)
            self._collect_points(spec)
        else:
            self.pieces = [dict(piece) for piece in spec.PIECES]
            self._solve_lengths()
            self._trace()
            self._collect()
        self.branches = [self._branch(index, dict(spec_branch)) for index, spec_branch in enumerate(getattr(spec, "BRANCHES", ()))]

    # -- branches
    def _pose(self, s):
        _, x, y, heading, _, _ = self.sample(s)
        return x, y, heading

    def _branch(self, index, spec):
        """
        A branch: a road of its own from the main line at leave_at to the main line at join_at. Its pieces start
        along the main road's direction and must end along it; two of its straights are SOLVE, as for the loop.
        Returns its centre line (a point every BRANCH_SAMPLE_M), the stretch at each end where it runs on or
        beside the main road, and where the main road's wall is left open for it.
        """
        leave, join, half = float(spec["leave_at"]), float(spec["join_at"]), float(spec.get("width", MIN_ROAD_WIDTH_M)) * 0.5
        name = "branch %d" % (index + 1)
        if not 0.0 < leave < join < self.length:
            raise TrackError("%s: it must leave after the start line and rejoin before it (leave_at %.0f, join_at %.0f)" % (name, leave, join))
        if "points" in spec:
            return self._finish_branch(dict(self._branch_from_points(spec["points"]), index=index, leave=leave, join=join, pieces=[]), name)
        pieces = [dict(piece) for piece in spec["pieces"]]
        x0, y0, h0 = self._pose(leave)
        x1, y1, h1 = self._pose(join)

        # The fixed pieces from the start pose; the two SOLVE straights close the gap to the end pose.
        heading, x, y, unknown = h0, x0, y0, []
        for piece in pieces:
            if piece["kind"] == "line":
                if piece["length"] == SOLVE:
                    unknown.append((piece, heading))
                else:
                    x += piece["length"] * math.cos(heading)
                    y += piece["length"] * math.sin(heading)
            else:
                turn = math.radians(piece["angle"])
                sign = 1.0 if turn >= 0.0 else -1.0
                x += piece["radius"] * sign * (math.sin(heading + turn) - math.sin(heading))
                y -= piece["radius"] * sign * (math.cos(heading + turn) - math.cos(heading))
                heading += turn
        off = math.degrees(heading - h1) % 360.0
        if min(off, 360.0 - off) > 0.01:
            raise TrackError("%s: its pieces end %.2f degrees off the main road's direction at %.0f m" % (name, min(off, 360.0 - off), join))
        if len(unknown) != 2:
            raise TrackError("%s: exactly two of its straights must be marked SOLVE (found %d)" % (name, len(unknown)))
        (first, a1), (second, a2) = unknown
        det = math.cos(a1) * math.sin(a2) - math.sin(a1) * math.cos(a2)
        if abs(det) < 1e-6:
            raise TrackError("%s: its two SOLVE straights point the same way" % name)
        dx, dy = x1 - x, y1 - y
        l1 = (dx * math.sin(a2) - dy * math.cos(a2)) / det
        l2 = (dy * math.cos(a1) - dx * math.sin(a1)) / det
        if l1 < 1.0 or l2 < 1.0:
            raise TrackError("%s: it reaches %.0f m only with a straight of %.1f m and one of %.1f m: change its fixed pieces" % (name, join, l1, l2))
        first["length"], second["length"] = l1, l2

        points, radii = [], []
        heading, x, y, d = h0, x0, y0, 0.0
        for piece in pieces:
            length = self._piece_length(piece)
            count = max(1, int(round(length / BRANCH_SAMPLE_M)))
            step = length / count
            turn = math.radians(piece["angle"]) / count if piece["kind"] == "arc" else 0.0
            radius = piece["radius"] if piece["kind"] == "arc" else float("inf")
            for _ in range(count):
                points.append((d, x, y, heading))
                radii.append(radius)
                chord = step if turn == 0.0 else 2.0 * radius * math.sin(abs(turn) / 2.0)
                x += chord * math.cos(heading + turn / 2.0)
                y += chord * math.sin(heading + turn / 2.0)
                heading += turn
                d += step
        points.append((d, x1, y1, h1))
        radii.append(float("inf"))
        return self._finish_branch({"index": index, "leave": leave, "join": join, "half": half, "pieces": pieces, "points": points,
                                    "length": d, "min_radius": min(radii)}, name)

    def _branch_from_points(self, file_name):
        """A branch whose centre line is given as points (same columns as a track's): a point every BRANCH_SAMPLE_M."""
        rows = _read_points(file_name)
        cum = [0.0]
        for a, b in zip(rows, rows[1:]):
            cum.append(cum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
        total = cum[-1]
        count = max(2, int(round(total / BRANCH_SAMPLE_M)))
        flat, heights = [], []
        for i in range(count + 1):
            d = total * i / count
            j = min(len(rows) - 2, max(0, bisect.bisect_right(cum, d) - 1))
            f = (d - cum[j]) / max(1e-9, cum[j + 1] - cum[j])
            flat.append((d, rows[j][0] + (rows[j + 1][0] - rows[j][0]) * f, rows[j][1] + (rows[j + 1][1] - rows[j][1]) * f))
            heights.append(rows[j][2] + (rows[j + 1][2] - rows[j][2]) * f)
        points, radii = [], []
        reach = max(1, int(round(POINT_CURVE_WINDOW_M / BRANCH_SAMPLE_M)))
        for i, (d, x, y) in enumerate(flat):
            a, b = flat[max(0, i - 1)], flat[min(count, i + 1)]
            points.append((d, x, y, math.atan2(b[2] - a[2], b[1] - a[1])))
        for i in range(len(points)):
            a, b = points[max(0, i - reach)], points[min(count, i + reach)]
            turn = abs((b[3] - a[3] + math.pi) % (2.0 * math.pi) - math.pi)
            radii.append((b[0] - a[0]) / turn if turn > 1e-6 else float("inf"))
        return {"half": sum(row[3] for row in rows) / len(rows) * 0.5, "points": points, "length": total,
                "min_radius": min(radii), "heights": heights}

    def _finish_branch(self, branch, name):
        """What every branch needs besides its centre line: where it runs beside the main road, and the wall openings."""
        leave, join, half, points, d = branch["leave"], branch["join"], branch["half"], branch["points"], branch["length"]

        # How far from each end its road still touches the main road: there a car may change between the two.
        def touches(point):
            lateral, s = self.lateral_near(point[1], point[2], leave - 20.0, join + 20.0)
            return abs(lateral) < self.edge(s, "R" if lateral > 0.0 else "L") + half
        from_start = next((p[0] for p in points if not touches(p)), d)
        from_end = next((d - p[0] for p in reversed(points) if not touches(p)), d)
        branch["junction"] = min(max(from_start, from_end) + BRANCH_JUNCTION_EXTRA_M, d * 0.45)
        branch["apart"] = (from_start, d - from_end)

        # The main road's wall is left out where the branch's road passes through it.
        for sign, side in ((-1.0, "L"), (1.0, "R")):
            for around, reach in ((leave, from_start), (join, from_end)):
                hit = [s for s in self._stations(around - reach - 40.0, around + reach + 40.0, BRANCH_SAMPLE_M)
                       if self._distance_to(points, *self.point(s, sign * self.edge(s, side))) < half]
                if hit:
                    # The kit builds a wall piece from each place that is not open to the next one (4 m on): the
                    # opening starts that much earlier, or the last piece before it would stand in the branch's road.
                    opening = (hit[0] - BRANCH_OPENING_BEFORE_M, hit[-1] + BRANCH_OPENING_AFTER_M, side)
                    self.open_edges.append(opening)
                    branch.setdefault("openings", []).append(opening)
        return branch

    @staticmethod
    def _stations(start, end, step):
        count = max(1, int((end - start) / step))
        return [start + (end - start) * i / count for i in range(count + 1)]

    @staticmethod
    def _distance_to(points, x, y):
        return min(math.hypot(p[1] - x, p[2] - y) for p in points)

    def lateral_near(self, x, y, start, end):
        """(sideways offset from the main line, place along it) of a point, looked for between two places of the lap."""
        best = None
        for s in self._stations(start, end, SAMPLE_M):
            _, sx, sy, heading, _, _ = self.sample(s)
            distance = math.hypot(x - sx, y - sy)
            if best is None or distance < best[0]:
                best = (distance, -(x - sx) * math.sin(heading) + (y - sy) * math.cos(heading), s)
        return best[1], best[2]

    def branch_wall_free(self, branch, d, sign):
        """True where a branch's wall on a side would stand ON the main road (near its two ends): none is built there."""
        apart_from, apart_to = branch["apart"]
        if apart_from + 30.0 < d < apart_to - 30.0:
            return False
        point = next(p for p in branch["points"] if p[0] >= d - 0.01)
        x = point[1] - math.sin(point[3]) * sign * (branch["half"] + WALL_THICK_M * 0.5)
        y = point[2] + math.cos(point[3]) * sign * (branch["half"] + WALL_THICK_M * 0.5)
        lateral, s = self.lateral_near(x, y, branch["leave"] - 20.0, branch["join"] + 20.0)
        # The branch's wall starts a little inside the main road's edge, so no slot is left between the two walls.
        return abs(lateral) < self.edge(s, "R" if lateral > 0.0 else "L") - BRANCH_WALL_INTO_MAIN_M

    # -- a track from points
    def _trace_points(self, file_name):
        """The centre line from the developer's points: samples every SAMPLE_M, with the radius measured there."""
        rows = _read_points(file_name)
        if math.hypot(rows[-1][0] - rows[0][0], rows[-1][1] - rows[0][1]) > 0.5:
            raise TrackError("%s: the centre line does not close (%.1f m between its ends)" % (
                file_name, math.hypot(rows[-1][0] - rows[0][0], rows[-1][1] - rows[0][1])))
        rows[-1] = rows[0]
        cum = [0.0]
        for a, b in zip(rows, rows[1:]):
            cum.append(cum[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
        self.length = cum[-1]
        count = int(round(self.length / SAMPLE_M))
        step = self.length / count
        flat, self._heights, self._point_widths, self._air = [], [], [], []
        for i in range(count):
            s = step * i
            j = min(len(rows) - 2, max(0, bisect.bisect_right(cum, s) - 1))
            f = (s - cum[j]) / max(1e-9, cum[j + 1] - cum[j])
            flat.append(tuple(rows[j][k] + (rows[j + 1][k] - rows[j][k]) * f for k in range(2)))
            self._heights.append(rows[j][2] + (rows[j + 1][2] - rows[j][2]) * f - rows[0][2])
            self._point_widths.append(rows[j][3] + (rows[j + 1][3] - rows[j][3]) * f)
            self._air.append(rows[j][4] > 0.5 and rows[j + 1][4] > 0.5)
        headings = [math.atan2(flat[(i + 1) % count][1] - flat[i - 1][1], flat[(i + 1) % count][0] - flat[i - 1][0]) for i in range(count)]
        reach = max(1, int(round(POINT_CURVE_WINDOW_M / step)))
        self.samples = []
        for i in range(count):
            turn = abs((headings[(i + reach) % count] - headings[i - reach] + math.pi) % (2.0 * math.pi) - math.pi)
            radius = 2.0 * reach * step / turn if turn > 1e-9 else float("inf")
            self.samples.append((step * i, flat[i][0], flat[i][1], headings[i], radius if radius < POINT_STRAIGHT_RADIUS_M else float("inf"), 0))
        self.stations = [sample[0] for sample in self.samples]
        self._step = step
        # What the kit resamples to its road pieces: the same line, closed.
        self.centre_line = flat + [flat[0]]

    def _runs(self, flags):
        """[(from m, to m)] of the stretches where a per-sample flag holds."""
        runs, start = [], None
        for i, flag in enumerate(list(flags) + [False]):
            if flag and start is None:
                start = i
            elif not flag and start is not None:
                runs.append((start * self._step, i * self._step))
                start = None
        return runs

    def _collect_points(self, spec):
        half = self.road_width * 0.5
        self.path = None
        # The road's width as the points give it, in steps: a stretch that differs from the track's width is a span.
        self.widths = []
        stepped = [round(width / POINT_WIDTH_STEP_M) * POINT_WIDTH_STEP_M for width in self._point_widths]
        for start, end in self._runs(abs(width - self.road_width) > POINT_WIDTH_STEP_M * 0.5 for width in stepped):
            inside = stepped[int(start / self._step):max(int(start / self._step) + 1, int(end / self._step))]
            extreme = min(inside) if sum(inside) / len(inside) < self.road_width else max(inside)
            # Its taper: how long the points take to reach that width.
            reached = next((k for k, width in enumerate(inside) if abs(width - extreme) < POINT_WIDTH_STEP_M), 0) * self._step
            taper = min(max(WIDTH_TAPER_MIN_M * 0.5, reached), (end - start) * 0.5)
            self.widths.append((start, end, extreme * 0.5, taper))

        self.strips, self.open_edges = [], []
        for side, spans in (("L", getattr(spec, "LEFT", ())), ("R", getattr(spec, "RIGHT", ()))):
            for start, end, edge in spans:
                if edge == "open":
                    self.open_edges.append((float(start), float(end), side))
                else:
                    surface, width = edge
                    self.strips.append((float(start), float(end), side, float(width), min(STRIP_TAPER_PER_M * width, (end - start) * 0.5), surface))
        self.rises = []
        self.waves = [tuple(wave) for wave in getattr(spec, "WAVES", ())]
        self.concave = [(start, end, float(depth), CONCAVE_BLEND_M) for start, end, depth in getattr(spec, "CONCAVE", ())]
        self.tunnels = [tuple(span) for span in getattr(spec, "TUNNELS", ())]
        self.patches = [tuple(patch) for patch in getattr(spec, "PATCHES", ())]
        self.obstacles = [tuple(rock) for rock in getattr(spec, "ROCKS", ())]
        # Jumps: where the points say the car flies there is no road. JUMPS may change one, by its number:
        #   dict(gap_to=m) ends the chasm earlier or later, dict(ramp=(from m, height m)) adds a ramp before it,
        #   dict(hub=m) puts a Turbo Hub there, dict(run_up=m) is where a fallen car is put back (metres before it).
        self.gaps, self.ramps, self.high_walls, self.zones = [], [], [], []
        changes = getattr(spec, "JUMPS", {})
        for index, (start, end) in enumerate(self._runs(self._air)):
            change = changes.get(index, {})
            end = float(change.get("gap_to", end))
            self.gaps.append((start, end, float(change.get("run_up", JUMP_RUN_UP_M))))
            if "ramp" in change:
                self.ramps.append((float(change["ramp"][0]), start, float(change["ramp"][1])))
            # (Track 12: cars that flew long left over the ordinary wall 120 to 230 m after the far side.)
            self.high_walls.append((start - POINT_JUMP_WALL_BEFORE_M, end + max(JUMP_WALL_AFTER_M, POINT_JUMP_WALL_AFTER_GAPS * (end - start)),
                                    POINT_JUMP_WALL_M))
            if "hub" in change:
                # hub_across: Turbo Hubs side by side from wall to wall (a pad is 8 m wide), so that no car put back
                # before the jump can pass beside the hub and fall again and again.
                for sideways in ((-JUMP_HUB_SPACING_M, 0.0, JUMP_HUB_SPACING_M) if change.get("hub_across") else (0.0,)):
                    self.zones.append(("TurboHub", float(change["hub"]), sideways))
                self.jump_hubs = getattr(self, "jump_hubs", []) + [float(change["hub"])]
        self.high_walls += [tuple(span) for span in getattr(spec, "HIGH_WALLS", ())]
        self.zones += [tuple(zone) for zone in getattr(spec, "ZONES", ())]
        self.zones = sorted(((kind, float(s), self._zone_sideways(s, sideways)) for kind, s, sideways in self.zones), key=lambda zone: zone[1])
        boxes = getattr(spec, "BOXES", ())
        rows = self._auto_box_rows() if boxes == "auto" else sorted(float(s) for s in boxes)
        self.box_rows = [(s, [share * self.half_width(s) for share in (BOX_ROW_OF_THREE if i % 2 == 0 else BOX_ROW_OF_TWO)])
                         for i, s in enumerate(rows)]

    def box_row_allowed(self, s):
        """The placement rules of an item box row, as check_rules has them."""
        half = self.road_width * 0.5
        if s < BOX_START_CLEAR_M or s > self.length - BOX_FINISH_CLEAR_M - GRID_STRAIGHT_M:
            return False
        if self.min_radius(s - 20.0, s + 20.0) < BOX_MIN_RADIUS_M or BOX_ROW_OF_THREE[-1] * self.half_width(s) + BOX_EDGE_ROOM_M > self.half_width(s):
            return False
        if any(abs(s - z) < BOX_ZONE_CLEAR_M for _, z, _ in self.zones):
            return False
        if any(start - 40.0 <= s <= end + BOX_AFTER_GAP_M for start, end, _ in self.gaps) or any(start <= s <= end for start, end, _ in self.ramps):
            return False
        # Nor in a jump's run-up, from its Turbo Hub on: a driver lining up for a box would miss the hub or the ramp.
        if any(hub - 30.0 <= s <= hub + 250.0 for hub in getattr(self, "jump_hubs", ())):
            return False
        if any(start - 10.0 <= s <= end + 10.0 for start, end in self.tunnels) or any(start - 10.0 <= s <= end + 10.0 for start, end, _, _ in self.concave):
            return False
        if any(start - 20.0 <= s <= end + 20.0 for start, end, _, _, _ in self.patches) or any(abs(s - at) < 40.0 for at, _, _ in self.obstacles):
            return False
        for start, end, side in self.open_edges:
            narrow = min(self.half_width(v) for v in (start, (start + end) * 0.5, end)) < half - 0.01
            if (narrow and start - BOX_BEFORE_OPEN_NARROW_M <= s <= end + BOX_AFTER_OPEN_NARROW_M) or start - 10.0 <= s <= end + 10.0:
                return False
        for branch_spec in getattr(self.spec, "BRANCHES", ()):
            if any(abs(s - branch_spec[key]) < BOX_ZONE_CLEAR_M + 20.0 for key in ("leave_at", "join_at")):
                return False
        return True

    def _auto_box_rows(self):
        """A row about every BOX_AUTO_SPACING_M, each at the first allowed place from there on."""
        rows, s = [], BOX_START_CLEAR_M
        while s < self.length:
            if self.box_row_allowed(s):
                rows.append(s)
                s += BOX_AUTO_SPACING_M
            else:
                s += 5.0
        return rows

    # -- geometry
    def _piece_length(self, piece):
        return piece["length"] if piece["kind"] == "line" else abs(piece["radius"] * math.radians(piece["angle"]))

    def _solve_lengths(self):
        """Lengths of the two SOLVE straights, so that the centre line ends where it starts."""
        heading, x, y, unknown = 0.0, 0.0, 0.0, []
        for piece in self.pieces:
            if piece["kind"] == "line":
                if piece["length"] == SOLVE:
                    unknown.append((piece, heading))
                else:
                    x += piece["length"] * math.cos(heading)
                    y += piece["length"] * math.sin(heading)
            else:
                turn = math.radians(piece["angle"])
                sign = 1.0 if turn >= 0.0 else -1.0
                x += piece["radius"] * sign * (math.sin(heading + turn) - math.sin(heading))
                y -= piece["radius"] * sign * (math.cos(heading + turn) - math.cos(heading))
                heading += turn
        turned = math.degrees(heading)
        if min(abs(abs(turned) - 360.0), abs(turned)) > 0.01:
            raise TrackError("the pieces turn %.2f degrees in all: a loop needs 360 (a figure of eight 0)" % turned)
        if not unknown:
            if math.hypot(x, y) > 0.5:
                raise TrackError("the loop does not close (%.1f m apart) and no straight is marked SOLVE" % math.hypot(x, y))
            return
        if len(unknown) != 2:
            raise TrackError("exactly two straights must be marked SOLVE (found %d)" % len(unknown))
        (first, h1), (second, h2) = unknown
        det = math.cos(h1) * math.sin(h2) - math.sin(h1) * math.cos(h2)
        if abs(det) < 1e-6:
            raise TrackError("the two SOLVE straights point the same way: they cannot close the loop")
        l1 = (-x * math.sin(h2) + y * math.cos(h2)) / det
        l2 = (-y * math.cos(h1) + x * math.sin(h1)) / det
        if l1 < 1.0 or l2 < 1.0:
            raise TrackError("the loop closes only with a straight of %.1f m and one of %.1f m: change the fixed pieces" % (l1, l2))
        first["length"], second["length"] = l1, l2

    def _trace(self):
        """Samples every SAMPLE_M: x, y, heading (radians), radius of the piece there (inf on a straight)."""
        self.starts, self.samples = [], []
        x = y = heading = s = 0.0
        for index, piece in enumerate(self.pieces):
            self.starts.append(s)
            length = self._piece_length(piece)
            count = max(1, int(round(length / SAMPLE_M)))
            step = length / count
            turn = math.radians(piece["angle"]) / count if piece["kind"] == "arc" else 0.0
            radius = piece["radius"] if piece["kind"] == "arc" else float("inf")
            for _ in range(count):
                self.samples.append((s, x, y, heading, radius, index))
                chord = step if turn == 0.0 else 2.0 * radius * math.sin(abs(turn) / 2.0)
                x += chord * math.cos(heading + turn / 2.0)
                y += chord * math.sin(heading + turn / 2.0)
                heading += turn
                s += step
        self.length = s
        self.stations = [sample[0] for sample in self.samples]
        if math.hypot(x, y) > 0.5:
            raise TrackError("the loop does not close: it ends %.2f m from its start" % math.hypot(x, y))

    def sample(self, s):
        return self.samples[max(0, bisect.bisect_right(self.stations, s % self.length) - 1)]

    def point(self, s, sideways=0.0):
        _, x, y, heading, _, _ = self.sample(s)
        return x - math.sin(heading) * sideways, y + math.cos(heading) * sideways

    # -- the kit's lists
    def _merged(self, key_of):
        """Runs of consecutive pieces with the same key (None = no run): [(from m, to m, key)]."""
        runs, current = [], None
        for index, piece in enumerate(self.pieces):
            key = key_of(piece)
            end = self.starts[index] + self._piece_length(piece)
            if current is not None and key == current[2]:
                current[1] = end
            else:
                current = None
                if key is not None:
                    current = [self.starts[index], end, key]
                    runs.append(current)
        return [tuple(run) for run in runs]

    def _collect(self):
        half = self.road_width * 0.5
        self.path = [("line", p["length"]) if p["kind"] == "line" else ("arc", p["radius"], p["angle"]) for p in self.pieces]

        self.widths = []
        for start, end, width in self._merged(lambda p: p.get("width")):
            taper = max(WIDTH_TAPER_MIN_M, WIDTH_TAPER_PER_M * abs(width * 0.5 - half))
            self.widths.append((start, end, width * 0.5, min(taper, (end - start) * 0.5)))

        self.strips, self.open_edges = [], []
        for side, key in (("L", "left"), ("R", "right")):
            runs = self._merged(lambda p: p.get(key) if isinstance(p.get(key), tuple) else None)
            # A run at the lap's end and one of the same ground at its start are one strip across the start line
            # (its end is then past the lap's length).
            if len(runs) > 1 and runs[0][0] == 0.0 and abs(runs[-1][1] - self.length) < 0.01 and runs[0][2] == runs[-1][2]:
                runs = runs[1:-1] + [(runs[-1][0], runs[0][1] + self.length, runs[0][2])]
            spans = [[start, end, min(STRIP_TAPER_PER_M * edge[1], (end - start) * 0.5), edge] for start, end, edge in runs]
            # Two strips that follow each other (grass, then sand) overlap by their tapers, so the ground beside
            # the road keeps its width there and the wall has no pinch: the wider strip at a place is the one seen.
            for first in spans:
                for second in spans:
                    if first is not second and abs((first[1] - second[0]) % self.length) < 0.01:
                        first[1] += first[2]
                        second[0] -= second[2]
            for start, end, taper, (surface, width) in spans:
                self.strips.append((start, end, side, float(width), taper, surface))
            for start, end, _ in self._merged(lambda p: "open" if p.get(key) == "open" else None):
                self.open_edges.append((start, end, side))

        # Consecutive pieces that rise (or that fall) are ONE smooth slope of their summed height.
        self.rises, self.waves, self.concave, self.tunnels = [], [], [], []
        for start, end, sign in self._merged(lambda p: (1 if p["rise"] > 0 else -1) if p.get("rise") else None):
            total = sum(p["rise"] for i, p in enumerate(self.pieces) if p.get("rise") and start - 0.01 <= self.starts[i] < end - 0.01)
            self.rises.append((start, end, float(total)))
        self.patches, self.obstacles, self.gaps, self.ramps, self.high_walls = [], [], [], [], []
        self.box_rows, self.zones = [], []
        for index, piece in enumerate(self.pieces):
            start = self.starts[index]
            end = start + self._piece_length(piece)
            if piece.get("waves"):
                self.waves.append((start, end, piece["waves"][0], piece["waves"][1]))
            if piece.get("concave"):
                self.concave.append((start, end, float(piece["concave"]), CONCAVE_BLEND_M))
            if piece.get("tunnel"):
                self.tunnels.append((start, end))
            for a, b, lat_a, lat_b, surface in piece.get("patches", ()):
                self.patches.append((start + a, start + b, lat_a, lat_b, surface))
            for at, sideways, radius in piece.get("rocks", ()):
                self.obstacles.append((start + at, sideways, radius))
            for kind, at, sideways in piece.get("zones", ()):
                self.zones.append((kind, start + at, sideways))
            jump = piece.get("jump")
            if jump:
                ramp_from, gap_from = start + jump["ramp_from"], start + jump["gap_from"]
                gap_to = gap_from + jump["gap_length"]
                big = jump["gap_length"] > JUMP_BIG_GAP_M
                self.ramps.append((ramp_from, gap_from, jump["ramp_height"]))
                self.gaps.append((gap_from, gap_to, JUMP_RUN_UP_M))
                self.high_walls.append((ramp_from, gap_to + JUMP_WALL_AFTER_M, JUMP_WALL_M))
                if big:
                    self.zones.append(("TurboHub", ramp_from - JUMP_HUB_BEFORE_RAMP_M, 0.0))
            for row, at in enumerate(piece.get("boxes", ())):
                self.box_rows.append(start + at)
        self.box_rows.sort()
        # In turn a row of three and a row of two, around the lap; sideways by the road's width at the row.
        self.box_rows = [(s, [share * self.half_width(s) for share in (BOX_ROW_OF_THREE if i % 2 == 0 else BOX_ROW_OF_TWO)])
                         for i, s in enumerate(self.box_rows)]
        # A zone "at the wall": at the road's edge on that side.
        self.zones = [(kind, s, self._zone_sideways(s, sideways)) for kind, s, sideways in self.zones]
        self.zones.sort(key=lambda zone: zone[1])

    def _zone_sideways(self, s, sideways):
        if sideways == "wallL":
            return -self.edge(s, "L")
        if sideways == "wallR":
            return self.edge(s, "R")
        return float(sideways)

    # -- what is where (as the race's track table answers)
    @staticmethod
    def _ramp(s, start, end, taper):
        """0..1: how much of a span's value holds at s (it comes on and goes off over its taper)."""
        if not start <= s <= end:
            return 0.0
        return 1.0 if taper <= 0.0 else min(1.0, (s - start) / taper, (end - s) / taper)

    def half_width(self, s):
        half = self.road_width * 0.5
        for start, end, span_half, taper in self.widths:
            share = self._ramp(s, start, end, taper)
            if share > 0.0:
                return half + (span_half - half) * share
        return half

    def strip(self, s, side):
        """(width m, surface) of the slow ground beside the road at s on a side; (0, None) without."""
        best = (0.0, None)
        s %= self.length
        for start, end, strip_side, width, taper, surface in self.strips:
            if strip_side == side:
                # A strip may begin before the start line or end after it.
                here = width * max(self._ramp(at, start, end, taper) for at in (s - self.length, s, s + self.length))
                if here > best[0]:
                    best = (here, surface)
        return best

    def edge(self, s, side):
        """Distance from the centre line to the wall (or the open edge) on a side."""
        return self.half_width(s) + self.strip(s, side)[0]

    def is_open(self, s, side):
        return any(edge_side == side and start <= s <= end for start, end, edge_side in self.open_edges)

    def in_gap(self, s):
        return any(start <= s < end for start, end, _ in self.gaps)

    def height(self, s):
        z = 0.0
        if self.from_points:
            position = (s % self.length) / self._step
            i = int(position) % len(self._heights)
            z = self._heights[i] + (self._heights[(i + 1) % len(self._heights)] - self._heights[i]) * (position - int(position))
            for (start, end, up), (_, gap_to, _) in zip(self.ramps, self.gaps):
                if start <= s <= end:
                    z += up * ((s - start) / (end - start)) ** 2
                elif end < s < gap_to:
                    z += up * (gap_to - s) / (gap_to - end)
        for start, end, up in self.rises:
            t = max(0.0, min(1.0, (s - start) / (end - start)))
            z += up * t * t * (3.0 - 2.0 * t)
        for start, end, amplitude, wavelength in self.waves:
            if start <= s <= end:
                z += amplitude * math.sin(2.0 * math.pi * (s - start) / wavelength)
        return z

    def min_radius(self, start, end):
        """Tightest radius between two places (they may lie past the lap's end: it wraps)."""
        tightest, s = float("inf"), start
        while s <= end:
            tightest = min(tightest, self.sample(s)[4])
            s += SAMPLE_M * 5.0
        return tightest


# ---------------------------------------------------------------- the rules
def check_rules(track):
    """Returns (errors, warnings): lists of texts. A track with an error is not built."""
    errors, warnings = [], []
    length = track.length
    half = track.road_width * 0.5

    if not LAP_MIN_M <= length <= LAP_MAX_M and not track.from_points:
        warnings.append("lap of %.0f m: outside %.0f to %.0f m (45 to 60 s)" % (length, LAP_MIN_M, LAP_MAX_M))
    if abs(track.height(length - 0.01)) > 0.05:
        errors.append("the rises do not add up to 0: the lap ends %.1f m above its start" % track.height(length - 0.01))

    # The grid: straight, default width, walls.
    s = length - (GRID_POINTS_M if track.from_points else GRID_STRAIGHT_M)
    while s < length:
        # The developer's shapes may come onto the line in a gentle bend, still a little narrower.
        if (track.sample(s)[4] < (GRID_POINTS_RADIUS_M if track.from_points else float("inf"))
                or abs(track.half_width(s) - half) > (0.5 if track.from_points else 0.01) or track.in_gap(s)
                or any(track.is_open(s, side) for side in "LR")):
            errors.append("the last %.0f m before the line (the grid) must be straight, of default width, with no open edge: not so at %.0f m" % (GRID_STRAIGHT_M, s))
            break
        s += SAMPLE_M
    if not track.from_points and track.pieces[0]["kind"] != "line":
        errors.append("the lap must start with a straight")
    if track.from_points:
        # The shape is the developer's: what the kit's test maps never had is reported, not refused.
        tightest = min((sample[4], sample[0]) for sample in track.samples)
        if tightest[0] < MIN_RADIUS_M:
            warnings.append("tightest corner: radius %.0f m at %.0f m (computer drivers were measured down to %.0f m)" % (tightest[0], tightest[1], MIN_RADIUS_M))
        steepest = max((abs(track.height(s + 5.0) - track.height(s - 5.0)) / 10.0, s) for s in track.stations[::5])
        if steepest[0] > 0.12:
            warnings.append("steepest slope: %.0f %% at %.0f m" % (steepest[0] * 100.0, steepest[1]))
        for start, end, _ in track.gaps:
            warnings.append("jump: no road from %.0f to %.0f m (%.0f m), the far side %.1f m %s" % (
                start, end, end - start, abs(track.height(end + 0.5) - track.height(start - 0.5)),
                "lower" if track.height(end + 0.5) < track.height(start - 0.5) else "higher"))
            if any(track.is_open(s, side) for s in (start - 20.0, start, end) for side in "LR"):
                errors.append("jump at %.0f m: needs high walls on both sides, an edge there is open" % start)

    for branch in track.branches:
        where = "branch %d (%.0f to %.0f m)" % (branch["index"] + 1, branch["leave"], branch["join"])
        if branch["min_radius"] < MIN_RADIUS_M:
            (warnings if track.from_points else errors).append("%s: a corner of radius %.0f m (the tightest measured is %.0f m)" % (where, branch["min_radius"], MIN_RADIUS_M))
        if branch["half"] * 2.0 < MIN_ROAD_WIDTH_M:
            errors.append("%s: %.0f m wide (the narrowest measured is %.0f m)" % (where, branch["half"] * 2.0, MIN_ROAD_WIDTH_M))
        if branch["length"] < BRANCH_MIN_LENGTH_M:
            errors.append("%s: only %.0f m long" % (where, branch["length"]))
        if branch["leave"] < (60.0 if track.from_points else BOX_START_CLEAR_M) or branch["join"] > length - GRID_STRAIGHT_M:
            errors.append("%s: it must leave %.0f m or more after the line and rejoin before the grid" % (where, BOX_START_CLEAR_M))
        if any(start <= s <= end for start, end, _ in track.gaps for s in (branch["leave"], branch["join"])) or any(
                start - 1.0 <= s <= end + 1.0 for start, end in track.tunnels for s in (branch["leave"], branch["join"])):
            errors.append("%s: an end of it lies in a chasm or a tunnel" % where)
        apart_from, apart_to = branch["apart"]
        if apart_to - apart_from < BRANCH_MIN_LENGTH_M * 0.5:
            errors.append("%s: it never leaves the main road by its own width" % where)
        # Away from its two ends it keeps clear of the main road (whole lap: it may pass near another part of it).
        for d, x, y, _ in branch["points"][::4]:
            if apart_from + 30.0 < d < apart_to - 30.0:
                lateral, s = track.lateral_near(x, y, 0.0, length)
                if abs(lateral) < track.edge(s, "R" if lateral > 0.0 else "L") + branch["half"] + 2.0 * WALL_THICK_M + BRANCH_CLEAR_M:
                    errors.append("%s: %.0f m along it, it runs into the main road at %.0f m" % (where, d, s))
                    break
        for kind, s, _ in track.zones:
            if any(abs(s - end) < ZONE_CLEAR_M for end in (branch["leave"], branch["join"])):
                errors.append("%s: %s at %.0f m is within %.0f m of where it leaves or rejoins" % (where, kind, s, ZONE_CLEAR_M))
        for s, _ in track.box_rows:
            if any(abs(s - end) < BOX_ZONE_CLEAR_M for end in (branch["leave"], branch["join"])):
                errors.append("%s: the box row at %.0f m is within %.0f m of where it leaves or rejoins" % (where, s, BOX_ZONE_CLEAR_M))

    for index, piece in enumerate(track.pieces):
        at = track.starts[index]
        if piece["kind"] == "arc" and piece["radius"] < MIN_RADIUS_M:
            errors.append("piece %d at %.0f m: radius %.0f m, computer drivers were measured down to %.0f m only" % (index, at, piece["radius"], MIN_RADIUS_M))
        if piece.get("width") and piece["width"] < MIN_ROAD_WIDTH_M:
            errors.append("piece %d at %.0f m: road %.0f m wide, computer drivers were measured down to %.0f m only" % (index, at, piece["width"], MIN_ROAD_WIDTH_M))
        for key in ("left", "right"):
            if isinstance(piece.get(key), tuple) and piece[key][0] not in SURFACE_COLOURS:
                errors.append("piece %d: unknown surface %s" % (index, piece[key][0]))
    for start, end, side, width, taper, surface in track.strips:
        if (end - start) * 0.5 < STRIP_TAPER_PER_M * width - 0.01:
            errors.append("strip of %s at %.0f to %.0f m is too short for its width of %.0f m (needs %.0f m)" % (surface, start, end, width, 2.0 * STRIP_TAPER_PER_M * width))
        if any(track.is_open(s, side) for s in (start, (start + end) * 0.5, end)):
            errors.append("strip at %.0f m: slow ground beside the road and an open edge on the same side" % start)

    # The road must not come near itself, except where it crosses over itself with enough height between.
    step = 8
    points = [(s, x, y) for s, x, y, _, _, _ in track.samples[::step]]
    for i, (s1, x1, y1) in enumerate(points):
        for s2, x2, y2 in points[i + 1:]:
            along = min(s2 - s1, length - (s2 - s1))
            if along < CROSSING_MIN_ALONG_M:
                continue
            room = max(track.edge(s1, "L"), track.edge(s1, "R")) + max(track.edge(s2, "L"), track.edge(s2, "R")) + 2.0 * WALL_THICK_M
            if math.hypot(x2 - x1, y2 - y1) < room and abs(track.height(s1) - track.height(s2)) < CROSSING_MIN_HEIGHT_M:
                errors.append("the road at %.0f m and at %.0f m lie on top of each other (less than %.0f m of height between)" % (s1, s2, CROSSING_MIN_HEIGHT_M))
                break
        else:
            continue
        break

    # Item box rows.
    zone_places = [s for _, s, _ in track.zones]
    for s, sideways in track.box_rows:
        where = "box row at %.0f m" % s
        if s < BOX_START_CLEAR_M or s > length - BOX_FINISH_CLEAR_M:
            errors.append("%s: too near the start line" % where)
        if track.min_radius(s - 20.0, s + 20.0) < BOX_MIN_RADIUS_M:
            errors.append("%s: in a corner (radius %.0f m)" % (where, track.min_radius(s - 20.0, s + 20.0)))
        if max(abs(v) for v in sideways) + BOX_EDGE_ROOM_M > track.half_width(s):
            errors.append("%s: does not fit the road there" % where)
        if any(abs(s - z) < BOX_ZONE_CLEAR_M for z in zone_places):
            errors.append("%s: nearer than %.0f m to a zone" % (where, BOX_ZONE_CLEAR_M))
        if any(start - 1.0 <= s <= end + BOX_AFTER_GAP_M for start, end, _ in track.gaps) or any(start <= s <= end for start, end, _ in track.ramps):
            errors.append("%s: on a ramp, a chasm or its landing" % where)
        for start, end, side in track.open_edges:
            narrow = min(track.half_width(v) for v in (start, (start + end) * 0.5, end)) < half - 0.01
            if narrow and start - BOX_BEFORE_OPEN_NARROW_M <= s <= end + BOX_AFTER_OPEN_NARROW_M:
                errors.append("%s: near the narrow part without walls at %.0f to %.0f m" % (where, start, end))

    # Zones.
    kinds = set(kind for kind, _, _ in track.zones)
    if "Magnetonium" in kinds and "DustVortex" in kinds:
        errors.append("Magnetonium and Dust Vortex on the same track (developer decision: never both)")
    jump_hubs = [ramp[0] - JUMP_HUB_BEFORE_RAMP_M for ramp in track.ramps] + list(getattr(track, "jump_hubs", ()))
    for index, (kind, s, sideways) in enumerate(track.zones):
        where = "%s at %.0f m" % (kind, s)
        if kind not in ZONE_TYPES:
            errors.append("%s: unknown zone type" % where)
        if abs(sideways) > track.half_width(s) + 0.01:
            errors.append("%s: beside the road" % where)
        if track.in_gap(s):
            errors.append("%s: in a chasm" % where)
        for other_kind, other, _ in track.zones[index + 1:]:
            both_magnets = kind == other_kind == "Magnetonium"
            hub_row = kind == other_kind == "TurboHub" and other == s     # a jump's hubs side by side
            if abs(other - s) < ZONE_CLEAR_M and not both_magnets and not hub_row:
                errors.append("%s: nearer than %.0f m to %s at %.0f m" % (where, ZONE_CLEAR_M, other_kind, other))
        if kind == "TurboHub" and not any(abs(s - hub) < 1.0 for hub in jump_hubs):
            if s < BOX_START_CLEAR_M:
                errors.append("%s: too near the start line" % where)
            tightest = track.min_radius(s, s + HUB_AHEAD_M)
            if tightest < HUB_TIGHT_RADIUS_M:
                errors.append("%s: a corner of radius %.0f m within %.0f m after it" % (where, tightest, HUB_AHEAD_M))
        if kind == "DustVortex" and (s < VORTEX_MIN_START_M or track.min_radius(s - 10.0, s + 10.0) < (BOX_MIN_RADIUS_M if track.from_points else float("inf"))):
            errors.append("%s: a Dust Vortex goes on a straight, at least %.0f m after the start" % (where, VORTEX_MIN_START_M))
        if kind == "Magnetonium":
            side = "R" if sideways > 0.0 else "L"
            if track.is_open(s, side) or track.strip(s, side)[0] > 0.0 or track.half_width(s) - abs(sideways) > MAGNET_WALL_REACH_M:
                errors.append("%s: a Magnetonium stands at a wall of the road (no open edge, no slow ground there)" % where)
        if kind == "WarpGate":
            if track.min_radius(s, s + WARP_AHEAD_M) < HUB_TIGHT_RADIUS_M or any(s <= start <= s + WARP_AHEAD_M for start, _, _ in track.gaps):
                errors.append("%s: a tight corner or a chasm within %.0f m after it" % (where, WARP_AHEAD_M))
        if kind == "MeteorCluster" and track.is_open(s, "L") and track.is_open(s, "R"):
            errors.append("%s: on a part without walls on both sides" % where)

    # Jumps.
    for (ramp_from, gap_from, _), (_, gap_to, run_up) in (() if track.from_points else zip(track.ramps, track.gaps)):
        where = "jump at %.0f m" % gap_from
        if track.min_radius(ramp_from - 100.0, gap_to + JUMP_WALL_AFTER_M) != float("inf"):
            errors.append("%s: not on a straight from 100 m before the ramp to %.0f m after the chasm (computer drivers do not know a jump)" % (where, JUMP_WALL_AFTER_M))
        if ramp_from < JUMP_MIN_START_M:
            errors.append("%s: in the first %.0f m, where the field is still packed" % (where, JUMP_MIN_START_M))
        if gap_from - run_up < BOX_START_CLEAR_M:
            errors.append("%s: its put-back spot is at or before the start line" % where)
        # A car put back after the hub would never get the hub's speed and fall again and again.
        if gap_to - gap_from > JUMP_BIG_GAP_M and gap_from - run_up > ramp_from - JUMP_HUB_BEFORE_RAMP_M - 20.0:
            errors.append("%s: its put-back spot must lie at least 20 m before its Turbo Hub" % where)
        if any(track.is_open(s, side) for s in (ramp_from, gap_from, gap_to) for side in "LR"):
            errors.append("%s: needs high walls on both sides, an edge there is open" % where)

    # Concave road.
    for start, end, _, _ in track.concave:
        where = "concave road at %.0f to %.0f m" % (start, end)
        s = start
        while s <= end:
            if any(track.is_open(s, side) or track.strip(s, side)[0] > 0.0 for side in "LR"):
                errors.append("%s: needs walls at the road on both sides" % where)
                break
            s += SAMPLE_M * 5.0
        for a, b, _, _, surface in track.patches:
            if a <= end + CONCAVE_PUDDLE_CLEAR_M and b >= start:
                errors.append("%s: slow ground on the road (%s at %.0f m) on it or within %.0f m after it" % (where, surface, a, CONCAVE_PUDDLE_CLEAR_M))
    return errors, warnings


# ---------------------------------------------------------------- report and picture
def report(track, errors, warnings):
    lines = ["%s (%s)" % (track.name, track.display_name),
             "  lap %.0f m, about %.0f s (estimate: %.0f m/s, a Hard computer driver alone)" % (track.length, track.length / ESTIMATE_SPEED_MPS, ESTIMATE_SPEED_MPS),
             "  road %.0f m wide, %d laps" % (track.road_width, track.default_laps), "  pieces:"]
    for start, end, up in track.rises:
        lines.insert(-1, "  slope %+.0f m from %.0f to %.0f m (steepest %.1f %%)" % (up, start, end, abs(up) * 150.0 / (end - start)))
    for index, piece in enumerate(track.pieces):
        shape = "straight %.0f m" % piece["length"] if piece["kind"] == "line" else "arc R %.0f m, %+.0f degrees (%.0f m)" % (
            piece["radius"], piece["angle"], track._piece_length(piece))
        extras = ["%s=%s" % (key, piece[key]) for key in ("width", "left", "right", "rise", "waves", "concave", "tunnel") if piece.get(key)]
        lines.append("    %2d  from %6.0f m  %s  %s" % (index, track.starts[index], shape, " ".join(extras)))
    if track.from_points:
        lines.append("  height %.1f to %.1f m" % (min(track._heights), max(track._heights)))
        # Where a row of boxes or a Turbo Hub could go, and the corners, for whoever places the content.
        straight = track._runs(sample[4] >= BOX_MIN_RADIUS_M for sample in track.samples)
        lines.append("  straight enough for boxes (radius %.0f m or more, 60 m or longer): %s" % (
            BOX_MIN_RADIUS_M, ", ".join("%.0f-%.0f" % run for run in straight if run[1] - run[0] >= 60.0)))
        hubs = track._runs(track.min_radius(s, s + HUB_AHEAD_M) >= HUB_TIGHT_RADIUS_M for s in track.stations)
        lines.append("  a Turbo Hub may stand at: %s" % (", ".join("%.0f-%.0f" % run for run in hubs if run[1] - run[0] >= 10.0) or "nowhere"))
        for start, end in track._runs(sample[4] < 120.0 for sample in track.samples):
            if end - start >= 15.0:
                inside = [sample for sample in track.samples if start <= sample[0] <= end]
                turned = sum(math.degrees((q[3] - p[3] + math.pi) % (2.0 * math.pi) - math.pi) for p, q in zip(inside, inside[1:]))
                lines.append("    corner %5.0f-%5.0f m  radius %4.0f m  %s %4.0f deg  road %.0f m  height %+.0f m" % (
                    start, end, min(s[4] for s in inside), "right" if turned > 0 else "left ", abs(turned), 2.0 * track.half_width((start + end) * 0.5), track.height((start + end) * 0.5)))
    for branch in track.branches:
        lines.append("  branch %d: leaves at %.0f m, rejoins at %.0f m; %.0f m long (the main road between them %.0f m), %.0f m wide, tightest radius %.0f m" % (
            branch["index"] + 1, branch["leave"], branch["join"], branch["length"], branch["join"] - branch["leave"], branch["half"] * 2.0, branch["min_radius"]))
        lines.append("    beside the main road for its first %.0f m and its last %.0f m; a car may change line within %.0f m of each end" % (
            branch["apart"][0], branch["length"] - branch["apart"][1], branch["junction"]))
        for piece in branch["pieces"]:
            lines.append("      %s" % ("straight %.0f m" % piece["length"] if piece["kind"] == "line" else "arc R %.0f m, %+.0f degrees (%.0f m)" % (
                piece["radius"], piece["angle"], track._piece_length(piece))))
    lines.append("  item box rows (%d): %s" % (len(track.box_rows), ", ".join("%.0f m (%d)" % (s, len(v)) for s, v in track.box_rows)))
    lines.append("  zones (%d):" % len(track.zones))
    for kind, s, sideways in track.zones:
        lines.append("    %-14s %6.0f m, %+.1f m sideways" % (kind, s, sideways))
    for text in warnings:
        lines.append("  WARNING: " + text)
    for text in errors:
        lines.append("  ERROR: " + text)
    lines.append("  rules: %s" % ("%d broken" % len(errors) if errors else "all kept"))
    return "\n".join(lines)


def write_svg(track, path):
    """The track from above: road, slow ground, walls (dark), open edges (red, dashed), boxes, zones."""
    step = 4.0
    count = int(track.length / step)
    stations = [track.length * i / count for i in range(count + 1)]
    outline = [track.point(s, sign * (track.edge(s, side) + WALL_THICK_M)) for s in stations for sign, side in ((-1.0, "L"), (1.0, "R"))]
    margin = 60.0
    min_x, max_x = min(p[0] for p in outline) - margin, max(p[0] for p in outline) + margin
    min_y, max_y = min(p[1] for p in outline) - margin, max(p[1] for p in outline) + margin
    scale = 1500.0 / (max_x - min_x)

    def px(point):
        return "%.1f,%.1f" % ((point[0] - min_x) * scale, (point[1] - min_y) * scale)

    def quad(s1, s2, a1, b1, a2, b2, fill):
        return '<polygon points="%s %s %s %s" fill="%s" stroke="%s" stroke-width="0.6"/>' % (
            px(track.point(s1, a1)), px(track.point(s1, b1)), px(track.point(s2, b2)), px(track.point(s2, a2)), fill, fill)

    def line(p1, p2, colour, width, dash=""):
        return '<path d="M%s L%s" stroke="%s" stroke-width="%.1f" fill="none"%s/>' % (
            px(p1), px(p2), colour, width, ' stroke-dasharray="%s"' % dash if dash else "")

    # A viewBox and no fixed size: the picture fits the window it is opened in.
    out = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1500 %.0f" font-family="sans-serif">' % ((max_y - min_y) * scale + 70.0),
           '<rect width="100%" height="100%" fill="#1d2430"/>']
    for s1, s2 in zip(stations, stations[1:]):
        mid = (s1 + s2) * 0.5
        h1, h2 = track.half_width(s1), track.half_width(s2)
        for sign, side in ((-1.0, "L"), (1.0, "R")):
            (w1, surface), (w2, surface2) = track.strip(s1, side), track.strip(s2, side)
            if max(w1, w2) > 0.05:
                out.append(quad(s1, s2, sign * h1, sign * (h1 + w1), sign * h2, sign * (h2 + w2), SURFACE_COLOURS.get(surface or surface2, "#555")))
        if not track.in_gap(mid):
            out.append(quad(s1, s2, -h1, h1, -h2, h2, track.road_colour))
        for sign, side in ((-1.0, "L"), (1.0, "R")):
            p1, p2 = track.point(s1, sign * track.edge(s1, side)), track.point(s2, sign * track.edge(s2, side))
            if track.is_open(mid, side):
                out.append(line(p1, p2, "#ff3b30", 2.0, "5,4"))
            else:
                out.append(line(p1, p2, "#f4f4f4" if any(a <= mid <= b for a, b, _ in track.high_walls) else "#0c0f14", 2.2))
    for branch in track.branches:
        points, half = branch["points"], branch["half"]

        def side_point(point, sideways):
            return point[1] - math.sin(point[3]) * sideways, point[2] + math.cos(point[3]) * sideways
        for a, b in zip(points, points[1:]):
            out.append('<polygon points="%s %s %s %s" fill="%s" stroke="%s" stroke-width="0.6"/>' % (
                px(side_point(a, -half)), px(side_point(a, half)), px(side_point(b, half)), px(side_point(b, -half)), track.road_colour, track.road_colour))
        for a, b in zip(points, points[1:]):
            for sign in (-1.0, 1.0):
                if not track.branch_wall_free(branch, (a[0] + b[0]) * 0.5, sign):
                    out.append(line(side_point(a, sign * half), side_point(b, sign * half), "#0c0f14", 2.2))
        middle = points[len(points) // 2]
        out.append('<text x="%.1f" y="%.1f" fill="#ffd60a" font-size="20" text-anchor="middle">branch %d, %.0f m</text>' % (
            (middle[1] - min_x) * scale, (middle[2] - min_y) * scale - 14.0, branch["index"] + 1, branch["length"]))
    for a, b, lat_a, lat_b, surface in track.patches:
        s = a
        while s < b:
            out.append(quad(s, min(b, s + step), lat_a, lat_b, lat_a, lat_b, SURFACE_COLOURS.get(surface, "#555")))
            s += step
    for start, end in track.tunnels:
        s = start
        while s < end:
            out.append(line(track.point(s, -track.half_width(s)), track.point(s, track.half_width(s)), "#000000", 1.5))
            s += 8.0
    for at, sideways, radius in track.obstacles:
        x, y = track.point(at, sideways)
        out.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#5a5148" stroke="#000"/>' % ((x - min_x) * scale, (y - min_y) * scale, radius * scale))
    out.append(line(track.point(0.0, -track.half_width(0.0)), track.point(0.0, track.half_width(0.0)), "#ffffff", 4.0))
    for s in range(0, int(track.length), 200):
        # On the outside of the loop: left of a clockwise track, right of an anticlockwise one.
        outside = "L" if sum(p.get("angle", 0.0) for p in track.pieces) >= 0.0 else "R"
        x, y = track.point(s, (track.edge(s, outside) + 26.0) * (-1.0 if outside == "L" else 1.0))
        label = "%d m" % s + (" (%+.0f)" % track.height(s) if track.rises else "")
        out.append('<text x="%.1f" y="%.1f" fill="#9fb0c8" font-size="20" text-anchor="middle">%s</text>' % ((x - min_x) * scale, (y - min_y) * scale + 4.0, label))
    for s, sideways in track.box_rows:
        for value in sideways:
            x, y = track.point(s, value)
            out.append('<rect x="%.1f" y="%.1f" width="7" height="7" fill="#ffd60a" stroke="#000" stroke-width="0.8"/>' % ((x - min_x) * scale - 3.5, (y - min_y) * scale - 3.5))
    for kind, s, sideways in track.zones:
        x, y = track.point(s, sideways)
        out.append('<circle cx="%.1f" cy="%.1f" r="8" fill="%s" stroke="#fff" stroke-width="1.5"/>' % ((x - min_x) * scale, (y - min_y) * scale, ZONE_COLOURS.get(kind, "#888")))
    # Driving direction: an arrow on the start straight.
    out.append(line(track.point(20.0), track.point(60.0), "#ffffff", 2.0))
    out.append('<polygon points="%s %s %s" fill="#ffffff"/>' % (px(track.point(68.0)), px(track.point(58.0, -4.0)), px(track.point(58.0, 4.0))))

    bottom = (max_y - min_y) * scale
    out.append('<text x="16" y="28" fill="#fff" font-size="26">%s  "%s"   lap %.0f m, about %.0f s (estimate)   road %.0f m</text>' % (
        track.name, track.display_name, track.length, track.length / ESTIMATE_SPEED_MPS, track.road_width))
    legend = [("#ffd60a", "item boxes")] + [(ZONE_COLOURS[k], k) for k in ZONE_TYPES if any(z[0] == k for z in track.zones)]
    legend += [(SURFACE_COLOURS[n], n) for n in SURFACE_COLOURS if any(st[5] == n for st in track.strips) or any(p[4] == n for p in track.patches)]
    legend += [("#5a5148", "rock / island")] if track.obstacles else []
    legend += [("#0c0f14", "wall"), ("#ff3b30", "open edge (red, dashed)")] if track.open_edges else [("#0c0f14", "wall")]
    x = 16.0
    for colour, text in legend:
        out.append('<rect x="%.0f" y="%.0f" width="20" height="20" fill="%s" stroke="#fff" stroke-width="0.8"/>' % (x, bottom + 26.0, colour))
        out.append('<text x="%.0f" y="%.0f" fill="#dfe7f2" font-size="22">%s</text>' % (x + 28.0, bottom + 44.0, text))
        x += 60.0 + 12.5 * len(text)
    out.append("</svg>")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as handle:
        handle.write("\n".join(out))


def load_track(name):
    if SCRIPT_DIR not in sys.path:
        sys.path.insert(0, SCRIPT_DIR)
    return Track(importlib.import_module("%s.%s" % (TRACKS_PACKAGE, name)))


def main(arguments):
    if not arguments:
        print("usage: python build_level_track.py track_01 [track_02 ...]")
        return 2
    failed = False
    for name in arguments:
        try:
            track = load_track(name)
        except TrackError as error:
            print("%s: ERROR: %s" % (name, error))
            failed = True
            continue
        errors, warnings = check_rules(track)
        print(report(track, errors, warnings))
        picture = os.path.normpath(os.path.join(PREVIEW_DIR, "%s.svg" % track.name))
        write_svg(track, picture)
        print("  picture: %s" % picture)
        failed = failed or bool(errors)
    return 1 if failed else 0


# ---------------------------------------------------------------- building the map in Unreal
def _hex_colour(text):
    """'#rrggbb' as a linear colour (the picture's colours are sRGB)."""
    import unreal
    r, g, b = (int(text[i:i + 2], 16) / 255.0 for i in (1, 3, 5))
    return unreal.LinearColor(r ** 2.2, g ** 2.2, b ** 2.2, 1.0)


def _material(unreal, name, colour):
    """A placeholder material in one colour; an existing one is left as it is."""
    folder, parent_path = "/Game/VFX/Surfaces", "/Game/VFX/M_VehiclePlaceholder"
    path = "%s/%s" % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.EditorAssetLibrary.load_asset(path)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = unreal.EditorAssetLibrary.load_asset(parent_path)
    if material is None or parent is None:
        unreal.log_error("could not create %s" % path)
        return None
    unreal.MaterialEditingLibrary.set_material_instance_parent(material, parent)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(material, "Colour", colour)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    unreal.log_warning("created: %s" % path)
    return material


def _ensure_surfaces(unreal, track):
    """Creates the surface assets this track uses that do not exist yet (see EXTRA_SURFACES). Returns False if one is missing."""
    names = set(strip[5] for strip in track.strips) | set(patch[4] for patch in track.patches)
    for name in sorted(names):
        path = "/Game/Data/Surfaces/DA_Surface_%s" % name
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            continue
        values = EXTRA_SURFACES.get(name)
        if values is None:
            unreal.log_error("no surface asset %s and no values for it" % path)
            return False
        asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "DA_Surface_%s" % name, "/Game/Data/Surfaces", unreal.TrackSurfaceDefinition, unreal.DataAssetFactory())
        colour = unreal.LinearColor(values["colour"][0], values["colour"][1], values["colour"][2], 1.0)
        for key, value in values.items():
            asset.set_editor_property(key, colour if key == "colour" else value)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        unreal.log_warning("created: %s" % path)
        _material(unreal, "MI_Surface_%s" % name, colour)
    return True


def _build_branches(unreal, kit, track):
    """Road and walls of every branch, and the branch lines in the race line actor (what the race reads)."""
    if not track.branches:
        return
    gen = kit.track
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actor = kit.find_spline_actor(sub)
    spline = actor.get_component_by_class(unreal.SplineComponent)
    pts, length = gen.build_centerline()
    count = len(pts)
    cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")

    def spline_distance(metres):
        # As the kit does for its strips: spline point i is centre line point i.
        position = (metres % length) / length * count
        index = int(position) % count
        here = spline.get_distance_along_spline_at_spline_point(index)
        after = spline.get_distance_along_spline_at_spline_point(index + 1) if index + 1 < count else spline.get_spline_length()
        return here + (after - here) * (position - int(position))

    spans = []
    for branch in track.branches:
        points, half, total = branch["points"], branch["half"], branch["length"]
        # Height: from the main road's at the place it leaves to the main road's at the place it rejoins.
        z_from, z_to = gen.sample_at(pts, length, branch["leave"])[0][2], gen.sample_at(pts, length, branch["join"])[0][2]

        def height(d):
            share = d / total
            return z_from + (z_to - z_from) * share * share * (3.0 - 2.0 * share)
        world = [(p[1], p[2], height(p[0])) for p in points]
        if "heights" in branch:
            # Its own heights (from its points), shifted so that both ends meet the main road.
            given = branch["heights"]
            first, last = z_from - given[0], z_to - given[-1]
            world = [(p[1], p[2], given[i] + first + (last - first) * p[0] / total) for i, p in enumerate(points)]
        folder = "%s/Branch%d" % (kit.FOLDER, branch["index"] + 1)
        for i, (a, b) in enumerate(zip(world, world[1:])):
            dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
            flat = math.hypot(dx, dy)
            yaw, pitch = math.degrees(math.atan2(dy, dx)), math.degrees(math.atan2(dz, flat))
            mid = ((a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5, (a[2] + b[2]) * 0.5)
            seg_len = math.hypot(flat, dz)
            # In the road's folder, so it gets the road's colour with the rest.
            gen._spawn_box(sub, cube, (mid[0], mid[1], mid[2] - gen.ROAD_THICK_M * 0.5 + BRANCH_ROAD_LIFT_M), yaw, pitch,
                           (seg_len * SEGMENT_OVERLAP, 2.0 * half, gen.ROAD_THICK_M), "BranchRoad%d_%03d" % (branch["index"] + 1, i), "%s/Road" % kit.FOLDER)
            right = (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))
            for sign, name in ((-1.0, "L"), (1.0, "R")):
                if track.branch_wall_free(branch, (points[i][0] + points[i + 1][0]) * 0.5, sign):
                    continue
                off = sign * (half + gen.WALL_THICK_M * 0.5)
                gen._spawn_box(sub, cube, (mid[0] + right[0] * off, mid[1] + right[1] * off, mid[2] + gen.WALL_HEIGHT_M * 0.5 - gen.ROAD_THICK_M * 0.5),
                               yaw, pitch, (seg_len * 1.3, gen.WALL_THICK_M, gen.WALL_HEIGHT_M), "BranchWall%s%d_%03d" % (name, branch["index"] + 1, i), folder)
        span = unreal.TrackBranchSpan()
        span.set_editor_property("start_distance", spline_distance(branch["leave"]))
        span.set_editor_property("end_distance", spline_distance(branch["join"]))
        span.set_editor_property("points", [unreal.Vector(x * gen.UU, y * gen.UU, z * gen.UU) for x, y, z in world])
        span.set_editor_property("half_width", half * gen.UU)
        span.set_editor_property("junction_length", branch["junction"] * gen.UU)
        spans.append(span)
    actor.set_editor_property("branches", spans)
    unreal.log_warning("branches built: %d" % len(spans))


def _place_content(unreal, kit, track, theme):
    """Road colour, kerbs, item box rows and zones, on the map the kit has just built."""
    gen = kit.track
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    pts, length = gen.build_centerline()
    cube = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
    road = _material(unreal, "MI_Road_%s" % theme, _hex_colour(track.road_colour))
    kerb = _material(unreal, "MI_Kerb_%s" % theme, unreal.LinearColor(KERB_COLOUR[0], KERB_COLOUR[1], KERB_COLOUR[2], 1.0))

    road_folder = "%s/Road" % kit.FOLDER
    for actor in sub.get_all_level_actors():
        if road is not None and isinstance(actor, unreal.StaticMeshActor) and str(actor.get_folder_path()) == road_folder:
            actor.static_mesh_component.set_material(0, road)

    def place(s, sideways, up):
        pos, yaw = gen.sample_at(pts, length, s)
        right = (-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)))
        return (pos[0] + right[0] * sideways, pos[1] + right[1] * sideways, pos[2] + up), yaw

    # Kerbs along the road's edge where ground lies beside it: no collision, a car drives over them.
    step = length / len(pts)
    kerbs = 0
    for i in range(0, len(pts), 2):
        s = (i + 0.5) * step
        a, b = pts[i], pts[(i + 1) % len(pts)]
        pitch = math.degrees(math.atan2(b[2] - a[2], math.hypot(b[0] - a[0], b[1] - a[1])))
        for sign, side in ((-1.0, "L"), (1.0, "R")):
            if track.strip(s, side)[0] < 1.0 or track.in_gap(s):
                continue
            loc, yaw = place(s, sign * (track.half_width(s) - KERB_WIDTH_M * 0.5), KERB_HEIGHT_M * 0.5)
            actor = gen._spawn_box(sub, cube, loc, yaw, pitch, (step, KERB_WIDTH_M, KERB_HEIGHT_M), "Kerb%s_%03d" % (side, i), kit.FOLDER + "/Kerbs")
            actor.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
            if kerb is not None:
                actor.static_mesh_component.set_material(0, kerb)
            kerbs += 1

    for index, (s, sideways) in enumerate(track.box_rows):
        loc, yaw = place(s, 0.0, gen.ITEM_BOX_HOVER_M)
        cluster = sub.spawn_actor_from_class(unreal.ItemBoxCluster, unreal.Vector(loc[0] * gen.UU, loc[1] * gen.UU, loc[2] * gen.UU),
                                             unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        cluster.set_actor_label("ItemBoxCluster_%02d" % index)
        cluster.set_folder_path(kit.FOLDER + "/ItemBoxes")
        cluster.set_editor_property("lateral_offsets", [value * gen.UU for value in sideways])

    for index, (kind, s, sideways) in enumerate(track.zones):
        definition = unreal.EditorAssetLibrary.load_asset("/Game/Data/Zones/DA_Zone_%s" % kind)
        if definition is None:
            unreal.log_error("no zone type %s: zone at %.0f m left out" % (kind, s))
            continue
        loc, yaw = place(s, sideways, 0.0)
        zone = sub.spawn_actor_from_class(unreal.TrackZone, unreal.Vector(loc[0] * gen.UU, loc[1] * gen.UU, loc[2] * gen.UU),
                                          unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw))
        zone.set_actor_label("Zone_%02d_%s" % (index, kind))
        zone.set_folder_path(kit.FOLDER + "/Zones")
        zone.set_editor_property("definition", definition)
    unreal.log_warning("content placed: %d kerbs, %d item box rows, %d zones" % (kerbs, len(track.box_rows), len(track.zones)))


def build_in_unreal(name):
    """Builds the map and the track definition of one level track with the kit's code."""
    import unreal
    try:
        track = load_track(name)
    except TrackError as error:
        unreal.log_error("%s: %s" % (name, error))
        return
    errors, warnings = check_rules(track)
    for line in report(track, errors, warnings).split("\n"):
        unreal.log_warning(line)
    if errors:
        unreal.log_error("%s breaks %d rules: not built" % (name, len(errors)))
        return
    if not _ensure_surfaces(unreal, track):
        return

    os.environ["CH_ELEMENTS_NO_MAIN"] = "1"
    import create_track_elements as kit
    kit.MAP_PATH = "/Game/Maps/%s" % track.name
    kit.TRACK_ASSET = "DA_%s" % track.name
    kit.TRACK_DISPLAY_NAME = track.display_name
    kit.DEFAULT_LAPS = track.default_laps
    kit.FOLDER = track.name
    kit.PATH = track.path
    kit.TRACK_WIDTH_M = track.road_width
    kit.SEGMENT_OVERLAP = SEGMENT_OVERLAP
    kit.HILLS = []
    kit.ITEM_BOX_SPOTS = []          # box rows and zones are placed by this script
    kit.TURBO_HUBS = []
    kit.STRIPS, kit.WIDTHS, kit.OPEN_EDGES = track.strips, track.widths, track.open_edges
    kit.PATCHES, kit.OBSTACLES, kit.GAPS, kit.RAMPS = track.patches, track.obstacles, track.gaps, track.ramps
    kit.RISES, kit.WAVES, kit.CONCAVE, kit.TUNNELS, kit.HIGH_WALLS = track.rises, track.waves, track.concave, track.tunnels, track.high_walls

    exists = unreal.EditorAssetLibrary.does_asset_exist(kit.MAP_PATH)
    if exists and os.environ.get("CH_TRACK_REBUILD", "") != "1":
        unreal.log_warning("exists, left as it is: %s (CH_TRACK_REBUILD=1 rebuilds its track actors)" % kit.MAP_PATH)
    else:
        world = unreal.EditorLoadingAndSavingUtils.load_map(kit.MAP_PATH) if exists else unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        if world is None:
            unreal.log_error("could not open a map for %s" % kit.MAP_PATH)
            return
        if not exists:
            world.get_world_settings().set_editor_property("default_game_mode", unreal.RaceGameMode)
            kit.add_lights()
        kit.apply_layout()
        if track.from_points:
            # The developer's centre line and heights, in place of the kit's lines, arcs and rises.
            kit.track.PATH = None
            kit.track.CENTERLINE = track.centre_line
            kit.track.HEIGHT_FN = lambda s, lap: track.height(s * track.length / lap)
        kit.track.build_in_unreal()
        kit.build_terrain(unreal.get_editor_subsystem(unreal.EditorActorSubsystem))
        _build_branches(unreal, kit, track)
        _place_content(unreal, kit, track, getattr(track, "theme", track.name))
        if unreal.EditorLoadingAndSavingUtils.save_map(world, kit.MAP_PATH):
            unreal.log_warning("%s: %s" % ("rebuilt" if exists else "created", kit.MAP_PATH))
        else:
            unreal.log_error("saving %s failed" % kit.MAP_PATH)
            return
    kit.create_track_definition()


try:
    import unreal as _unreal_editor
except ImportError:
    _unreal_editor = None

if _unreal_editor is not None:
    # The track files import this module for straight() and arc(): that import must not start a second build.
    if os.environ.get("CH_LEVEL_TRACK_RUNNING") == "1":
        pass
    elif os.environ.get("CH_LEVEL_TRACK"):
        os.environ["CH_LEVEL_TRACK_RUNNING"] = "1"
        build_in_unreal(os.environ["CH_LEVEL_TRACK"])
    else:
        _unreal_editor.log_error("build_level_track.py: set CH_LEVEL_TRACK to the track file's name (track_01)")
elif __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
