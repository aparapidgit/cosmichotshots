"""
Cosmic Hotshots: sets the values of the AI difficulty assets (UE 5.7 editor Python).

  /Game/Data/AI/DA_AIDifficulty_Easy, _Normal, _Hard

Unlike create_phase2_assets.py (which only fills assets that do not exist yet), this script
CHANGES the three existing assets: it sets every property listed below and saves the asset.
It touches nothing else. Run it again whenever the values below change. The values are
placeholders tuned in headless races on the test track; playtesting has the last word.

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

AI_DATA_DIR = "/Game/Data/AI"

# Property names are the snake_case names of UAIDifficultyData's properties.
AI_DIFFICULTIES = {
    # Beatable by a beginner: clearly below the car's top speed, wide of the walls, no drift, no boost, frequent slips.
    "DA_AIDifficulty_Easy": {
        "top_speed_factor": 0.9, "corner_acceleration": 1300.0, "corner_steering_share": 0.55, "planned_braking": 1600.0,
        "apex_offset": 400.0, "apex_full_curvature": 0.00012, "wall_margin": 250.0, "wall_hug_clearance": 0.0,
        "item_box_max_sidestep": 1100.0, "steering_speed": 4.0,
        # Zones: noticed late and only a small sidestep, so most of what lies on its line is driven through.
        "zone_look_ahead_time": 0.5, "zone_max_sidestep": 350.0,
        # Ability: fired soon after it lights up, good moment or not.
        "ability_patience": 3.0,
        "use_drift": False, "use_boost": False,
        # Slipstream: never looks for it.
        "use_strong_drift": False, "slipstream_seek": 0.0,
        # Start boost: gets the throttle timing right at one start in five.
        "start_boost_chance": 0.2,
        "top_speed_spread": 0.04, "corner_courage_spread": 0.15, "personal_line_spread": 500.0,
        "defend_max_shift": 0.0,
        "mistake_chance": 0.1, "mistake_lift_time": 0.9, "mistake_wide_offset": 500.0,
        "rubber_band_catch_up": 0.05, "rubber_band_slow_down": 0.06,
    },
    # Between a human who does not drift and one who does: full speed, a proper inside line, most of the drivers
    # run along the wall (at a safe distance) for boost, boost on straights and bends, drifts the corners a human
    # drifts. Corners a little more careful than Hard (corner acceleration 3800 against 4500, braking 2300 against
    # 2600); Track_Corners winner about 165 s (Hard about 160 s). Was 0.99 / 2400 / 0.9 / 2000, boost only in
    # bends up to 0.00006 and slips at 0.05 (about 167.6 s): the developer found that too easy when drifting.
    "DA_AIDifficulty_Normal": {
        "top_speed_factor": 0.99, "corner_acceleration": 3100.0, "corner_steering_share": 1.0, "planned_braking": 2300.0,
        "apex_offset": 800.0, "apex_full_curvature": 0.00005, "wall_margin": 250.0, "wall_hug_clearance": 90.0,
        "item_box_max_sidestep": 600.0, "steering_speed": 6.0,
        # Zones: goes around what is not too far off its line, reaches helpful ones nearby.
        "zone_look_ahead_time": 1.2, "zone_max_sidestep": 900.0,
        # Ability: waits a while for a good moment.
        "ability_patience": 15.0,
        # Drifts like Hard (the human-style drift, CLAUDE.md "AI drift rework").
        "use_drift": True, "drift_min_curvature": 0.000095, "drift_min_corner_time": 0.5, "drift_max_slip_angle": 22.0,
        "drift_tightness_margin": 1.0, "drift_without_braking": True, "drift_wall_release": 250.0,
        # A drift starts only with 4 m of room to the inside edge (keeps the car off the inside wall).
        "drift_inside_room": 400.0,
        "use_boost": True, "boost_min_charge": 0.4, "boost_max_curvature": 0.00012,
        # Slipstream seeking off (it made the drivers queue up; see UAIDifficultyData::SlipstreamSeek).
        "use_strong_drift": False, "slipstream_seek": 0.0,
        # Start boost: every other start.
        "start_boost_chance": 0.5,
        "top_speed_spread": 0.02, "corner_courage_spread": 0.15, "personal_line_spread": 400.0,
        "wall_hug_share": 0.7, "wall_hug_clearance_spread": 40.0, "boost_charge_spread": 0.15,
        "defend_max_shift": 200.0, "overtake_boost_charge": 0.3,
        "mistake_chance": 0.03, "mistake_lift_time": 0.6, "mistake_wide_offset": 400.0,
        "rubber_band_catch_up": 0.04, "rubber_band_slow_down": 0.04,
    },
    # Faster than a flat-out car: full speed, everybody runs right along the inside wall and boosts anywhere,
    # drifts corners of about 105 m radius or tighter the way a human does (no braking for them, short ones too,
    # lets go near a wall, no strong drift; hardly any on the test track), rare small slips.
    "DA_AIDifficulty_Hard": {
        # Items: the boxes give Dark Stratus and Timeless Speed half as often (developer decision: the leader is harder to catch on Hard).
        "comeback_item_weight_scale": 0.5,
        "top_speed_factor": 1.0, "corner_acceleration": 4500.0, "corner_steering_share": 1.0, "planned_braking": 2600.0,
        "apex_offset": 900.0, "apex_full_curvature": 0.00003, "wall_margin": 250.0, "wall_hug_clearance": 60.0,
        "item_box_max_sidestep": 250.0, "steering_speed": 8.0,
        # Zones: sees them early and crosses half the track for them.
        "zone_look_ahead_time": 2.0, "zone_max_sidestep": 1500.0,
        # Ability: keeps it for a good moment for most of a lap.
        "ability_patience": 45.0,
        "use_drift": True, "drift_min_curvature": 0.000095, "drift_min_corner_time": 0.5, "drift_max_slip_angle": 22.0,
        # Human-style drift (CLAUDE.md "AI drift rework"): tightness 0.95 puts the winner about a second ahead of
        # the developer's own pace on Track_Corners (159.4 s against 160.2 s; 1.0 gave about 162 s, 0.85 about 158 s).
        "drift_tightness_margin": 0.95, "drift_without_braking": True, "drift_wall_release": 250.0,
        # A drift starts only with 4 m of room to the inside edge (keeps the car off the inside wall).
        "drift_inside_room": 400.0,
        # Boost by judgement (CLAUDE.md "AI drift rework") is OFF (developer decision after playing: it felt slower,
        # and Hard's winner on the test track was 1.8 s slower with it). Tried values: reserve 0.33, headroom 20 km/h,
        # pass range 2500, exit speed share 0.93, defend range 1500.
        "boost_reserve": 0.0, "boost_start_headroom_kmh": 0.0, "boost_pass_range": 0.0,
        "boost_exit_speed_share": 0.0, "boost_defend_range": 0.0,
        # No strong drift (the developer hardly uses it); slipstream seeking off (see UAIDifficultyData::SlipstreamSeek).
        "use_strong_drift": False, "strong_drift_min_corner_time": 2.0, "slipstream_seek": 0.0,
        # Start boost: four starts in five.
        "start_boost_chance": 0.8,
        "use_boost": True, "boost_min_charge": 0.45, "boost_max_curvature": 0.00012,
        "top_speed_spread": 0.0, "corner_courage_spread": 0.1, "personal_line_spread": 300.0,
        "wall_hug_share": 0.8, "wall_hug_clearance_spread": 40.0, "boost_charge_spread": 0.2,
        "defend_max_shift": 400.0, "overtake_boost_charge": 0.3,
        "mistake_chance": 0.03, "mistake_lift_time": 0.4, "mistake_wide_offset": 250.0,
        "rubber_band_catch_up": 0.03, "rubber_band_slow_down": 0.02,
    },
}


def main():
    for name, values in AI_DIFFICULTIES.items():
        path = "{}/{}".format(AI_DATA_DIR, name)
        asset = unreal.EditorAssetLibrary.load_asset(path)
        if not asset:
            unreal.log_error("AI difficulty asset not found: {} (run create_phase2_assets.py first)".format(path))
            continue
        for property_name, value in values.items():
            asset.set_editor_property(property_name, value)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        # log_warning: plain log lines are not shown when the script runs without the editor.
        unreal.log_warning("AI difficulty updated: {} ({} values)".format(path, len(values)))


main()
