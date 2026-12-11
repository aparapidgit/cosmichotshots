"""
Cosmic Hotshots: the characters' active abilities (UE 5.7 editor Python).

  /Game/Data/Abilities/DA_Ability_<Character>   one per character that has a designed ability:
                                                Spark, Freya, Killjoke, Glick, Wilqis, Sulgwen, Veyro, Rokka
  /Game/Data/Characters/DA_Character_<Character>   CHANGED: "active_ability" is set to that asset

Creates the ability assets that are missing, SETS the values listed below on all eight (run it again
after changing a value here), and points each character at its ability. Nothing else in the
character assets is touched. Veyro's and Rokka's character assets are DA_Character_Slot7 / Slot8.
All values are placeholders to tune by playtesting.

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

ABILITY_DIR = "/Game/Data/Abilities"
CHARACTER_DIR = "/Game/Data/Characters"

# character: (definition class, values). Times in s, distances in cm, accelerations in cm/s^2.
# Every ability: active_time = how long it counts as running; cooldown = wait after it ended.
# Characters whose asset is not named after them (the assets of slots 7 and 8 kept their names).
CHARACTER_ASSETS = {"Veyro": "Slot7", "Rokka": "Slot8"}
ABILITIES = {
    "Freya": (unreal.FreyaSurgeDefinition, {
        "display_name": "Ghost Clones",
        "description": "Four ghost clones ride with her, two ahead and two behind, and ram nearby rivals: a hit rival spins with no control.",
        "active_time": 5.5, "cooldown": 2.0,
        "formation_ahead": 900.0, "formation_side": 350.0, "form_time": 0.6,
        "seek_range": 2000.0, "dash_closing_speed": 2500.0, "hit_radius": 250.0,
        "control_loss_time": 2.0, "spin_turns": 2.5, "speed_keep": 0.2, "thrust_share": 0.2, "contact_weight": 0.4,
        "slide_speed": 1600.0, "slide_min_room": 700.0,
    }),
    "Sulgwen": (unreal.SulgwenSurgeDefinition, {
        "display_name": "Leader's Thread",
        "description": "A thread ties her to the leader: he is pulled back sharply and she is pushed forward. Cannot be used while leading.",
        "active_time": 2.0, "cooldown": 2.0, "fade_out": 0.5,
        "self_acceleration": 1.8, "self_max_speed": 1.12,
        "leader_pull_acceleration": 4000.0, "leader_pull_time": 0.5,
        "self_push_acceleration": 3000.0, "self_push_time": 0.5, "ghost_time": 1.0,
    }),
    "Veyro": (unreal.VeyroTrailDefinition, {
        "display_name": "Glowing Trail",
        "description": "Leaves a glowing trail for 6 s; a rival that drives over it loses control. Wider in a drift. Gone after three rivals. A short free boost.",
        "active_time": 6.0, "cooldown": 2.0,
        "piece_spacing": 400.0, "drop_behind": 350.0, "piece_radius": 200.0, "drift_piece_radius": 400.0, "piece_lifetime": 3.0, "rehit_delay": 4.0, "max_hits": 3, "free_boost_time": 2.0,
        "control_loss_time": 1.2, "spin_turns": 1.0, "speed_keep": 0.2,
    }),
    "Rokka": (unreal.RokkaRamDefinition, {
        "display_name": "Ram Boost",
        "description": "A free boost and a glowing car: a rival she rams loses control. Lasts 7 s or three rivals.",
        "active_time": 7.0, "cooldown": 2.0, "fade_out": 0.5,
        "max_hits": 3, "ram_multiplier": 1.5,
        "control_loss_time": 2.0, "spin_turns": 2.0, "speed_keep": 0.2, "thrust_share": 0.2, "contact_weight": 0.4,
        "slide_speed": 1600.0, "slide_min_room": 700.0, "rival_cooldown": 2.5, "ai_chase_range": 3000.0,
    }),
    "Killjoke": (unreal.KilljokeDisruptionDefinition, {
        "display_name": "Green Lightning",
        "description": "Lightning strikes every rival ahead: they spin on the spot with no control. Not while leading.",
        "active_time": 2.0, "cooldown": 2.0, "fade_out": 0.5,
        "control_loss_time": 2.0, "spin_turns": 3.0, "speed_keep": 0.2, "thrust_share": 0.2, "contact_weight": 0.4,
    }),
    "Glick": (unreal.GlickMagnetDefinition, {
        "display_name": "Shock Pulse",
        "description": "A pulse of rings throws every nearby vehicle away from Glick; they spin with no control.",
        "active_time": 1.5, "cooldown": 2.0,
        # Developer (2026-12-10): it only seemed to slow the cars; they must be thrown off and put out of action for a few seconds.
        "range": 2500.0, "push_acceleration": 7000.0, "push_time": 0.5, "control_loss_time": 2.5, "side_min_room": 700.0,
        "spin_turns": 2.0, "speed_keep": 0.2, "thrust_share": 0.2, "contact_weight": 0.4,
    }),
    "Spark": (unreal.SparkTeleportDefinition, {
        "display_name": "Teleport",
        "description": "Appears right behind the nearest rival ahead, if that rival is in range, with a free boost to pass him.",
        "active_time": 2.0, "cooldown": 2.0,
        "range": 15000.0, "free_boost_time": 2.0, "behind_distance": 900.0, "free_length": 600.0, "free_width": 300.0,
    }),
    "Wilqis": (unreal.WilqisSwapDefinition, {
        "display_name": "Position Swap",
        "description": "Swaps places with the nearest rival ahead within a short range. Both keep their own speed.",
        "active_time": 0.5, "cooldown": 2.0,
        "range": 3000.0,
    }),
}


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for character, (definition_class, values) in ABILITIES.items():
        asset_name = "DA_Ability_" + character
        path = "{}/{}".format(ABILITY_DIR, asset_name)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            ability = unreal.EditorAssetLibrary.load_asset(path)
        else:
            ability = tools.create_asset(asset_name, ABILITY_DIR, definition_class, unreal.DataAssetFactory())
        if ability is None:
            unreal.log_error("could not create or load {}".format(path))
            continue
        for property_name, value in values.items():
            ability.set_editor_property(property_name, value)
        unreal.EditorAssetLibrary.save_loaded_asset(ability)

        character_path = "{}/DA_Character_{}".format(CHARACTER_DIR, CHARACTER_ASSETS.get(character, character))
        character_asset = unreal.EditorAssetLibrary.load_asset(character_path)
        if character_asset is None:
            unreal.log_error("character not found: {}".format(character_path))
            continue
        if character_asset.get_editor_property("active_ability") != ability:
            character_asset.set_editor_property("active_ability", ability)
            unreal.EditorAssetLibrary.save_loaded_asset(character_asset)
        # log_warning: plain log lines are not shown when the script runs without the editor.
        unreal.log_warning("ability written: {} -> {}".format(path, character_path))


main()
