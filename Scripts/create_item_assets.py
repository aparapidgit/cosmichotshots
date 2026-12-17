"""
Cosmic Hotshots: the power-ups of the item boxes (UE 5.7 editor Python).

  /Game/Data/Items/DA_Item_<Item>             one per power-up listed in ITEMS
  /Game/Data/Items/DA_ItemLootTable_Default   CHANGED: its bands are rewritten from LOOT_WEIGHTS

Creates the item assets that are missing, SETS the values listed below on all of them (run it
again after changing a value here) and rewrites the loot table's bands. The placeholder item
DA_Item_Empty is kept as an asset but is no longer in the loot table.
All values are placeholders to tune by playtesting.

HOW TO RUN (the editor must be closed for the second form)
  In the editor:   File > Execute Python Script...  and pick this file.
  Without editor:  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>"
"""

import unreal

ITEM_DIR = "/Game/Data/Items"
LOOT_TABLE = "DA_ItemLootTable_Default"

# What a weapon does to the car it hits: seconds without control while it spins around its own axis,
# turns in that time, share of its speed it keeps, sideways push in cm/s, share of its thrust while it spins.
HIT = unreal.ItemHit()
HIT.set_editor_property("control_loss_time", 3.0)
HIT.set_editor_property("spin_turns", 2.0)
HIT.set_editor_property("speed_keep", 0.2)
# Thrown out of the lane (developer decision: whoever hit the car must not run into it), away from a near wall,
# and easy to push aside while it spins (multiplier of its Stability and RamPower).
HIT.set_editor_property("slide_speed", 1600.0)
HIT.set_editor_property("slide_min_room", 700.0)
HIT.set_editor_property("contact_weight", 0.4)
# Share of its thrust the car has while it spins (low: no winning the speed back before the spin is over).
HIT.set_editor_property("thrust_share", 0.2)

# The Wallmesh stops the car on the spot (developer decision, 2026-12-17): no speed kept, a short moment
# without control, shown as a stop (the spin turns and the slide below are not applied to a stop).
WALL_HIT = unreal.ItemHit()
WALL_HIT.set_editor_property("reaction", unreal.HitReaction.STOP)
WALL_HIT.set_editor_property("control_loss_time", 0.5)
WALL_HIT.set_editor_property("spin_turns", 2.0)
WALL_HIT.set_editor_property("speed_keep", 0.0)
WALL_HIT.set_editor_property("slide_speed", 400.0)
WALL_HIT.set_editor_property("contact_weight", 0.4)
WALL_HIT.set_editor_property("thrust_share", 0.2)

# item id: (definition class, name of the effect class, values). Times in s, distances in cm.
# The effect classes are not Blueprint types, so Python finds them by name.
# What a Dark Stratus does to every car it passes: a short disturbance.
SWEEP_HIT = unreal.ItemHit()
SWEEP_HIT.set_editor_property("control_loss_time", 4.0)
SWEEP_HIT.set_editor_property("spin_turns", 2.0)
SWEEP_HIT.set_editor_property("speed_keep", 0.2)
SWEEP_HIT.set_editor_property("slide_speed", 200.0)
SWEEP_HIT.set_editor_property("contact_weight", 0.4)
SWEEP_HIT.set_editor_property("thrust_share", 0.5)

# Developer decision: the comeback items (Dark Stratus, Timeless Speed) come only to a car this far (cm along
# the track) behind the leader, so not in the pack after the start, and more rarely than before (weights halved).
COMEBACK_MIN_GAP = 25000.0

