"""
Cosmic Hotshots: the kinds of SLOW ground beside the road (UE 5.7 editor Python).

  /Game/Data/Surfaces/DA_Surface_<Name>    one UTrackSurfaceDefinition per kind (grass, snow, mud, water)
  /Game/VFX/Surfaces/MI_Surface_<Name>     the ground's placeholder material (the vehicle placeholder in the surface's colour)

Creates the assets that are missing and SETS the values listed below on all of them (run it again
after changing a value here). The road itself is the fast ground and has no definition. A track's
strips of slow ground (ATrackSplineActor "Strips") point at these; no map is touched by this script.
All values are placeholders to tune (approved as first values by the developer, 2026-12-10).

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

SURFACE_DIR = "/Game/Data/Surfaces"
MATERIAL_DIR = "/Game/VFX/Surfaces"
PARENT_MATERIAL = "/Game/VFX/M_VehiclePlaceholder"
COLOUR_PARAMETER = "Colour"

# Lengths in cm, speeds in cm/s, times in s. boost_cancel_share 1 = a boosting car is not slowed (developer decision).
SURFACES = {
    "Grass": {
        "display_name": "Grass", "colour": (0.13, 0.5, 0.1),
        "max_speed_multiplier": 0.75, "acceleration_multiplier": 0.85, "sink_depth": 10.0, "boost_cancel_share": 1.0,
        "spray_rate": 14.0, "spray_up_speed": 220.0, "spray_side_speed": 160.0, "spray_size": 12.0,
        "leaves_tracks": False,
    },
    "Snow": {
        "display_name": "Snow", "colour": (0.9, 0.94, 1.0),
        "max_speed_multiplier": 0.70, "acceleration_multiplier": 0.80, "sink_depth": 15.0, "boost_cancel_share": 1.0,
        "spray_rate": 18.0, "spray_up_speed": 260.0, "spray_side_speed": 200.0, "spray_size": 18.0,
        "leaves_tracks": True, "track_mark_lifetime": 4.0,
    },
    "Mud": {
        "display_name": "Mud", "colour": (0.1, 0.05, 0.02),
        "max_speed_multiplier": 0.60, "acceleration_multiplier": 0.70, "sink_depth": 20.0, "boost_cancel_share": 1.0,
        "spray_rate": 24.0, "spray_up_speed": 380.0, "spray_side_speed": 260.0, "spray_size": 22.0,
        "leaves_tracks": False,
    },
    "Water": {
        "display_name": "Water", "colour": (0.08, 0.3, 0.75),
        "max_speed_multiplier": 0.50, "acceleration_multiplier": 0.60, "sink_depth": 25.0, "boost_cancel_share": 1.0,
        "spray_rate": 34.0, "spray_up_speed": 520.0, "spray_side_speed": 420.0, "spray_size": 26.0,
        "leaves_tracks": False,
    },
}


def write_material(name, colour):
    asset_name = "MI_Surface_" + name
    path = "{}/{}".format(MATERIAL_DIR, asset_name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        material = unreal.EditorAssetLibrary.load_asset(path)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name, MATERIAL_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    parent = unreal.EditorAssetLibrary.load_asset(PARENT_MATERIAL)
    if material is None or parent is None:
        unreal.log_error("could not create {} (parent {})".format(path, PARENT_MATERIAL))
        return
    unreal.MaterialEditingLibrary.set_material_instance_parent(material, parent)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(material, COLOUR_PARAMETER, colour)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    unreal.log_warning("surface material written: {}".format(path))


def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, values in SURFACES.items():
        asset_name = "DA_Surface_" + name
        path = "{}/{}".format(SURFACE_DIR, asset_name)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            asset = unreal.EditorAssetLibrary.load_asset(path)
        else:
            asset = tools.create_asset(asset_name, SURFACE_DIR, unreal.TrackSurfaceDefinition, unreal.DataAssetFactory())
        if asset is None:
            unreal.log_error("could not create or load {}".format(path))
            continue
        colour = unreal.LinearColor(values["colour"][0], values["colour"][1], values["colour"][2], 1.0)
        for property_name, value in values.items():
            asset.set_editor_property(property_name, colour if property_name == "colour" else value)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        # log_warning: plain log lines are not shown when the script runs without the editor.
        unreal.log_warning("surface written: {}".format(path))
        write_material(name, colour)


main()
