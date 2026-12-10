"""
create_phase2_assets.py  -  Creates the Phase 2 data assets (Cosmic Hotshots, UE 5.7)

Creates what is missing and never replaces what exists:
  /Game/Data/Race/DA_RaceTuning_Default        URaceTuningData with the class defaults
  /Game/Data/Passives/DA_Passive_Spark         USparkPassiveDefinition (class defaults = placeholder values)
  /Game/Data/Passives/DA_Passive_<Name>        one per character: Sulgwen, Freya, Killjoke, Glick, Wilqis, Slot7, Slot8
  /Game/Data/Characters/DA_Character_<Name>    Spark (blue), Sulgwen (purple), Freya (red), Killjoke (green), Glick (yellow),
                                              Wilqis (white), Slot7 (orange), Slot8 (pink); each points at its passive
  /Game/Data/AI/DA_AIDifficulty_<Level>       Easy, Normal, Hard: parameter sets of the computer drivers
  /Game/Data/Items/DA_Item_Empty              the placeholder item (no effect)
  /Game/Data/Items/DA_ItemLootTable_Default   loot table: Empty for every rank band
  /Game/Data/Tracks/DA_Track_TestTrack        the test track (map, default laps)
Also fills the Description of the passive assets where it is still empty.

The project settings (Config/DefaultGame.ini, section CosmicHotshotsSettings) point at
DA_RaceTuning_Default (RaceTuning=) and list the characters in the roster (+Characters=).

HOW TO RUN
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""
import unreal

RACE_DATA_DIR = "/Game/Data/Race"
PASSIVE_DATA_DIR = "/Game/Data/Passives"
CHARACTER_DATA_DIR = "/Game/Data/Characters"
AI_DATA_DIR = "/Game/Data/AI"
ITEM_DATA_DIR = "/Game/Data/Items"
TRACK_DATA_DIR = "/Game/Data/Tracks"

# Passive descriptions for the character select screen (asset -> text). Written only where the asset's is empty.
PASSIVE_DESCRIPTIONS = {
    "DA_Passive_Spark": "While in last place: much higher top speed and acceleration.",
    "DA_Passive_Sulgwen": "Every overtake in a row raises top speed and acceleration for a short time.",
    "DA_Passive_Freya": "After a close overtake, the overtaken car briefly loses a little speed.",
    "DA_Passive_Killjoke": "When the leader pulls away from 2nd place: higher top speed until the gap shrinks.",
    "DA_Passive_Glick": "In side contact: pushes rivals away harder and loses less speed.",
    "DA_Passive_Wilqis": "When the car ahead is far away: a mild top speed bonus.",
    "DA_Passive_Veyro": "Boxed in between two cars, side by side or nose to tail: accelerates harder and is faster.",
    "DA_Passive_Rokka": "A car that touches her is slowed for a moment.",
    # The first ideas for slots 7 and 8; the assets exist, no character uses them.
    "DA_Passive_Slot7": "Clean drifts in a row build a growing top speed bonus. A hit resets it.",
    "DA_Passive_Slot8": "Near the front: recovers faster from hits and loses less speed.",
}

# (asset, display name, values that differ from the class defaults of UAIDifficultyData). Placeholders to tune.
# Only used when an asset is first created: the current values are set by update_ai_difficulty_assets.py (run it afterwards).
AI_DIFFICULTIES = [
    ("DA_AIDifficulty_Easy", "Easy", {
        "top_speed_factor": 0.85, "corner_acceleration": 1300.0, "planned_braking": 1600.0,
        "apex_offset": 400.0, "steering_speed": 4.0, "use_drift": False, "use_boost": False,
        "rubber_band_catch_up": 0.05, "rubber_band_slow_down": 0.06}),
    ("DA_AIDifficulty_Normal", "Normal", {}),
    ("DA_AIDifficulty_Hard", "Hard", {
        "top_speed_factor": 1.0, "corner_acceleration": 2400.0, "planned_braking": 2600.0,
        "apex_offset": 900.0, "steering_speed": 8.0, "use_drift": True, "boost_min_charge": 0.2,
        "rubber_band_catch_up": 0.03, "rubber_band_slow_down": 0.02}),
]

# (passive asset, passive class, display name)
# Descriptions this script wrote earlier and now replaces (a text changed in the editor is kept).
OLD_PASSIVE_DESCRIPTIONS = {
    "DA_Passive_Spark": "While in last place: slightly higher top speed.",
}
PASSIVES = [
    ("DA_Passive_Spark", unreal.SparkPassiveDefinition, "Comeback"),
    ("DA_Passive_Sulgwen", unreal.SulgwenPassiveDefinition, "Chain overtaking"),
    ("DA_Passive_Freya", unreal.FreyaPassiveDefinition, "Aggressive overtaking"),
    ("DA_Passive_Killjoke", unreal.KilljokePassiveDefinition, "Leader hunt"),
    ("DA_Passive_Glick", unreal.GlickPassiveDefinition, "Fighting for space"),
    ("DA_Passive_Wilqis", unreal.WilqisPassiveDefinition, "Chase"),
    ("DA_Passive_Veyro", unreal.VeyroPassiveDefinition, "Boxed in"),
    ("DA_Passive_Rokka", unreal.RokkaPassiveDefinition, "Sticky touch"),
    ("DA_Passive_Slot7", unreal.Slot7PassiveDefinition, "Drift chain"),
    ("DA_Passive_Slot8", unreal.Slot8PassiveDefinition, "Defending the lead"),
]

# Driving stat levels (developer decision, CLAUDE.md "Driving stats per character"): 1 to 5, 3 = the base car,
# the four of a character add up to 12. (speed, acceleration, handling, ram)
STAT_LEVELS = {
    "DA_Character_Spark": (3, 3, 3, 3),
    "DA_Character_Sulgwen": (3, 4, 3, 2),
    "DA_Character_Freya": (4, 3, 2, 3),
    "DA_Character_Killjoke": (4, 2, 3, 3),
    "DA_Character_Glick": (2, 3, 3, 4),
    "DA_Character_Wilqis": (3, 3, 4, 2),
    "DA_Character_Slot7": (2, 3, 4, 3),
    "DA_Character_Slot8": (3, 2, 3, 4),
}
STAT_LEVEL_BUDGET = 12

# (character asset, display name, colour RGBA, passive asset).
CHARACTERS = [
    ("DA_Character_Spark", "Spark", (0.05, 0.3, 1.0, 1.0), "DA_Passive_Spark"),
    ("DA_Character_Sulgwen", "Sulgwen", (0.55, 0.15, 0.9, 1.0), "DA_Passive_Sulgwen"),
    ("DA_Character_Freya", "Freya", (1.0, 0.08, 0.05, 1.0), "DA_Passive_Freya"),
    ("DA_Character_Killjoke", "Killjoke", (0.1, 0.8, 0.15, 1.0), "DA_Passive_Killjoke"),
    ("DA_Character_Glick", "Glick", (1.0, 0.85, 0.05, 1.0), "DA_Passive_Glick"),
    ("DA_Character_Wilqis", "Wilqis", (0.95, 0.95, 0.95, 1.0), "DA_Passive_Wilqis"),
    # Slots 7 and 8 are Veyro (black) and Rokka (pink); the assets keep their first names.
    ("DA_Character_Slot7", "Veyro", (0.06, 0.06, 0.07, 1.0), "DA_Passive_Veyro"),
    ("DA_Character_Slot8", "Rokka", (1.0, 0.35, 0.7, 1.0), "DA_Passive_Rokka"),
]


def create_data_asset(directory, name, asset_class):
    """Returns (asset, created)."""
    path = "%s/%s" % (directory, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log("exists: %s" % path)
        return unreal.EditorAssetLibrary.load_asset(path), False

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset = tools.create_asset(name, directory, asset_class, unreal.DataAssetFactory())
    if asset is None:
        unreal.log_error("could not create %s" % path)
        return None, False
    unreal.log("created: %s" % path)
    return asset, True


def main():
    asset, created = create_data_asset(RACE_DATA_DIR, "DA_RaceTuning_Default", unreal.RaceTuningData)
    if created:
        unreal.EditorAssetLibrary.save_loaded_asset(asset)

    passives = {}
    for name, asset_class, display_name in PASSIVES:
        passive, created = create_data_asset(PASSIVE_DATA_DIR, name, asset_class)
        passives[name] = passive
        if created:
            passive.set_editor_property("display_name", display_name)
            unreal.EditorAssetLibrary.save_loaded_asset(passive)

    for name, display_name, colour, passive_name in CHARACTERS:
        character, created = create_data_asset(CHARACTER_DATA_DIR, name, unreal.CharacterDefinition)
        # Name, colour and passive are written to a new character, and to one that still has another name
        # (slots 7 and 8 became Veyro and Rokka); a character with this name keeps what was set in the editor.
        if created or str(character.get_editor_property("display_name")) != display_name:
            character.set_editor_property("display_name", display_name)
            character.set_editor_property("colour", unreal.LinearColor(*colour))
            character.set_editor_property("passive_definition", passives[passive_name])
            unreal.EditorAssetLibrary.save_loaded_asset(character)
            unreal.log_warning("Character written: %s = %s" % (name, display_name))
        # The stat levels are written every time, also to a character that existed already.
        speed, acceleration, handling, ram = STAT_LEVELS[name]
        if speed + acceleration + handling + ram != STAT_LEVEL_BUDGET:
            raise RuntimeError("%s: stat levels must add up to %d" % (name, STAT_LEVEL_BUDGET))
        levels = unreal.CharacterStatLevels()
        levels.set_editor_property("speed", speed)
        levels.set_editor_property("acceleration", acceleration)
        levels.set_editor_property("handling", handling)
        levels.set_editor_property("ram", ram)
        current = character.get_editor_property("stat_levels")
        if any(current.get_editor_property(key) != levels.get_editor_property(key) for key in ("speed", "acceleration", "handling", "ram")):
            character.set_editor_property("stat_levels", levels)
            unreal.EditorAssetLibrary.save_loaded_asset(character)
            unreal.log_warning("Character stat levels: %s = speed %d, acceleration %d, handling %d, ram %d" % (name, speed, acceleration, handling, ram))

    for name, display_name, values in AI_DIFFICULTIES:
        difficulty, created = create_data_asset(AI_DATA_DIR, name, unreal.AIDifficultyData)
        if created:
            difficulty.set_editor_property("display_name", display_name)
            for property_name, value in values.items():
                difficulty.set_editor_property(property_name, value)
            unreal.EditorAssetLibrary.save_loaded_asset(difficulty)

    # --- items: one placeholder item and a loot table that gives it to every race place
    empty_item, created = create_data_asset(ITEM_DATA_DIR, "DA_Item_Empty", unreal.ItemDefinition)
    if created:
        empty_item.set_editor_property("item_id", "Empty")
        empty_item.set_editor_property("display_name", "Empty")
        unreal.EditorAssetLibrary.save_loaded_asset(empty_item)

    loot_table, created = create_data_asset(ITEM_DATA_DIR, "DA_ItemLootTable_Default", unreal.ItemLootTable)
    if created:
        bands = []
        for min_rank, max_rank in ((1, 1), (2, 3), (4, 6), (7, 8)):
            entry = unreal.ItemLootEntry()
            entry.set_editor_property("item", empty_item)
            entry.set_editor_property("weight", 1.0)
            band = unreal.ItemLootBand()
            band.set_editor_property("min_rank", min_rank)
            band.set_editor_property("max_rank", max_rank)
            band.set_editor_property("entries", [entry])
            bands.append(band)
        loot_table.set_editor_property("bands", bands)
        unreal.EditorAssetLibrary.save_loaded_asset(loot_table)

    # --- passive descriptions (only where empty, so edits made in the editor are kept)
    for name, description in PASSIVE_DESCRIPTIONS.items():
        path = "%s/%s" % (PASSIVE_DATA_DIR, name)
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            continue
        passive = unreal.EditorAssetLibrary.load_asset(path)
        current = str(passive.get_editor_property("description"))
        if not current or current == OLD_PASSIVE_DESCRIPTIONS.get(name):
            passive.set_editor_property("description", description)
            unreal.EditorAssetLibrary.save_loaded_asset(passive)
            unreal.log("description set: %s" % path)

    # --- tracks: only the test track for now
    track, created = create_data_asset(TRACK_DATA_DIR, "DA_Track_TestTrack", unreal.TrackDefinition)
    if created:
        track.set_editor_property("display_name", "Test Track")
        track.set_editor_property("map", unreal.SoftObjectPath("/Game/Maps/TestTrack.TestTrack"))
        track.set_editor_property("default_laps", 3)
        unreal.EditorAssetLibrary.save_loaded_asset(track)


main()
