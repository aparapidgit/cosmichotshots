"""
set_adventure_level_tracks.py  -  Ties the Adventure levels to their level tracks (Cosmic Hotshots, UE 5.7 editor Python)

CHANGES existing assets: on each Adventure level listed in LEVELS it sets the track and the number of laps,
and nothing else (rivals, difficulty and the rest stay as they are). A level that is not listed is not touched:
add a level here when its track is built and approved by the developer.

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""
import unreal

ADVENTURE_DIR = "/Game/Data/Adventure"
TRACK_DIR = "/Game/Data/Tracks"

# Level asset (DA_AdventureLevel_<id>) -> (track definition, laps).
LEVELS = {
    "S1_L1": ("DA_Track_L01", 3),      # Frydis, "Blossom Valley": 3 laps (developer decision)
    "S1_L2": ("DA_Track_L02", 3),      # Crystal Falls: 3 laps (the track's default)
    # Levels 3 to 12 (developer, 2026-12-13: "add and tie"). The laps are Claude's proposal: 3 on the short
    # tracks, 2 where a lap takes 60 to 120 s, 1 on Hyperdrive (a lap of about 190 s).
    "S1_L3": ("DA_Track_L03", 3),      # Bloom Gardens
    "S1_L4": ("DA_Track_L04", 3),      # Sunset Shores
    "S2_L1": ("DA_Track_L05", 2),      # Crimson Canyon
    "S2_L2": ("DA_Track_L06", 2),      # Scrap City
    "S2_L3": ("DA_Track_L07", 2),      # Dust Storm
    "S2_L4": ("DA_Track_L08", 2),      # Magnetar Mines
    "S3_L1": ("DA_Track_L09", 2),      # Skybound City
    "S3_L2": ("DA_Track_L10", 2),      # Spectral Ruins
    "S3_L3": ("DA_Track_L11", 1),      # Hyperdrive
    "S3_L4": ("DA_Track_L12", 2),      # Grand Prix Nova
}


def main():
    for level_id, (track_name, laps) in sorted(LEVELS.items()):
        level_path = "%s/DA_AdventureLevel_%s" % (ADVENTURE_DIR, level_id)
        level = unreal.EditorAssetLibrary.load_asset(level_path)
        track = unreal.EditorAssetLibrary.load_asset("%s/%s" % (TRACK_DIR, track_name))
        if level is None or track is None:
            unreal.log_error("missing %s or %s: nothing changed" % (level_path, track_name))
            continue
        level.set_editor_property("track", track)
        level.set_editor_property("num_laps", laps)
        unreal.EditorAssetLibrary.save_loaded_asset(level)
        unreal.log_warning("%s: track %s, %d laps" % (level_path, track_name, laps))


main()