ITEMS = {
    "JetBoost": (unreal.JetBoostItemDefinition, "JetBoostItemEffect", {
        "display_name": "Jet Boost",
        "duration": 4.0,
        "ai_straight_curvature": 0.00006, "ai_straight_length": 3000.0,
    }),
    # Shown to the player as "Energy Core"; the code calls it Energy Cell because the meter itself is the Energy Core.
    "EnergyCell": (unreal.EnergyCellItemDefinition, "EnergyCellItemEffect", {
        "display_name": "Energy Core",
        "segments": 1,
    }),
    "Shield": (unreal.ShieldItemDefinition, "ShieldItemEffect", {
        "display_name": "Shield",
        "max_duration": 20.0, "ram_multiplier": 1.3,
        # A box never gives a shield to a car that has one (running, or unused in its slot).
        "not_while_shielded": True,
        "ai_rival_range": 1500.0,
    }),
    "LaserPulse": (unreal.LaserPulseItemDefinition, "LaserPulseItemEffect", {
        "display_name": "Laser Pulse",
        "range": 6000.0, "tolerance": 150.0,
        "hit": HIT,
    }),
    "Mine": (unreal.MineItemDefinition, "MineItemEffect", {
        "display_name": "Mine",
        "drop_behind": 500.0, "trigger_radius": 220.0,
        "hit": HIT,
        # A box never gives a mine to the car in last place.
        "not_for_last_place": True,
        "ai_rival_range": 3000.0, "ai_lane_half_width": 300.0,
    }),
    "Wallmesh": (unreal.WallmeshItemDefinition, "WallmeshItemEffect", {
        "display_name": "Wallmesh",
        "drop_behind": 800.0, "num_holes": 3,
        "hole_half_width_min": 220.0, "hole_half_width_max": 340.0, "car_half_width": 100.0,
        "swing_min": 100.0, "swing_max": 400.0, "swing_period_min": 2.0, "swing_period_max": 4.0,
        "hit": WALL_HIT,
        "ai_rival_range": 4000.0,
    }),
    # A ball along the track up to the leader; every car it passes is disturbed for a moment. Never for the leader.
    "DarkStratus": (unreal.DarkStratusItemDefinition, "DarkStratusItemEffect", {
        "display_name": "Dark Stratus",
        "min_rank": 2,
        "speed": 12000.0, "launch_ahead": 300.0, "max_time": 15.0,
        "min_gap_to_leader": COMEBACK_MIN_GAP,
        "hit": SWEEP_HIT,
    }),
    # The cars ahead of the user are slowed and have no control for a few seconds; the ones behind are spared.
    "TimelessSpeed": (unreal.TimelessSpeedItemDefinition, "TimelessSpeedItemEffect", {
        "display_name": "Timeless Speed", "min_gap_to_leader": COMEBACK_MIN_GAP,
        # Developer decision: the slowed car must nearly stop, not slide on fast (it was x0.7 top speed, 80 % of
        # its speed kept).
        "duration": 4.5, "max_speed_multiplier": 0.3, "acceleration_multiplier": 0.5, "fade_out": 0.5,
        "control_loss_time": 4.5, "speed_keep": 0.4, "spare_cars_behind": True,
        # The slowed cars sway left and right by themselves: cm/s^2, seconds per swing, room kept to a wall (cm).
        "sway_acceleration": 2500.0, "sway_period": 1.5, "sway_wall_margin": 300.0,
    }),
    # Never for the leader (min_rank 2): it has nobody ahead to chase.
    "Buzznuka": (unreal.BuzznukaItemDefinition, "BuzznukaItemEffect", {
        "display_name": "Buzznuka",
        "min_rank": 2,
        "speed": 8000.0, "steer_speed": 1500.0, "turn_radius": 5000.0,
        "hit_radius": 200.0, "half_width": 30.0, "launch_ahead": 300.0,
        # Locks only on a car at least min_lock_gap ahead; with none it flies straight for straight_max_time.
        "min_lock_gap": 600.0, "lock_range": 40000.0, "max_time": 12.0,
        "straight_max_time": 3.0, "sway_amplitude": 80.0, "sway_period": 0.6,
        "hit": HIT,
    }),
}

# Race places of the loot table's bands, and each item's weight in them (0 = never in that band).
# Cars at the back get what is fired ahead or speeds them up more often; the leaders get defence.
BANDS = ((1, 1), (2, 3), (4, 6), (7, 8))
LOOT_WEIGHTS = {
    "JetBoost": (1.0, 2.0, 3.0, 4.0),
    "EnergyCell": (2.0, 2.0, 2.0, 2.0),
    "Shield": (4.0, 3.0, 2.0, 1.0),
    "LaserPulse": (0.0, 2.0, 3.0, 3.0),
    "Mine": (3.0, 3.0, 2.0, 1.0),
    "Wallmesh": (4.0, 3.0, 1.0, 0.0),
    "Buzznuka": (0.0, 1.0, 3.0, 4.0),
    # The two comeback items: only for the middle and the back of the field, mostly the last two places.
    "DarkStratus": (0.0, 0.0, 1.0, 4.0),
    "TimelessSpeed": (0.0, 0.0, 1.0, 3.0),
}

def main():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    assets = {}
    for item_id, (definition_class, effect_name, values) in ITEMS.items():
        asset_name = "DA_Item_" + item_id
        path = "{}/{}".format(ITEM_DIR, asset_name)
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            item = unreal.EditorAssetLibrary.load_asset(path)
        else:
            item = tools.create_asset(asset_name, ITEM_DIR, definition_class, unreal.DataAssetFactory())
        if item is None:
            unreal.log_error("could not create or load {}".format(path))
            continue
        item.set_editor_property("item_id", item_id)
        effect_class = unreal.load_class(None, "/Script/CosmicHotshotsGame." + effect_name)
        if effect_class is None:
            unreal.log_error("effect class not found: {}".format(effect_name))
            continue
        item.set_editor_property("effect_class", effect_class)
        for property_name, value in values.items():
            item.set_editor_property(property_name, value)
        unreal.EditorAssetLibrary.save_loaded_asset(item)
        assets[item_id] = item
        # log_warning: plain log lines are not shown when the script runs without the editor.
        unreal.log_warning("item written: {}".format(path))

    table_path = "{}/{}".format(ITEM_DIR, LOOT_TABLE)
    table = unreal.EditorAssetLibrary.load_asset(table_path)
    if table is None:
        unreal.log_error("loot table not found: {}".format(table_path))
        return
    bands = []
    for band_index, (min_rank, max_rank) in enumerate(BANDS):
        entries = []
        for item_id, weights in LOOT_WEIGHTS.items():
            if item_id in assets and weights[band_index] > 0.0:
                entry = unreal.ItemLootEntry()
                entry.set_editor_property("item", assets[item_id])
                entry.set_editor_property("weight", weights[band_index])
                entries.append(entry)
        band = unreal.ItemLootBand()
        band.set_editor_property("min_rank", min_rank)
        band.set_editor_property("max_rank", max_rank)
        band.set_editor_property("entries", entries)
        bands.append(band)
    table.set_editor_property("bands", bands)
    unreal.EditorAssetLibrary.save_loaded_asset(table)
    unreal.log_warning("loot table written: {} ({} items)".format(table_path, len(assets)))


main()
