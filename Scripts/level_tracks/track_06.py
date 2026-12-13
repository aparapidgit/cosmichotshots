"""
Level track 6, "Scrap City" (Dust Frontier; shape and heights from the developer's atlas: data/06_*.csv).
Between stacked wrecks, under the crane, and the short cut through the plant (a BRANCH: about 130 m shorter).
The press that closes the short cut on a timer is not built.
"""
NAME = "Track_L06"
DISPLAY_NAME = "Scrap City"
ROAD_WIDTH_M = 16.0
ROAD_COLOUR = "#7d7468"
DEFAULT_LAPS = 3
THEME = "ScrapCity"
CENTRE_LINE = "06_main.csv"
BRANCHES = [dict(points="06_shortcut.csv", leave_at=1088.35, join_at=1626.95)]

LEFT, RIGHT = [], []
TUNNELS = [(1815.0, 1950.0)]
PATCHES = [(2190.0, 2228.0, 0.0, 8.0, "Mud")]         # spilled oil
ROCKS = [(330.0, 4.0, 2.5)]                           # a wreck on the start straight
ZONES = [("TurboHub", 200.0, -3.0), ("Magnetonium", 880.0, "wallL"), ("Magnetonium", 895.0, "wallL"),
         ("TurboHub", 1450.0, 0.0), ("EnergyDock", 2585.0, 0.0), ("TurboHub", 2850.0, 0.0)]
BOXES = "auto"
