"""
rebuild_test_track.py  -  Rebuilds the track actors of the test track map (Cosmic Hotshots, UE 5.7 editor Python)

CHANGES /Game/Maps/TestTrack: every actor in its World Outliner folder "TestTrack" (road, walls, checkpoints,
grid, item boxes, zones, race line) is deleted and built again from generate_test_track.py, and the map is
saved. Everything else on the map stays. Run place_track_content.py afterwards: it puts the box rows and the
zones back. Ask before running it (it overwrites the map).

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import generate_test_track as track  # noqa: E402

MAP_PATH = "/Game/Maps/TestTrack"


def main():
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP_PATH)
    if world is None:
        unreal.log_error("could not load %s" % MAP_PATH)
        return
    track.build_in_unreal()
    if unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH):
        unreal.log_warning("rebuilt: %s (road %.0f m wide)" % (MAP_PATH, track.TRACK_WIDTH_M))
    else:
        unreal.log_error("saving %s failed" % MAP_PATH)


main()
