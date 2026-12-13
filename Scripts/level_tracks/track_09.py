"""
Level track 9, "Skybound City" (Celestial Heights; shape and heights from the developer's atlas: data/09_main.csv).
The city above the clouds: the big jump between two platforms, the rooftops, the banked arc (built flat),
the cliff's edge. No slow ground.
"""
NAME = "Track_L09"
DISPLAY_NAME = "Skybound City"
ROAD_WIDTH_M = 19.0
ROAD_COLOUR = "#b8c4d8"
DEFAULT_LAPS = 3
THEME = "SkyboundCity"
CENTRE_LINE = "09_main.csv"

# A long run-up: a car put back after a hit is still short of thrust for a few seconds.
JUMPS = {0: dict(hub=160.0, hub_across=True, ramp=(222.0, 8.0), run_up=240.0)}
LEFT = [(1900.0, 2180.0, "open")]
RIGHT = [(2900.0, 3100.0, "open")]
ZONES = [("GravityAbyss", 1100.0, 5.0), ("EnergyDock", 1450.0, 0.0), ("TurboHub", 1800.0, 0.0),
         ("TurboHub", 2400.0, 0.0), ("ArrowsPad", 2660.0, 0.0), ("TurboHub", 3500.0, 0.0)]
BOXES = "auto"
