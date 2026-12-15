"""
On foot in the hub: a jump button, and running on the throttle button (developer decisions, 2026-12-16).

CHANGES EXISTING ASSETS (ask the developer before running it):
  /Game/Input/IMC_OnFoot        rows are ADDED (none is changed or removed):
                                Run  = right trigger (the throttle button), besides left stick click / Left Shift
                                Jump = X / Square (A is Interact), Space
  /Game/Input/DA_OnFootInput    its new Jump action is set
CREATES
  /Game/Input/Actions/IA_Jump   (bool)

Run Scripts/create_remap_assets.py after it, so the new rows can be remapped in Options > Controls.
A row that is already there is left alone, so the script can be run again.

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

INPUT_DIR = "/Game/Input"
ACTIONS_DIR = INPUT_DIR + "/Actions"

# (action, key name) rows IMC_OnFoot must have.
NEW_BINDINGS = [
    ("IA_Run", "Gamepad_RightTrigger"),
    ("IA_Jump", "Gamepad_FaceButton_Left"),
    ("IA_Jump", "SpaceBar"),
]

eal = unreal.EditorAssetLibrary


def say(text):
    unreal.log_warning("ON_FOOT_INPUT " + text)


def key_name(mapping):
    return str(mapping.get_editor_property("key").get_editor_property("key_name"))


def main():
    jump_path = ACTIONS_DIR + "/IA_Jump"
    if eal.does_asset_exist(jump_path):
        jump = eal.load_asset(jump_path)
    else:
        jump = unreal.AssetToolsHelpers.get_asset_tools().create_asset("IA_Jump", ACTIONS_DIR, unreal.InputAction, unreal.InputAction_Factory())
        jump.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
        eal.save_loaded_asset(jump)
        say("created " + jump_path)

    imc = eal.load_asset(INPUT_DIR + "/IMC_OnFoot")
    config = eal.load_asset(INPUT_DIR + "/DA_OnFootInput")
    if imc is None or config is None:
        unreal.log_error("ON_FOOT_INPUT IMC_OnFoot or DA_OnFootInput is missing (Scripts/create_phase2b_assets.py creates them)")
        return

    data = imc.get_editor_property("default_key_mappings")
    mappings = list(data.get_editor_property("mappings"))
    have = set((m.get_editor_property("action").get_name(), key_name(m)) for m in mappings if m.get_editor_property("action"))
    added = 0
    for action_name, key_text in NEW_BINDINGS:
        if (action_name, key_text) in have:
            continue
        action = eal.load_asset("{}/{}".format(ACTIONS_DIR, action_name))
        key = unreal.Key()
        key.import_text(key_text)
        mapping = unreal.EnhancedActionKeyMapping()
        mapping.set_editor_property("action", action)
        mapping.set_editor_property("key", key)
        mappings.append(mapping)
        added += 1
    if added:
        data.set_editor_property("mappings", mappings)
        imc.set_editor_property("default_key_mappings", data)
        eal.save_loaded_asset(imc)
    say("IMC_OnFoot: rows added={} rows in all={}".format(added, len(mappings)))
    for mapping in mappings:
        action = mapping.get_editor_property("action")
        say("   {} = {}".format(action.get_name() if action else "None", key_name(mapping)))

    try:
        if config.get_editor_property("jump") != jump:
            config.set_editor_property("jump", jump)
            eal.save_loaded_asset(config)
            say("DA_OnFootInput: Jump set")
    except Exception:
        say("the game module has no UOnFootInputConfig::Jump yet: build it, then run this script again")

    tuning = eal.load_asset("/Game/Data/Adventure/DA_AdventureHubTuning")
    if tuning:
        say("hub tuning: walk={:.0f} run={:.0f} jump={:.0f}".format(
            tuning.get_editor_property("walk_speed"), tuning.get_editor_property("run_speed"), tuning.get_editor_property("jump_speed")))


main()
