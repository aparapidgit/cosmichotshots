"""
Level track 2, "Crystal Falls" (Emerald Haven; shape, heights and widths from the developer's atlas: data/02_main.csv).
S-bends between the overgrown laboratories, the upper bridge, the passage behind the waterfall with the
Magnetonium after it, down through the rocks, the lower bridge onto the finish straight. Barriers all round.
"""
NAME = "Track_L02"
DISPLAY_NAME = "Crystal Falls"
ROAD_WIDTH_M = 18.0
ROAD_COLOUR = "#6f8fa8"
DEFAULT_LAPS = 3
THEME = "CrystalFalls"
CENTRE_LINE = "02_main.csv"

LEFT, RIGHT = [], []
TUNNELS = [(960.0, 1035.0)]           # behind the waterfall
PATCHES = [(1330.0, 1368.0, -7.0, 0.0, "Water")]      # spray from the falls: a puddle over the left half
ZONES = [("EnergyDock", 382.0, 0.0), ("TurboHub", 790.0, 0.0),
         ("Magnetonium", 1085.0, "wallR"), ("Magnetonium", 1100.0, "wallR"), ("TurboHub", 1600.0, 0.0)]
BOXES = "auto"
