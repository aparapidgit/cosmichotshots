"""
create_track_crossing.py  -  Test map for a track that crosses over itself (Cosmic Hotshots, UE 5.7)

A figure of eight: the road rises, goes over a bridge, comes round and passes UNDER that bridge. Built
with the code of create_track_elements.py (the kit of track pieces), with this layout in place of that
script's. It is the test of the race reading a car's place right where two parts of the road lie one
above the other (FTrackSplineTable: bHasCrossing).

  bridge        780 to 920 m, 8 m up (rise 600 to 780 m, downhill 920 to 1100 m); its middle, 850 m, is
                right above the road at 1789 m
  start line    on the lower road, 90 m after it has passed under the bridge

Creates what is missing and never replaces what exists:
  /Game/Maps/Track_Crossing             the map
  /Game/Data/Tracks/DA_Track_Crossing   track definition
It does NOT list the track in Config/DefaultGame.ini (Tracks).

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
  CH_TRACK_REBUILD=1 rebuilds the track actors of the existing map.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
os.environ["CH_ELEMENTS_NO_MAIN"] = "1"
import create_track_elements as kit  # noqa: E402

kit.MAP_PATH = "/Game/Maps/Track_Crossing"
kit.TRACK_ASSET = "DA_Track_Crossing"
kit.TRACK_DISPLAY_NAME = "Crossing"
kit.FOLDER = "Track_Crossing"

# Two straights of 280 m that cross in their middles at a right angle, joined by two arcs of 270 degrees
# (radius 140 m, so the loop closes exactly). The lap starts 230 m into the lower straight.
kit.PATH = [
    ("line", 50.0),
    ("arc", 140.0, -270.0),
    ("line", 280.0),            # the upper straight: 710 to 990 m, over the lower one at 850 m
    ("arc", 140.0, 270.0),
    ("line", 230.0),            # the lower straight: under the bridge at 1789 m
]
kit.RISES = [
    (600.0, 780.0, 8.0),
    (920.0, 1100.0, -8.0),
]
kit.ITEM_BOX_SPOTS = [0.40, 0.92]
kit.STRIPS = []
kit.WIDTHS = []
kit.OPEN_EDGES = []
kit.PATCHES = []
kit.OBSTACLES = []
kit.GAPS = []
kit.RAMPS = []
kit.TURBO_HUBS = []
kit.WAVES = []
kit.CONCAVE = []
kit.TUNNELS = []
kit.HIGH_WALLS = []

kit.main()
