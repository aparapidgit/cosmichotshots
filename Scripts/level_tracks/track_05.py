"""
Level track 5, "Crimson Canyon" (Dust Frontier; shape and heights from the developer's atlas: data/05_main.csv).
Serpentines of red rock, a rock tunnel, the hanging bridge (no walls), the lookout along the cliff, back to
the canyon floor.
"""
NAME = "Track_L05"
DISPLAY_NAME = "Crimson Canyon"
ROAD_WIDTH_M = 16.0
ROAD_COLOUR = "#9c5a43"
DEFAULT_LAPS = 3
THEME = "CrimsonCanyon"
CENTRE_LINE = "05_main.csv"

LEFT = [(1860.0, 1990.0, "open")]
RIGHT = [(1860.0, 1990.0, "open"), (2685.0, 2790.0, "open")]
TUNNELS = [(1180.0, 1330.0)]
PATCHES = [(885.0, 920.0, -8.0, 0.0, "Mud")]
ZONES = [("TurboHub", 200.0, 0.0), ("Magnetonium", 400.0, "wallL"), ("Magnetonium", 415.0, "wallL"),
         ("TurboHub", 1660.0, 0.0), ("EnergyDock", 3255.0, 0.0), ("TurboHub", 3445.0, 0.0)]
BOXES = "auto"
