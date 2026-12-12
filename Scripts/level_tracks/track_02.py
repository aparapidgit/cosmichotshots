"""
track_02.py  -  Level track 2: "Crystal Falls", world Emerald Haven (Cosmic Hotshots)

The developer's concept for the second track (a plan view and a picture, 2026-12-12): a road through the
jungle around a river with waterfalls, yellow crystals in the insides of its corners, barriers at the road
all the way round (no ground beside it: past the barrier is jungle, rock or the river), three bridges, and
the MAGNETONIUM, a dark magnetic crystal that hangs at the rock wall and pulls the cars towards it.
Clockwise. Its parts, in driving order from the start line (as on the plan view, which has the start at the
bottom and the first bridge to its left):
  start straight
  River Bridge       the first bridge, a gentle hump, a little narrower; a Turbo Hub as it begins
  jungle esses       up the left side: a right-hander, then a wide right-left-right, climbing
  Waterfall Cave     the corner at the top left: the road passes BEHIND the waterfall under the rock
                     (a tunnel in a corner); a magnetic crystal hangs at its outside wall; spray from the
                     fall leaves a puddle on the inside half of the road after it
  Crystal Bridge     the long bridge across the top, a hump, a little narrower; an Energy Dock on it
  ruins serpentine   three hairpins down the right side, through the overgrown ruins (buildings, a glass
                     dome; the concept's later picture): right, left, right; a magnetic crystal at the wall
                     of the second leg
  last corner        a wide right-hander back to the start straight
Zones: three Turbo Hubs, one Energy Dock, Magnetonium in two places (one crystal each: a pair of them tipped
cars over that had just been hit). No Dust Vortex (never both on a track).

Check it and draw it (no Unreal needed):  python Scripts/build_level_track.py track_02
"""
from build_level_track import SOLVE, arc, straight

NAME = "Track_L02"
DISPLAY_NAME = "Crystal Falls"
ROAD_WIDTH_M = 28.0
ROAD_COLOUR = "#b9b4ae"          # warm grey stone, as in the concept picture
DEFAULT_LAPS = 3
THEME = "CrystalFalls"           # names the road and kerb materials

BRIDGE_WIDTH_M = 22.0

# Clockwise: a positive angle turns right. The last piece holds the grid.
PIECES = [
    straight(150.0),
    # River Bridge.
    straight(55.0, width=BRIDGE_WIDTH_M, rise=3.0, zones=[("TurboHub", 10.0, 0.0)]),
    straight(55.0, width=BRIDGE_WIDTH_M, rise=-3.0, boxes=[25.0]),
    # Up the left side.
    arc(100.0, 90.0, rise=3.0),
    straight(SOLVE, rise=2.0, zones=[("TurboHub", 15.0, 0.0)]),
    arc(130.0, 35.0, rise=3.0),
    arc(130.0, -70.0, rise=4.0),
    arc(130.0, 35.0, rise=2.0),
    # Waterfall Cave: behind the fall, under the rock.
    arc(130.0, 90.0, tunnel=True, zones=[("Magnetonium", 100.0, "wallL")]),
    straight(70.0, patches=[(10.0, 55.0, 1.0, 14.0, "Water")]),
    # Crystal Bridge.
    straight(SOLVE, boxes=[30.0]),
    straight(70.0, width=BRIDGE_WIDTH_M, rise=4.0, zones=[("EnergyDock", 60.0, 0.0)]),
    straight(70.0, width=BRIDGE_WIDTH_M, rise=-4.0),
    # Ruins serpentine, downhill.
    arc(90.0, 180.0, rise=-5.0),
    straight(110.0, rise=-2.0, boxes=[55.0]),
    arc(90.0, -180.0, rise=-5.0),
    straight(150.0, rise=-2.0, zones=[("Magnetonium", 25.0, "wallL"), ("TurboHub", 135.0, 0.0)], boxes=[80.0]),
    arc(115.0, 180.0),
    straight(110.0, boxes=[30.0]),
]
