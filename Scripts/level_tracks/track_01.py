"""
track_01.py  -  Level track 1: "Frydis Valley", world Emerald Haven (Cosmic Hotshots)

The developer's design for the first track of the campaign (FRYDIS-staza-v2.pdf): the track on which the
player learns the hovercar and the drift. About 2.4 km, anticlockwise, 45 m of height, and nearly all of it
one wide curve after another: the start straight is the only long straight (developer decision).
Its parts, in driving order from the start line:
  start straight    room for top speed and overtaking
  desert sweep      a long wide left-hander up the hill, grass on the outside
  Blossom Tree      the FORK: two roads around the island with the huge pink tree. The main road follows
                    the corner above the tree (wide, radius about 115 m, good for a drift); the short cut
                    turns sharply below the tree (radius about 65 m, about 70 m shorter).
                    For the race it is one very wide piece of road with a solid island in its middle,
                    so the fork needs no race code of its own.
  rock arch         the road dips towards the infield and passes under the arch (a short tunnel)
  Waterfall Bend    the wide S-bend back out, beside the waterfall; grass on the infield side
  Windmill Hills    the long wide left-hander down the hill
  Crystal Bridge    a gentle hump over the river at the end of that corner, a little narrower, with walls
Zones: three Turbo Hubs, and one Energy Dock on the main (longer) road around the Blossom Tree.

Edges (developer decisions): the road has kerbs that are only seen, a car drives over them freely. Past the
kerb lies ordinary SHORT GRASS (as fast as the road) or, on the desert side, SAND (as fast as the road; it
only raises dust that hides the view). TALL GRASS (slow ground; it reaches nearly up to the car, which passes
through it) lies on the inside of the desert sweep and of Windmill Hills, where cutting tempts. The wall stands at the
outer edge of that ground. Rock stands at the road only at the arch, and the bridge has its railings.

Check it and draw it (no Unreal needed):  python Scripts/build_level_track.py track_01
"""
from build_level_track import SOLVE, arc, straight

NAME = "Track_L01"
DISPLAY_NAME = "Frydis Valley"
ROAD_WIDTH_M = 28.0
ROAD_COLOUR = "#e6dcc6"          # pale stone, as in the concept picture
DEFAULT_LAPS = 3
THEME = "Frydis"                 # names the road and kerb materials

GRASS = ("ShortGrass", 12.0)      # ordinary low grass: as fast as the road (developer decision)
TALL = ("Grass", 12.0)            # tall grass: slow ground, it reaches nearly up to the car
SAND = ("Sand", 12.0)

FORK_WIDTH_M = 80.0              # both roads and the island between them
ISLAND_RADIUS_M = 12.0           # the island is a row of rocks of this radius on the middle of the fork
MAIN_ROAD_SIDEWAYS_M = 26.0      # middle of the main road (the outer, longer one), right of the fork's middle

# Anticlockwise: a negative angle turns left. The last piece holds the grid.
PIECES = [
    straight(200.0, left=GRASS, right=GRASS),
    straight(110.0, rise=6.0, left=GRASS, right=GRASS, zones=[("TurboHub", 40.0, 5.0)], boxes=[95.0]),
    # Desert sweep, uphill.
    arc(290.0, -100.0, rise=30.0, left=TALL, right=SAND, boxes=[160.0, 360.0]),
    # Blossom Tree: the road widens into the fork, the island lies in the corner.
    straight(SOLVE, rise=3.0, width=FORK_WIDTH_M, left=GRASS, right=SAND),
    arc(90.0, -80.0, rise=6.0, width=FORK_WIDTH_M, left=GRASS, right=SAND,
        rocks=[(at, 0.0, ISLAND_RADIUS_M) for at in (28.0, 42.0, 56.0, 70.0, 84.0, 98.0)],
        # Energy Dock on the main road above the tree (developer decision): the longer way round pays a segment.
        zones=[("EnergyDock", 63.0, MAIN_ROAD_SIDEWAYS_M)]),
    # The two roads join again; down towards the infield and under the rock arch.
    arc(300.0, -11.0, rise=-3.0, width=FORK_WIDTH_M, left=GRASS, right=SAND),
    arc(300.0, -11.0, rise=-4.0, left=GRASS),
    arc(300.0, 15.0, rise=-5.0, left=GRASS, boxes=[40.0]),
    arc(300.0, 14.0, rise=-4.0, tunnel=True),
    # Waterfall Bend.
    arc(300.0, 15.0, rise=-6.0, left=GRASS, right=GRASS, zones=[("TurboHub", 20.0, -5.0)]),
    arc(300.0, -22.0, left=GRASS, right=GRASS, boxes=[60.0]),
    straight(SOLVE, left=GRASS, right=GRASS),
    # Windmill Hills, downhill.
    arc(255.0, -110.0, rise=-23.0, left=TALL, right=GRASS, boxes=[130.0, 330.0]),
    # Crystal Bridge: 25 m wide, a hump of 4 m, at the end of the corner.
    arc(200.0, -20.0, left=TALL, right=GRASS, zones=[("TurboHub", 20.0, 5.0)]),
    arc(200.0, -25.0, width=25.0, rise=4.0),
    arc(200.0, -25.0, width=25.0, rise=-4.0),
    straight(110.0, left=GRASS, right=GRASS, boxes=[40.0]),
]
