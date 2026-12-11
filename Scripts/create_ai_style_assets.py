"""
Cosmic Hotshots: the characters' driving styles as computer drivers (UE 5.7 editor Python).

  /Game/Data/AI/Styles/DA_AIStyle_<Character>      created, or its values set again
  /Game/Data/Characters/DA_Character_<Character>   CHANGED: "ai_style" is set to that asset
  /Game/Data/AI/DA_AIDifficulty_Easy / _Normal     CHANGED: "style_strength" (Hard keeps the class default 1)

A style is a mix of five traits, each 0..1 (see AI/AIDriverStyle.h). The mixes follow the split the developer
approved; the numbers are first values, to tune by measuring. Run it again whenever the values below change.
Ask the developer before running it: it writes assets.

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

STYLE_DIR = "/Game/Data/AI/Styles"
CHARACTER_DIR = "/Game/Data/Characters"
AI_DATA_DIR = "/Game/Data/AI"

# Veyro and Rokka: their character assets keep the slot names.
CHARACTER_ASSETS = {"Veyro": "Slot7", "Rokka": "Slot8"}

# (drifter, box hunter, safe, booster, fighter)
STYLES = {
    "Spark":    (0.2, 0.2, 0.8, 0.5, 0.1),   # safe + boost on straights
    "Sulgwen":  (0.2, 0.2, 0.1, 0.6, 0.9),   # fighter + boost to pass
    "Freya":    (0.2, 0.6, 0.0, 0.2, 0.9),   # fighter + box hunter
    "Killjoke": (0.2, 0.5, 0.2, 0.9, 0.2),   # boost and short cuts + items
    "Glick":    (0.1, 0.2, 0.5, 0.2, 0.9),   # fighter + safe in corners
    "Wilqis":   (0.9, 0.1, 0.6, 0.2, 0.0),   # drifter + safe
    "Veyro":    (0.9, 0.1, 0.1, 0.7, 0.2),   # drifter + boost and short cuts
    "Rokka":    (0.1, 0.9, 0.0, 0.2, 0.7),   # box hunter + fighter
}

# How strongly the styles show per difficulty (the same style, weaker or stronger: developer decision).
STYLE_STRENGTH = {"DA_AIDifficulty_Easy": 0.5, "DA_AIDifficulty_Normal": 0.8}


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for character, (drifter, box_hunter, safe, booster, fighter) in STYLES.items():
        asset_name = "DA_AIStyle_" + character
        path = "{}/{}".format(STYLE_DIR, asset_name)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            style_asset = unreal.EditorAssetLibrary.load_asset(path)
        else:
            style_asset = tools.create_asset(asset_name, STYLE_DIR, unreal.AIDriverStyleData, unreal.DataAssetFactory())
        if style_asset is None:
            unreal.log_error("could not create or load {}".format(path))
            continue
        style = unreal.AIDriverStyle()
        style.set_editor_property("drifter", drifter)
        style.set_editor_property("box_hunter", box_hunter)
        style.set_editor_property("safe", safe)
        style.set_editor_property("booster", booster)
        style.set_editor_property("fighter", fighter)
        style_asset.set_editor_property("style", style)
        unreal.EditorAssetLibrary.save_loaded_asset(style_asset)

        character_path = "{}/DA_Character_{}".format(CHARACTER_DIR, CHARACTER_ASSETS.get(character, character))
        character_asset = unreal.EditorAssetLibrary.load_asset(character_path)
        if character_asset is None:
            unreal.log_error("character not found: {}".format(character_path))
            continue
        if character_asset.get_editor_property("ai_style") != style_asset:
            character_asset.set_editor_property("ai_style", style_asset)
            unreal.EditorAssetLibrary.save_loaded_asset(character_asset)
        # log_warning: plain log lines are not shown when the script runs without the editor.
        unreal.log_warning("style written: {} -> {}".format(path, character_path))

    for difficulty_name, strength in STYLE_STRENGTH.items():
        difficulty_path = "{}/{}".format(AI_DATA_DIR, difficulty_name)
        difficulty = unreal.EditorAssetLibrary.load_asset(difficulty_path)
        if difficulty is None:
            unreal.log_error("difficulty not found: {}".format(difficulty_path))
            continue
        difficulty.set_editor_property("style_strength", strength)
        unreal.EditorAssetLibrary.save_loaded_asset(difficulty)
        unreal.log_warning("style strength {} -> {}".format(strength, difficulty_path))


main()
