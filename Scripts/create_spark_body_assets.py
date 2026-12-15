"""
Cosmic Hotshots: Spark's body (the Tripo model) with its on-foot animations and its seat in the car (UE 5.7 editor Python).

  /Game/Characters/Spark/Rigs/IK_Mannequin, IK_Spark, RTG_Mannequin_To_Spark    created (IK rigs and the retargeter)
  /Game/Characters/Spark/Anims/Spark_Idle, Spark_Walk, Spark_Jog                created: the engine mannequin's
        idle, walk and jog (copied to /Game/Characters/Mannequins from the engine's template content) retargeted
        onto the skeleton of the Tripo model
  /Game/Characters/Spark/Anims/BS_Spark_OnFoot                                  created: idle / walk / jog by speed
  /Game/Data/Characters/DA_Character_Spark                                      CHANGED: only its "body" (the model,
        the blend space, the speeds, the seat and the seated pose)

Nothing that exists is replaced: an asset that is already there is kept and only the values below are set again.
The second part (the character asset) needs the game module built with UCharacterDefinition::Body; without it the
script stops after the animations and says so. Ask the developer before running it: it writes assets.

The retarget needs the editor's own window (the engine's batch retarget shows its result in the content browser and
stops a run without one), so the FIRST run is one of:
  In the editor:   File > Execute Python Script...  and pick this file.
  By itself:       set CH_QUIT_EDITOR=1, then UnrealEditor.exe <project>.uproject -ExecutePythonScript="<this file>"
Once the animations exist, a later run (other seat or pose values) also works without a window:
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"     (editor closed)
"""
import os

import unreal

SPARK_MESH = "/Game/TripoModels/male_adventurer_3d_model/male_adventurer_3d_model"
MANNEQUIN_MESH = "/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple"
MANNEQUIN_ANIMS = "/Game/Characters/Mannequins/Anims/Unarmed"
SPARK_DIR = "/Game/Characters/Spark"
RIG_DIR = SPARK_DIR + "/Rigs"
ANIM_DIR = SPARK_DIR + "/Anims"
CHARACTER = "/Game/Data/Characters/DA_Character_Spark"

# (new name, the mannequin's animation). The speed each belongs to is measured from the mannequin's animation.
ANIMS = [
    ("Spark_Idle", MANNEQUIN_ANIMS + "/MM_Idle"),
    ("Spark_Walk", MANNEQUIN_ANIMS + "/Walk/MF_Unarmed_Walk_Fwd"),
    ("Spark_Jog", MANNEQUIN_ANIMS + "/Jog/MF_Unarmed_Jog_Fwd"),
]
# In the air: (new name, the mannequin's animation, the body's property). An additive one (a layer for an
# Animation Blueprint, as the mannequin's landing) cannot be played by itself and is left out.
AIR_ANIMS = [
    ("Spark_Jump", MANNEQUIN_ANIMS + "/Jump/MM_Jump", "jump_animation"),
    ("Spark_Fall", MANNEQUIN_ANIMS + "/Jump/MM_Fall_Loop", "fall_animation"),
    ("Spark_Land", MANNEQUIN_ANIMS + "/Jump/MM_Land", "land_animation"),
]
BLEND_SPACE = "BS_Spark_OnFoot"
ROOT_BONE = "root"
PELVIS_BONE = "pelvis"
# A pelvis that ends further than this (in its own bone units) from where it starts still carries travel.
MIN_TRAVEL = 0.05

# --- Spark's body in the character asset (first values, Claude's; tune by looking) ---
# The model is this tall when standing (cm); the hub scales it to fit.
BODY_HEIGHT = 180.0
# The model faces +Y, the game's forward is +X.
BODY_YAW = -90.0
# Above this multiple of the jog's own speed the animation is not played any faster (the feet slide instead).
MAX_PLAY_RATE = 1.45
# The seat on the placeholder car: where the pelvis is, from the middle of the car's top face (cm; x forward, z up).
SEAT_OFFSET = unreal.Vector(-40.0, 0.0, 5.0)
SEAT_SCALE = 1.0
# The seated pose: per bone a turn in degrees (pitch, yaw, roll) in the body's frame (X forward, Y right, Z up),
# in the order given (a parent before its children), each ON TOP of what the bone's parents already did.
# Positive pitch lifts a hanging limb forward; positive yaw swings a limb that points forward to the right.
SEATED_POSE = [
    ("thigh_l", (80.0, -8.0, 0.0)),
    ("thigh_r", (80.0, 8.0, 0.0)),
    ("calf_l", (-75.0, 0.0, 0.0)),
    ("calf_r", (-75.0, 0.0, 0.0)),
    ("spine_01", (8.0, 0.0, 0.0)),
    ("upperarm_l", (45.0, 15.0, 0.0)),
    ("upperarm_r", (45.0, -15.0, 0.0)),
    ("lowerarm_l", (30.0, 0.0, 0.0)),
    ("lowerarm_r", (30.0, 0.0, 0.0)),
]

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def say(text):
    # log_warning: plain log lines are not shown when the script runs without the editor.
    unreal.log_warning("SPARK_BODY " + text)


