"""
Level track 8, "Magnetar Mines" (Dust Frontier; shape and heights from the developer's atlas: data/08_main.csv).
Down into the mine: galleries (tunnels), the upper bridge that crosses over two lower stretches, magnetic
rock, an underground lake.
"""
NAME = "Track_L08"
DISPLAY_NAME = "Magnetar Mines"
ROAD_WIDTH_M = 17.0
ROAD_COLOUR = "#5c5470"
DEFAULT_LAPS = 3
THEME = "MagnetarMines"
CENTRE_LINE = "08_main.csv"

LEFT = [(1900.0, 2010.0, "open")]
RIGHT = [(1900.0, 2010.0, "open")]
TUNNELS = [(700.0, 780.0), (2395.0, 2495.0)]
PATCHES = [(3625.0, 3655.0, -8.5, 8.5, "Water")]
ZONES = [("TurboHub", 250.0, 0.0), ("TurboHub", 1600.0, 0.0), ("Magnetonium", 1700.0, "wallR"), ("Magnetonium", 1715.0, "wallR"),
         ("TurboHub", 2100.0, 0.0), ("Magnetonium", 3250.0, "wallL"), ("Magnetonium", 3265.0, "wallL"),
         ("TurboHub", 3530.0, 0.0), ("EnergyDock", 3800.0, 0.0), ("TurboHub", 4100.0, 0.0)]
BOXES = "auto"
