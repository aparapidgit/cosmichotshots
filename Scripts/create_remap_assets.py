"""
create_remap_assets.py  -  Makes every key binding of the game remappable (Cosmic Hotshots, UE 5.7)

Options > Controls lets a player change bindings through Enhanced Input's user settings
(UEnhancedInputUserSettings). That system only knows bindings that carry a name. This script gives
every row of the three input mapping contexts its own "player mappable key settings":

  /Game/Input/IMC_Driving   category "Driving"
  /Game/Input/IMC_System    category "System"
  /Game/Input/IMC_OnFoot    category "On foot"

  name          "<Category>.<Action>.<Default key>", e.g. "Driving.Boost.Gamepad_FaceButton_Bottom"
                (one name per ROW, not per action: Steer has a stick row and four keyboard rows)
  display name  the action without its "IA_" prefix

It changes nothing else: keys, modifiers and triggers of the rows stay as they are. Rows that have a
name already are left alone, so the script can be run again after new bindings were added
(run the script that adds the bindings first, then this one).

Saved remaps are stored by row name. Changing a row's DEFAULT key in the asset gives the row a new
name the next time this script names it, which only matters for rows that had no name yet.

Needs "Enable User Settings" in Project Settings > Engine > Enhanced Input
(Config/DefaultInput.ini: [/Script/EnhancedInput.EnhancedInputDeveloperSettings] bEnableUserSettings=True).

HOW TO RUN
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""
import unreal

# (asset path, category used in the row names, category shown to the player)
CONTEXTS = [
    ("/Game/Input/IMC_Driving", "Driving", "Driving"),
    ("/Game/Input/IMC_System", "System", "System"),
    ("/Game/Input/IMC_OnFoot", "OnFoot", "On foot"),
]

ACTION_PREFIX = "IA_"

eal = unreal.EditorAssetLibrary


def action_short_name(action):
    name = action.get_name() if action else "None"
    return name[len(ACTION_PREFIX):] if name.startswith(ACTION_PREFIX) else name


def key_name(mapping):
    return str(mapping.get_editor_property("key").get_editor_property("key_name"))


def existing_name(mapping):
    settings = mapping.get_editor_property("player_mappable_key_settings")
    if mapping.get_editor_property("setting_behavior") != unreal.PlayerMappableKeySettingBehaviors.OVERRIDE_SETTINGS or not settings:
        return None
    name = str(settings.get_editor_property("name"))
    return name if name and name != "None" else None


def main():
    for path, category, shown_category in CONTEXTS:
        imc = eal.load_asset(path)
        if not imc:
            unreal.log_warning("create_remap_assets: %s not found (run the script that creates it first)" % path)
            continue

        data = imc.get_editor_property("default_key_mappings")
        mappings = list(data.get_editor_property("mappings"))
        used = set(n for n in (existing_name(m) for m in mappings) if n)
        named = 0
        for mapping in mappings:
            if existing_name(mapping):
                continue
            action = mapping.get_editor_property("action")
            short = action_short_name(action)
            name = "%s.%s.%s" % (category, short, key_name(mapping))
            if name in used:
                unreal.log_warning("create_remap_assets: %s has two rows named %s; the second one is not remappable" % (path, name))
                continue
            used.add(name)

            settings = unreal.new_object(unreal.PlayerMappableKeySettings, imc)
            settings.set_editor_property("name", name)
            settings.set_editor_property("display_name", unreal.Text(short))
            settings.set_editor_property("display_category", unreal.Text(shown_category))
            mapping.set_editor_property("setting_behavior", unreal.PlayerMappableKeySettingBehaviors.OVERRIDE_SETTINGS)
            mapping.set_editor_property("player_mappable_key_settings", settings)
            named += 1

        if named:
            data.set_editor_property("mappings", mappings)
            imc.set_editor_property("default_key_mappings", data)
            eal.save_loaded_asset(imc)
        unreal.log("create_remap_assets: %s  rows=%d  newly named=%d  named in all=%d" % (path, len(mappings), named, len(used)))
        for name in sorted(used):
            unreal.log("create_remap_assets:    %s" % name)


main()