def load_or_create(name, folder, asset_class, factory):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path), False
    return tools.create_asset(name, folder, asset_class, factory), True


def make_ik_rig(name, mesh):
    rig, created = load_or_create(name, RIG_DIR, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
    if created:
        controller = unreal.IKRigController.get_controller(rig)
        controller.set_skeletal_mesh(mesh)
        ok = controller.apply_auto_generated_retarget_definition()
        fbik = controller.apply_auto_fbik()
        say("ik rig {}: retarget definition={} fbik={} chains={}".format(name, ok, fbik, len(controller.get_retarget_chains())))
        eal.save_loaded_asset(rig)
    return rig


def make_retargeter(source_rig, target_rig):
    retargeter, created = load_or_create("RTG_Mannequin_To_Spark", RIG_DIR, unreal.IKRetargeter, unreal.IKRetargetFactory())
    if created:
        controller = unreal.IKRetargeterController.get_controller(retargeter)
        controller.set_ik_rig(unreal.RetargetSourceOrTarget.SOURCE, source_rig)
        controller.set_ik_rig(unreal.RetargetSourceOrTarget.TARGET, target_rig)
        controller.add_default_ops()
        controller.auto_map_chains(unreal.AutoMapChainType.EXACT, True)
        controller.auto_align_all_bones(unreal.RetargetSourceOrTarget.TARGET)
        eal.save_loaded_asset(retargeter)
        say("retargeter created")
    return retargeter


def make_anims(mannequin, spark, retargeter, anims):
    result = []
    for new_name, source_path in anims:
        new_path = "{}/{}".format(ANIM_DIR, new_name)
        if not eal.does_asset_exist(new_path):
            source = unreal.AssetRegistryHelpers.get_asset_registry().get_asset_by_object_path(
                "{}.{}".format(source_path, source_path.rsplit("/", 1)[1]))
            made = unreal.IKRetargetBatchOperation.duplicate_and_retarget(
                [source], mannequin, spark, retargeter, "", "", "", "_SparkTmp", False, False)
            if not made:
                unreal.log_error("SPARK_BODY retarget of {} gave nothing".format(source_path))
                continue
            made_path = str(made[0].package_name)
            eal.save_asset(made_path)
            if not eal.rename_asset(made_path, new_path):
                unreal.log_error("SPARK_BODY could not move {} to {}".format(made_path, new_path))
                continue
            eal.save_asset(new_path)
        anim = eal.load_asset(new_path)
        result.append((anim, natural_speed(source_path, mannequin)))
    return result


def fix_root_scale(anim, spark):
    """The Tripo skeleton's root bone carries a scale (its bones are in metres, root scale 100). The engine's
    retarget writes the root with scale 1 and the pelvis in centimetres, which shrinks the body to a hundredth
    and throws it far from its place. Put the root back to the model's own and the pelvis into the root's units."""
    library = unreal.AnimationLibrary
    extensions = unreal.AnimPoseExtensions
    reference = spark.skeleton.get_reference_pose()
    root_ref = extensions.get_ref_bone_pose(reference, ROOT_BONE, unreal.AnimPoseSpaces.LOCAL)
    wanted = root_ref.scale3d.x
    have = library.get_bone_pose_for_frame(anim, ROOT_BONE, 0, False).scale3d.x
    if abs(wanted - have) < 0.001 * max(wanted, 1.0):
        return False
    keys = library.get_num_frames(anim) + 1
    root_pos, root_rot, root_scale, pelvis_pos, pelvis_rot, pelvis_scale = [], [], [], [], [], []
    for frame in range(keys):
        root = library.get_bone_pose_for_frame(anim, ROOT_BONE, frame, False)
        pelvis = library.get_bone_pose_for_frame(anim, PELVIS_BONE, frame, False)
        root_pos.append(root.translation + root_ref.translation)
        root_rot.append(root.rotation)
        root_scale.append(root_ref.scale3d)
        pelvis_pos.append(unreal.Vector(pelvis.translation.x * have / wanted, pelvis.translation.y * have / wanted,
                                        pelvis.translation.z * have / wanted))
        pelvis_rot.append(pelvis.rotation)
        pelvis_scale.append(pelvis.scale3d)
    controller = anim.controller
    controller.open_bracket(unreal.Text("Root scale of the model"), False)
    controller.set_bone_track_keys(ROOT_BONE, root_pos, root_rot, root_scale, False)
    controller.set_bone_track_keys(PELVIS_BONE, pelvis_pos, pelvis_rot, pelvis_scale, False)
    controller.close_bracket(False)
    eal.save_loaded_asset(anim)
    say("anim {}: root scale {:.0f} -> {:.0f}, pelvis moved into the root's units ({} keys)".format(anim.get_name(), have, wanted, keys))
    return True


def remove_travel(anim):
    """The retarget leaves the animation's forward travel in the pelvis (the mannequin has it in its root bone).
    In the hub the capsule moves the character, so the travel is taken out: the pelvis ends where it starts."""
    library = unreal.AnimationLibrary
    frames = library.get_num_frames(anim)
    first = library.get_bone_pose_for_frame(anim, PELVIS_BONE, 0, False).translation
    last = library.get_bone_pose_for_frame(anim, PELVIS_BONE, frames, False).translation
    travel = last - first
    if travel.length() < MIN_TRAVEL or frames < 1:
        return False
    positions, rotations, scales = [], [], []
    for frame in range(frames + 1):
        pelvis = library.get_bone_pose_for_frame(anim, PELVIS_BONE, frame, False)
        positions.append(pelvis.translation - travel * (float(frame) / frames))
        rotations.append(pelvis.rotation)
        scales.append(pelvis.scale3d)
    controller = anim.controller
    controller.open_bracket(unreal.Text("Travel out of the pelvis"), False)
    controller.set_bone_track_keys(PELVIS_BONE, positions, rotations, scales, False)
    controller.close_bracket(False)
    eal.save_loaded_asset(anim)
    say("anim {}: travel of {:.2f} bone units taken out of the pelvis".format(anim.get_name(), travel.length()))
    return True


def natural_speed(source_path, mannequin):
    """The speed (cm/s) at which the animation's feet do not slide on a body of BODY_HEIGHT: the mannequin's own
    travel per second, scaled by how much taller or shorter the body is."""
    library = unreal.AnimationLibrary
    source = eal.load_asset(source_path)
    frames = library.get_num_frames(source)
    travel = (library.get_bone_pose_for_frame(source, ROOT_BONE, frames, False).translation
              - library.get_bone_pose_for_frame(source, ROOT_BONE, 0, False).translation).length()
    mannequin_height = mannequin.get_bounds().box_extent.z * 2.0
    return travel / source.get_play_length() * BODY_HEIGHT / mannequin_height


def make_blend_space(spark, anims):
    factory = unreal.BlendSpaceFactory1D()
    factory.set_editor_property("target_skeleton", spark.get_editor_property("skeleton"))
    blend_space, created = load_or_create(BLEND_SPACE, ANIM_DIR, unreal.BlendSpace1D, factory)
    top_speed = max(speed for _, speed in anims)
    axis = blend_space.get_editor_property("blend_parameters")
    speed_axis = axis[0]
    speed_axis.set_editor_property("display_name", "Speed")
    speed_axis.set_editor_property("min", 0.0)
    speed_axis.set_editor_property("max", top_speed)
    speed_axis.set_editor_property("grid_num", 10)
    axis[0] = speed_axis
    blend_space.set_editor_property("blend_parameters", axis)
    samples = []
    for anim, speed in anims:
        sample = unreal.BlendSample()
        sample.set_editor_property("animation", anim)
        sample.set_editor_property("sample_value", unreal.Vector(speed, 0.0, 0.0))
        sample.set_editor_property("rate_scale", 1.0)
        samples.append(sample)
    say("speeds: " + ", ".join("{} {:.0f} cm/s".format(anim.get_name(), speed) for anim, speed in anims))
    blend_space.set_editor_property("sample_data", samples)
    # The engine works the sample grid out only in its own blend space editor; without it nothing plays.
    valid = unreal.CharacterBodyTools.resample_blend_space(blend_space)
    eal.save_loaded_asset(blend_space)
    say("blend space {}: {} of {} samples valid, 0..{:.0f} cm/s".format(BLEND_SPACE, valid, len(samples), top_speed))
    return blend_space, top_speed


def make_air_anims(mannequin, spark, retargeter):
    """The jump, fall and landing animations: {body property: animation}."""
    result = {}
    for new_name, source_path, body_property in AIR_ANIMS:
        source = eal.load_asset(source_path)
        if source is None:
            say("no {}: the body gets no {}".format(source_path, body_property))
            continue
        if source.get_editor_property("additive_anim_type") != unreal.AdditiveAnimationType.AAT_NONE:
            say("{} is additive: the body gets no {}".format(source_path, body_property))
            continue
        made = make_anims(mannequin, spark, retargeter, [(new_name, source_path)])
        if not made:
            continue
        anim = made[0][0]
        fix_root_scale(anim, spark)
        if not anim.get_editor_property("force_root_lock"):
            anim.set_editor_property("force_root_lock", True)
            eal.save_loaded_asset(anim)
        result[body_property] = anim
        say("{}: {} ({:.2f} s)".format(body_property, new_name, anim.get_play_length()))
    return result


def set_character(spark, blend_space, top_speed, air_anims):
    character = eal.load_asset(CHARACTER)
    try:
        body = character.get_editor_property("body")
    except Exception:
        say("the game module has no UCharacterDefinition::Body yet: build it, then run this script again")
        return
    body.set_editor_property("mesh", spark)
    body.set_editor_property("height", BODY_HEIGHT)
    body.set_editor_property("mesh_yaw", BODY_YAW)
    body.set_editor_property("on_foot_blend_space", blend_space)
    body.set_editor_property("blend_space_top_speed", top_speed)
    body.set_editor_property("max_play_rate", MAX_PLAY_RATE)
    for body_property, anim in air_anims.items():
        body.set_editor_property(body_property, anim)
    body.set_editor_property("seat_offset", SEAT_OFFSET)
    body.set_editor_property("seat_scale", SEAT_SCALE)
    pose = []
    for bone, (pitch, yaw, roll) in SEATED_POSE:
        entry = unreal.CharacterPoseBone()
        entry.set_editor_property("bone", bone)
        entry.set_editor_property("turn", unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw))
        pose.append(entry)
    body.set_editor_property("seated_pose", pose)
    character.set_editor_property("body", body)
    eal.save_loaded_asset(character)
    say("character asset written: {} ({} pose bones)".format(CHARACTER, len(pose)))


