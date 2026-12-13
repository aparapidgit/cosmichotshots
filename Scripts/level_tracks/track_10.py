"""
Level track 10, "Spectral Ruins" (Celestial Heights; shape and heights from the developer's atlas: data/10_main.csv).
Ruins at night: the twist (the atlas rolls the road to 71 degrees with gravity following it; built as a
concave road), the Spectral Tower, the Warp Gate, the stone terrace along an edge.
"""
NAME = "Track_L10"
DISPLAY_NAME = "Spectral Ruins"
ROAD_WIDTH_M = 18.0
ROAD_COLOUR = "#4a5a6a"
DEFAULT_LAPS = 3
THEME = "SpectralRuins"
CENTRE_LINE = "10_main.csv"

LEFT = []
RIGHT = [(3285.0, 3360.0, "open")]
CONCAVE = [(150.0, 600.0, 1.5)]
ZONES = [("TurboHub", 900.0, 0.0), ("EnergyDock", 1050.0, 0.0), ("SpectralTower", 1422.0, 0.0), ("TurboHub", 1650.0, 0.0),
         ("WarpGate", 1900.0, 0.0), ("GravityAbyss", 2550.0, -5.0), ("TurboHub", 2630.0, 0.0), ("TurboHub", 3890.0, 0.0)]
BOXES = "auto"
