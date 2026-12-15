"""
set_adventure_bosses.py  -  the bosses and world names of the Adventure campaign (Cosmic Hotshots)

Developer decisions (2026-12-12, "Flow avanture za 12 staza"): the three hub sections are the worlds
Emerald Haven, Dust Frontier and Celestial Heights; each ends with a boss (Freya, Rokka, Veyro) raced one
against one on one of the campaign's tracks (Frydis Valley, Crimson Canyon, Grand Prix Nova).

This script changes the EXISTING asset /Game/Data/Adventure/DA_AdventureCampaign: per section only its display
name, its boss and its boss track. Levels, videos and everything else stay as they are. A boss track whose
track asset does not exist yet is left empty (the boss race itself is not built yet; the hub only shows the
boss portal). Ask the developer before running it: it writes an asset.

  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"     (editor closed)
"""
import unreal

CAMPAIGN = "/Game/Data/Adventure/DA_AdventureCampaign"

# One row per section, in campaign order: (world name, boss character asset, boss track asset).
# Veyro's character asset keeps the name of his roster slot (Slot7), Rokka's Slot8.
SECTIONS = [
    ("Emerald Haven", "/Game/Data/Characters/DA_Character_Freya", "/Game/Data/Tracks/DA_Track_L01"),
    ("Dust Frontier", "/Game/Data/Characters/DA_Character_Slot8", "/Game/Data/Tracks/DA_Track_L05"),
    ("Celestial Heights", "/Game/Data/Characters/DA_Character_Slot7", "/Game/Data/Tracks/DA_Track_L12"),
]


def main():
    eal = unreal.EditorAssetLibrary
    campaign = eal.load_asset(CAMPAIGN)
    if campaign is None:
        unreal.log_error("no campaign asset: %s" % CAMPAIGN)
        return
    sections = list(campaign.get_editor_property("sections"))
    if len(sections) != len(SECTIONS):
        unreal.log_error("the campaign has %d sections, this script knows %d: nothing changed" % (len(sections), len(SECTIONS)))
        return

    for section, (name, boss_path, track_path) in zip(sections, SECTIONS):
        boss = eal.load_asset(boss_path)
        if boss is None:
            unreal.log_error("no character asset %s: nothing changed" % boss_path)
            return
        track = eal.load_asset(track_path) if eal.does_asset_exist(track_path) else None
        section.set_editor_property("display_name", name)
        section.set_editor_property("boss", boss)
        section.set_editor_property("boss_track", track)
        unreal.log_warning("section %s: boss %s, boss track %s" % (name, boss_path, track_path if track else "none yet"))

    campaign.set_editor_property("sections", sections)
    if eal.save_loaded_asset(campaign):
        unreal.log_warning("saved: %s" % CAMPAIGN)
    else:
        unreal.log_error("saving %s failed" % CAMPAIGN)


main()
