"""
Gives Spark his own hovercar in a race: the model the developer imported from Tripo.

CHANGES TWO EXISTING ASSETS (ask the developer before running it):
  /Game/Data/Characters/DA_Character_Spark              HovercarMesh, HovercarLength, HovercarYaw, HovercarOffset, HovercarSeat, HovercarHullSize
  /Game/TripoModels/Spark_Vehicle/Spark_Vehicle_Mat     BaseColorTex (the import left the colour texture unassigned: the car was white)
Nothing is created. The mesh itself is not touched.

The model is 98 cm long and 50 cm wide with its nose along +Y and its underside at its origin. It has two seats,
each about 11 cm wide in the model, the steering wheel before the one on the model's +X side (the car's left).
The values below make the car big enough for Spark (180 cm) to sit in ONE seat (developer decision), turn its
nose forward, stand it on the collision body's underside and seat Spark on the left. The collision body is the
model's bounding box along and across and as high as its bodywork (developer decisions): larger than the other
characters' 400 x 200 x 100 cm until they get their own cars.

HOW TO RUN (the editor must be closed)
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

CHARACTER = "/Game/Data/Characters/DA_Character_Spark"
MESH = "/Game/TripoModels/Spark_Vehicle/Spark_Vehicle"
# How many times the model is enlarged: a seat 11 cm wide becomes 66 cm.
MODEL_SCALE = 6.0
MODEL_LENGTH = 98.1
LENGTH = MODEL_LENGTH * MODEL_SCALE
# The model's nose points along +Y; the car drives along +X.
YAW = -90.0
MODEL_WIDTH = 50.4
# The height of the bodywork in the model (the sides and the tail fins; the engine above them is 49 cm).
MODEL_BODY_HEIGHT = 25.0
# The collision body: the model's bounding box along and across, the bodywork's height.
HULL = unreal.Vector(round(MODEL_LENGTH * MODEL_SCALE), round(MODEL_WIDTH * MODEL_SCALE), MODEL_BODY_HEIGHT * MODEL_SCALE)
# The model's origin (its underside) from the middle of the body: half the body's height down.
OFFSET = unreal.Vector(0.0, 0.0, -HULL.z * 0.5)
# Where Spark's pelvis goes, in the model's own cm: on the left seat (+X in the model), just before its back, a little above the cushion.
PELVIS_IN_MODEL = (6.5, -6.0, 15.5)
# The body's own seat offset (FCharacterBodyLook::SeatOffset, create_spark_body_assets.py) is added by the game: taken out here.
BODY_SEAT_OFFSET = (-40.0, 0.0, 5.0)
# The driver's seat from the middle of the body, in the car's directions (model +Y = forward, model +X = left).
SEAT = unreal.Vector(
    PELVIS_IN_MODEL[1] * MODEL_SCALE - BODY_SEAT_OFFSET[0],
    -PELVIS_IN_MODEL[0] * MODEL_SCALE - BODY_SEAT_OFFSET[1],
    PELVIS_IN_MODEL[2] * MODEL_SCALE + OFFSET.z - BODY_SEAT_OFFSET[2])
MATERIAL = "/Game/TripoModels/Spark_Vehicle/Spark_Vehicle_Mat"
BASE_COLOUR = "/Game/TripoModels/Spark_Vehicle/Textures/Spark_Vehicle_tripo_node_95191c18-8ab2-4b57-b47d-157b26eb8a87_basecolor"

eal = unreal.EditorAssetLibrary


def main():
    character = eal.load_asset(CHARACTER)
    mesh = eal.load_asset(MESH)
    if character is None or mesh is None:
        unreal.log_error("SPARK_VEHICLE missing: character={} mesh={}".format(character, mesh))
        return
    box = mesh.get_bounding_box()
    unreal.log_warning("SPARK_VEHICLE model: min=({:.0f},{:.0f},{:.0f}) max=({:.0f},{:.0f},{:.0f}) materials={}".format(
        box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z,
        [m.material_interface.get_name() if m.material_interface else None for m in mesh.static_materials]))
    try:
        character.set_editor_property("hovercar_hull_size", HULL)
        character.set_editor_property("hovercar_length", LENGTH)
    except Exception:
        unreal.log_warning("SPARK_VEHICLE the game module has no UCharacterDefinition::HovercarLength yet: build it, then run this script again")
        return
    character.set_editor_property("hovercar_mesh", mesh)
    character.set_editor_property("hovercar_yaw", YAW)
    character.set_editor_property("hovercar_offset", OFFSET)
    character.set_editor_property("hovercar_seat", SEAT)
    character.set_editor_property("hovercar_hull_size", HULL)
    eal.save_loaded_asset(character)
    material = eal.load_asset(MATERIAL)
    colour = eal.load_asset(BASE_COLOUR)
    if material is None or colour is None:
        unreal.log_error("SPARK_VEHICLE missing: material={} colour texture={}".format(material, colour))
    else:
        unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(material, "BaseColorTex", colour)
        eal.save_loaded_asset(material)
        unreal.log_warning("SPARK_VEHICLE material: BaseColorTex = {}".format(colour.get_name()))
    unreal.log_warning("SPARK_VEHICLE length={:.0f} seat=({:.0f},{:.0f},{:.0f}) hull=({:.0f},{:.0f},{:.0f}) offset z={:.0f}".format(
        LENGTH, SEAT.x, SEAT.y, SEAT.z, HULL.x, HULL.y, HULL.z, OFFSET.z))
    unreal.log_warning("SPARK_VEHICLE character asset written: {}".format(CHARACTER))


main()