def main():
    spark = eal.load_asset(SPARK_MESH)
    mannequin = eal.load_asset(MANNEQUIN_MESH)
    if spark is None or mannequin is None:
        unreal.log_error("SPARK_BODY a mesh is missing: spark={} mannequin={}".format(spark, mannequin))
        return
    bounds = spark.get_bounds()
    say("model: bounds origin=({:.0f},{:.0f},{:.0f}) extent=({:.0f},{:.0f},{:.0f}) lods={} materials={}".format(
        bounds.origin.x, bounds.origin.y, bounds.origin.z, bounds.box_extent.x, bounds.box_extent.y, bounds.box_extent.z,
        unreal.EditorSkeletalMeshLibrary.get_lod_count(spark), len(spark.get_editor_property("materials"))))
    say("model: vertices of lod 0 = {}".format(unreal.EditorSkeletalMeshLibrary.get_num_verts(spark, 0)))
    mannequin_bounds = mannequin.get_bounds()
    say("mannequin: extent=({:.0f},{:.0f},{:.0f})".format(
        mannequin_bounds.box_extent.x, mannequin_bounds.box_extent.y, mannequin_bounds.box_extent.z))

    retargeter = make_retargeter(make_ik_rig("IK_Mannequin", mannequin), make_ik_rig("IK_Spark", spark))
    anims = make_anims(mannequin, spark, retargeter, ANIMS)
    if len(anims) != len(ANIMS):
        return
    for anim, _ in anims:
        fix_root_scale(anim, spark)
        remove_travel(anim)
        # The mannequin's walk and jog carry their forward motion in the root bone; in the hub the capsule moves
        # the character, so the root stays where it is (else the body runs ahead of its capsule and snaps back).
        if not anim.get_editor_property("force_root_lock"):
            anim.set_editor_property("force_root_lock", True)
            eal.save_loaded_asset(anim)
    blend_space, top_speed = make_blend_space(spark, anims)
    set_character(spark, blend_space, top_speed, make_air_anims(mannequin, spark, retargeter))


main()
if os.environ.get("CH_QUIT_EDITOR") == "1":
    unreal.SystemLibrary.quit_editor()
