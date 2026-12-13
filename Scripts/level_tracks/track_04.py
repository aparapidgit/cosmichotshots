"""
Level track 4, "Sunset Shores" (Emerald Haven; shape and heights from the developer's atlas: data/04_main.csv).
The jump over the bay right after the start, the arc along the beach, the hotel hairpin, the pier.
"""
NAME = "Track_L04"
DISPLAY_NAME = "Sunset Shores"
ROAD_WIDTH_M = 17.0
ROAD_COLOUR = "#c9a27a"
DEFAULT_LAPS = 3
THEME = "SunsetShores"
CENTRE_LINE = "04_main.csv"

# The bay: the atlas has a flat take-off; with this game's gravity the car needs a ramp and a Turbo Hub.
JUMPS = {0: dict(hub=78.0, ramp=(108.0, 2.5), run_up=95.0)}
LEFT = [(640.0, 840.0, ("Grass", 6.0))]
RIGHT = [(300.0, 600.0, ("Sand", 8.0)), (1640.0, 1720.0, "open")]       # the beach; the pier's sea side
PATCHES = [(1160.0, 1190.0, -8.5, 8.5, "Water")]                        # the shallows: from wall to wall
ZONES = [("EnergyDock", 1500.0, 0.0), ("TurboHub", 2330.0, 0.0)]
BOXES = "auto"
